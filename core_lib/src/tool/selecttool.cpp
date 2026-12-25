/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/
#include "selecttool.h"
#include <QSettings>
#include "pointerevent.h"
#include "vectorimage.h"
#include "editor.h"
#include "layervector.h"
#include "scribblearea.h"
#include "layermanager.h"
#include "toolmanager.h"
#include "selectionmanager.h"
#include "undoredomanager.h"
#include "layerbitmap.h"
#include "bitmapimage.h"

SelectTool::SelectTool(QObject* parent) : TransformTool(parent)
{
}

void SelectTool::loadSettings()
{
    QSettings pencilSettings(VIBE2D, VIBE2D);

    QHash<int, PropertyInfo> info;

    mPropertyUsed[TransformToolProperties::SHOWSELECTIONINFO_ENABLED] = { Layer::BITMAP, Layer::VECTOR };

    info[TransformToolProperties::SHOWSELECTIONINFO_ENABLED] = false;
    toolProperties().insertProperties(info);
    toolProperties().loadFrom(typeName(), pencilSettings);

    if (toolProperties().requireMigration(pencilSettings, ToolProperties::VERSION_1)) {
        toolProperties().setBaseValue(TransformToolProperties::SHOWSELECTIONINFO_ENABLED, pencilSettings.value("ShowSelectionInfo", false).toBool());
    }
}

QCursor SelectTool::cursor()
{
    // Don't update cursor while we're moving the selection
    if (mScribbleArea->isPointerInUse()) { return QCursor(mCursorPixmap); }

    MoveMode mode = mEditor->select()->getMoveMode();

    mCursorPixmap.fill(QColor(255, 255, 255, 0));
    QPainter cursorPainter(&mCursorPixmap);
    cursorPainter.setRenderHint(QPainter::Antialiasing);

    switch(mode)
    {
    case MoveMode::TOPLEFT:
    case MoveMode::BOTTOMRIGHT:
    {
        cursorPainter.drawPixmap(QPoint(6,6),QPixmap("://icons/general/cursor-diagonal-left.svg"));
        break;
    }
    case MoveMode::TOPRIGHT:
    case MoveMode::BOTTOMLEFT:
    {
        cursorPainter.drawPixmap(QPoint(6,6),QPixmap("://icons/general/cursor-diagonal-right.svg"));
        break;
    }
    case MoveMode::MIDDLE:
    {
        cursorPainter.drawPixmap(QPoint(6,6),QPixmap("://icons/general/cursor-move.svg"));
        break;
    }
    case MoveMode::NONE:
        cursorPainter.drawPixmap(QPoint(3,3), QPixmap(":icons/general/cross.png"));
        break;
    default:
        Q_UNREACHABLE();
        break;
    }
    return QCursor(mCursorPixmap);
}

void SelectTool::beginSelection(Layer* currentLayer, const QPointF& pos)
{
    auto selectMan = mEditor->select();

    if (selectMan->somethingSelected() && mMoveMode != MoveMode::NONE) // there is something selected
    {
        if (currentLayer->type() == Layer::VECTOR)
        {
            VectorImage* vectorImage = static_cast<LayerVector*>(currentLayer)->getLastVectorImageAtFrame(mEditor->currentFrame());
            if (vectorImage != nullptr) {
                vectorImage->deselectAll();
            }
        }
        mSelectionRect = mEditor->select()->mapToSelection(mEditor->select()->mySelectionRect()).boundingRect();
    }
    else
    {
        selectMan->setSelection(QRectF(pos.x(), pos.y(), 0, 0), mEditor->layers()->currentLayer()->type() == Layer::BITMAP);
        mAnchorOriginPoint = pos;
    }

    mScribbleArea->updateFrame();
}

void SelectTool::pointerPressEvent(PointerEvent* event)
{
    Layer* currentLayer = mEditor->layers()->currentLayer();
    if (currentLayer == nullptr) return;
    if (!currentLayer->isPaintable()) { return; }
    if (event->button() != Qt::LeftButton) { return; }
    auto selectMan = mEditor->select();

    mUndoStateId = mEditor->undoRedo()->createState(UndoRedoRecordType::KEYFRAME_MODIFY);

    mPressPoint = event->canvasPos();

    if (currentLayer->type() == Layer::BITMAP) {
        mPressPoint = mPressPoint.toPoint();
    }

    selectMan->setMoveModeForAnchorInRange(mPressPoint);
    mMoveMode = selectMan->getMoveMode();
    mStartMoveMode = mMoveMode;

    // A new shape only starts when we are not grabbing an existing selection
    const bool grabbing = selectMan->somethingSelected() && mMoveMode != MoveMode::NONE;

    if (!grabbing && currentLayer->type() == Layer::BITMAP && mShape == SelectionShape::WAND)
    {
        selectWithWand(mPressPoint);
        return;
    }

    if (!grabbing && shapeDragApplies(currentLayer))
    {
        beginLasso(mPressPoint);
        return;
    }

    beginSelection(currentLayer, mPressPoint);
}

bool SelectTool::shapeDragApplies(Layer* currentLayer) const
{
    if (currentLayer == nullptr || currentLayer->type() != Layer::BITMAP) { return false; }
    return mShape == SelectionShape::FREEHAND || mShape == SelectionShape::CIRCLE || mShape == SelectionShape::MAGNETIC;
}

void SelectTool::beginLasso(const QPointF& pos)
{
    const QPointF start = mShape == SelectionShape::MAGNETIC ? snapToEdge(pos) : pos;
    mLassoPoints.clear();
    mLassoPoints << start;
    mDrawingLasso = true;
    mEditor->select()->setSelection(QRectF(start, start));
    mScribbleArea->updateFrame();
}

QPainterPath SelectTool::buildShapePath() const
{
    QPainterPath path;
    if (mLassoPoints.isEmpty()) { return path; }

    if (mShape == SelectionShape::CIRCLE)
    {
        // Circle: the drag defines the bounding box of an inscribed ellipse
        if (mLassoPoints.size() >= 2) {
            path.addEllipse(QRectF(mLassoPoints.first(), mLassoPoints.last()).normalized());
        }
        return path;
    }

    if (mLassoPoints.size() < 3) { return path; }
    path.moveTo(mLassoPoints.first());
    for (int i = 1; i < mLassoPoints.size(); ++i) {
        path.lineTo(mLassoPoints.at(i));
    }
    path.closeSubpath();
    return path;
}

void SelectTool::updateLasso(const QPointF& pos)
{
    if (mLassoPoints.isEmpty()) { return; }

    if (mShape == SelectionShape::CIRCLE)
    {
        // Only the far corner moves while dragging a circle
        mLassoPoints = QPolygonF() << mLassoPoints.first() << pos;
    }
    else
    {
        const QPointF point = mShape == SelectionShape::MAGNETIC ? snapToEdge(pos) : pos;
        if (mLassoPoints.last() == point) { return; }
        mLassoPoints << point;
    }

    const QPainterPath path = buildShapePath();
    auto selectMan = mEditor->select();
    selectMan->setSelection(path.boundingRect(), true);
    selectMan->setSelectionPath(path);
}

void SelectTool::endLasso()
{
    mDrawingLasso = false;

    const QPainterPath path = buildShapePath();
    mLassoPoints.clear();

    const QRectF bounds = path.boundingRect();
    if (bounds.width() < 1 || bounds.height() < 1)
    {
        // Too small to be a selection: treat it as a click
        mEditor->deselectAll();
        return;
    }

    auto selectMan = mEditor->select();
    selectMan->setSelection(bounds, true);
    selectMan->setSelectionPath(path);
}

void SelectTool::pointerMoveEvent(PointerEvent* event)
{
    Layer* currentLayer = mEditor->layers()->currentLayer();
    if (currentLayer == nullptr) { return; }
    if (!currentLayer->isPaintable()) { return; }
    auto selectMan = mEditor->select();

    QPointF canvasPos = event->canvasPos();

    if (currentLayer->type() == Layer::BITMAP) {
        canvasPos = canvasPos.toPoint();
    }

    if (mDrawingLasso)
    {
        updateLasso(canvasPos);
        mScribbleArea->updateFrame();
        return;
    }

    selectMan->setMoveModeForAnchorInRange(canvasPos);
    mMoveMode = selectMan->getMoveMode();
    mScribbleArea->updateToolCursor();

    if (mScribbleArea->isPointerInUse())
    {
        controlOffsetOrigin(canvasPos, mAnchorOriginPoint, currentLayer->type());

        if (currentLayer->type() == Layer::VECTOR)
        {
            VectorImage* vectorImage = static_cast<LayerVector*>(currentLayer)->getLastVectorImageAtFrame(mEditor->currentFrame());
            if (vectorImage != nullptr) {
                vectorImage->select(selectMan->mapToSelection(QPolygonF(selectMan->mySelectionRect())).boundingRect());
            }
        }
    }

    mScribbleArea->updateFrame();
}

void SelectTool::pointerReleaseEvent(PointerEvent* event)
{
    Layer* currentLayer = mEditor->layers()->currentLayer();
    if (currentLayer == nullptr) return;
    if (event->button() != Qt::LeftButton) return;

    if (mWandSelected)
    {
        // The wand already selected on press; a click must not deselect it now
        mWandSelected = false;
        mEditor->undoRedo()->record(mUndoStateId, typeName());
        mScribbleArea->updateToolCursor();
        mScribbleArea->updateFrame();
        return;
    }

    if (mDrawingLasso)
    {
        endLasso();
        mEditor->undoRedo()->record(mUndoStateId, typeName());
        mStartMoveMode = MoveMode::NONE;
        mMoveMode = MoveMode::NONE;
        mScribbleArea->updateToolCursor();
        mScribbleArea->updateFrame();
        return;
    }

    QPointF canvasPos = event->canvasPos();
    if (currentLayer->type() == Layer::BITMAP) {
        canvasPos = canvasPos.toPoint();
    }

    // if there's a small very small distance between current and last point
    // discard the selection...
    // TODO: improve by adding a timer to check if the user is deliberately selecting
    if (QLineF(mAnchorOriginPoint, canvasPos).length() < 1.0)
    {
        mEditor->deselectAll();
    }
    else if (maybeDeselect(canvasPos))
    {
        mEditor->deselectAll();
    }
    else
    {
        mSelectionRect = mEditor->select()->mapToSelection(mEditor->select()->mySelectionRect()).boundingRect();
        keepSelection(currentLayer);
    }

    mEditor->undoRedo()->record(mUndoStateId, typeName());

    mStartMoveMode = MoveMode::NONE;
    mMoveMode = MoveMode::NONE;

    mScribbleArea->updateToolCursor();
    mScribbleArea->updateFrame();
}

bool SelectTool::maybeDeselect(const QPointF& pos)
{
    return ((!isSelectionPointValid(pos) && mEditor->select()->getMoveMode() == MoveMode::NONE)
            || !mEditor->select()->mySelectionRect().isValid());
}

/**
 * @brief SelectTool::keepSelection
 * Keep selection rect and normalize if invalid
 */
void SelectTool::keepSelection(Layer* currentLayer)
{
    if (currentLayer->type() == Layer::VECTOR)
    {
        VectorImage* vectorImage = static_cast<LayerVector*>(currentLayer)->getLastVectorImageAtFrame(mEditor->currentFrame());
        if (vectorImage == nullptr) { return; }
        auto selectMan = mEditor->select();
        selectMan->setSelection(vectorImage->getSelectionRect(), false);
    }
}

void SelectTool::controlOffsetOrigin(QPointF currentPoint, QPointF anchorPoint, Layer::LAYER_TYPE layerType)
{
    if (mStartMoveMode != MoveMode::NONE) {
        QRectF newSelection = mSelectionRect;

        QPointF offset = offsetFromPressPos(currentPoint);
        if (mStartMoveMode == MoveMode::TOPLEFT) {
            newSelection.adjust(offset.x(), offset.y(), 0, 0);
        } else if (mStartMoveMode == MoveMode::TOPRIGHT) {
            newSelection.adjust(0, offset.y(), offset.x(), 0);
        } else if (mStartMoveMode == MoveMode::BOTTOMRIGHT) {
            newSelection.adjust(0, 0, offset.x(), offset.y());
        } else if (mStartMoveMode == MoveMode::BOTTOMLEFT) {
            newSelection.adjust(offset.x(), 0, 0, offset.y());
        } else {
            newSelection.translate(offset.x(), offset.y());
        }

        newSelection = newSelection.normalized();
        if (newSelection.isValid()) {
            mEditor->select()->setSelection(newSelection, layerType == Layer::BITMAP);
        }
    } else {
        manageSelectionOrigin(currentPoint, anchorPoint, layerType);
    }
}

/**
 * @brief SelectTool::manageSelectionOrigin
 * switches anchor point when crossing threshold
 */
void SelectTool::manageSelectionOrigin(QPointF currentPoint, QPointF originPoint, Layer::LAYER_TYPE layerType)
{
    qreal mouseX = currentPoint.x();
    qreal mouseY = currentPoint.y();

    QRectF selectRect = mSelectionRect;

    if (mouseX <= originPoint.x())
    {
        selectRect.setLeft(mouseX);
        selectRect.setRight(originPoint.x());
    }
    else
    {
        selectRect.setLeft(originPoint.x());
        selectRect.setRight(mouseX);
    }

    if (mouseY <= originPoint.y())
    {
        selectRect.setTop(mouseY);
        selectRect.setBottom(originPoint.y());
    }
    else
    {
        selectRect.setTop(originPoint.y());
        selectRect.setBottom(mouseY);
    }

    if (selectRect.width() <= 0) {
        selectRect.setWidth(1);
    }
    if (selectRect.height() <= 0) {
        selectRect.setHeight(1);
    }
    editor()->select()->setSelection(selectRect, layerType == Layer::BITMAP);
}

bool SelectTool::keyPressEvent(QKeyEvent* event)
{
    switch (event->key())
    {
    case Qt::Key_Alt:
        if (mEditor->tools()->setTemporaryTool(MOVE, {}, Qt::AltModifier))
        {
            return true;
        }
        break;
    default:
        break;
    }

    // Follow the generic behavior anyway
    return TransformTool::keyPressEvent(event);
}

QPointF SelectTool::offsetFromPressPos(const QPointF& pos)
{
    return pos - mPressPoint;
}

namespace {
// Max per-channel difference for two pixels to belong to the same wand region
constexpr int kWandTolerance = 32;
// Magnetic lasso: search radius around the cursor, in canvas pixels, and the minimum edge strength to snap
constexpr int kMagneticRadius = 8;
constexpr int kMagneticMinEdge = 40;

BitmapImage* bitmapAtCurrentFrame(Editor* editor)
{
    Layer* layer = editor->layers()->currentLayer();
    if (layer == nullptr || layer->type() != Layer::BITMAP) { return nullptr; }
    BitmapImage* image = static_cast<LayerBitmap*>(layer)->getLastBitmapImageAtFrame(editor->currentFrame());
    if (image == nullptr || !image->isLoaded()) { return nullptr; }
    return image;
}

bool sameColor(QRgb a, QRgb b)
{
    return qAbs(qRed(a) - qRed(b)) <= kWandTolerance
        && qAbs(qGreen(a) - qGreen(b)) <= kWandTolerance
        && qAbs(qBlue(a) - qBlue(b)) <= kWandTolerance
        && qAbs(qAlpha(a) - qAlpha(b)) <= kWandTolerance;
}
}

/**
 * @brief SelectTool::wandRegion
 * Flood fill of pixels similar to the one under @p pos, returned as a path in canvas coordinates.
 */
QPainterPath SelectTool::wandRegion(const QPointF& pos) const
{
    QPainterPath path;
    BitmapImage* image = bitmapAtCurrentFrame(mEditor);
    if (image == nullptr) { return path; }

    const QRect bounds = image->bounds();
    const QPoint start = pos.toPoint();
    if (!bounds.contains(start)) { return path; }

    const QImage* img = image->image();
    const int w = bounds.width();
    const int h = bounds.height();
    const QPoint seedLocal = start - bounds.topLeft();
    const QRgb seed = img->pixel(seedLocal.x(), seedLocal.y());

    QVector<bool> selected(w * h, false);
    QVector<int> stack;
    stack.append(seedLocal.y() * w + seedLocal.x());
    selected[stack.last()] = true;

    while (!stack.isEmpty())
    {
        const int index = stack.takeLast();
        const int x = index % w;
        const int y = index / w;

        const int nx[4] = { x - 1, x + 1, x, x };
        const int ny[4] = { y, y, y - 1, y + 1 };
        for (int i = 0; i < 4; ++i)
        {
            if (nx[i] < 0 || ny[i] < 0 || nx[i] >= w || ny[i] >= h) { continue; }
            const int neighbour = ny[i] * w + nx[i];
            if (selected[neighbour]) { continue; }
            if (!sameColor(img->pixel(nx[i], ny[i]), seed)) { continue; }
            selected[neighbour] = true;
            stack.append(neighbour);
        }
    }

    // One rectangle per horizontal run of selected pixels, in canvas coordinates
    for (int y = 0; y < h; ++y)
    {
        int x = 0;
        while (x < w)
        {
            if (!selected[y * w + x]) { ++x; continue; }
            const int runStart = x;
            while (x < w && selected[y * w + x]) { ++x; }
            path.addRect(QRectF(bounds.left() + runStart, bounds.top() + y, x - runStart, 1));
        }
    }
    return path;
}

void SelectTool::selectWithWand(const QPointF& pos)
{
    mWandSelected = true;

    const QPainterPath path = wandRegion(pos);
    const QRectF bounds = path.boundingRect();
    if (path.isEmpty() || bounds.width() < 1 || bounds.height() < 1)
    {
        mEditor->deselectAll();
        return;
    }

    auto selectMan = mEditor->select();
    selectMan->setSelection(bounds, true);
    selectMan->setSelectionPath(path);
    mScribbleArea->updateFrame();
}

/**
 * @brief SelectTool::snapToEdge
 * Moves @p pos to the strongest edge pixel within a small radius, so a magnetic lasso follows outlines.
 * Returns @p pos unchanged when no edge is close enough.
 */
QPointF SelectTool::snapToEdge(const QPointF& pos) const
{
    BitmapImage* image = bitmapAtCurrentFrame(mEditor);
    if (image == nullptr) { return pos; }

    const QRect bounds = image->bounds();
    const QImage* img = image->image();
    const QPoint centre = pos.toPoint();

    QPoint best = centre;
    int bestStrength = kMagneticMinEdge;

    for (int dy = -kMagneticRadius; dy <= kMagneticRadius; ++dy)
    {
        for (int dx = -kMagneticRadius; dx <= kMagneticRadius; ++dx)
        {
            const QPoint candidate = centre + QPoint(dx, dy);
            // Need both neighbours inside the image to measure the gradient
            if (!bounds.adjusted(1, 1, -1, -1).contains(candidate)) { continue; }

            const QPoint local = candidate - bounds.topLeft();
            const int gx = qAbs(qGray(img->pixel(local.x() + 1, local.y())) - qGray(img->pixel(local.x() - 1, local.y())));
            const int gy = qAbs(qGray(img->pixel(local.x(), local.y() + 1)) - qGray(img->pixel(local.x(), local.y() - 1)));
            const int strength = gx + gy;
            if (strength > bestStrength)
            {
                bestStrength = strength;
                best = candidate;
            }
        }
    }
    return QPointF(best);
}
