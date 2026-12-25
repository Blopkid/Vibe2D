/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "brushtexture.h"

#include <QBrush>
#include <QPainter>
#include <QRadialGradient>
#include <QRandomGenerator>

#include <cmath>

namespace
{
// Upper bound for each cache. Caches are cleared when full instead of evicting
// single entries, which keeps the code simple for the few sizes a stroke uses.
const int kMaxCacheEntries = 32;

// Same colour stops as ScribbleArea::setGaussianGradient, at full opacity.
void applyFeatherStops(QGradient& gradient, const QColor& color, qreal offset)
{
    offset = qBound(0.0, offset, 100.0);

    const int r = color.red();
    const int g = color.green();
    const int b = color.blue();
    const int alpha = qRound(color.alphaF() * 255);
    const int alphaAdded = qRound((alpha * offset) / 100.0);

    gradient.setColorAt(0.0, QColor(r, g, b, alpha - alphaAdded));
    gradient.setColorAt(1.0, QColor(r, g, b, 0));
    gradient.setColorAt(1.0 - (offset / 100.0), QColor(r, g, b, alpha - alphaAdded));
}

quint64 cacheKey(int width, int height, int strengthPercent)
{
    return (quint64(width) << 40) | (quint64(height) << 16) | quint64(strengthPercent);
}
}

QImage BrushTexture::maskFromImage(const QImage& source)
{
    if (source.isNull()) {
        return QImage();
    }

    const QImage argb = source.convertToFormat(QImage::Format_ARGB32);
    QImage mask(argb.size(), QImage::Format_ARGB32);

    bool hasTransparency = false;
    for (int y = 0; y < argb.height() && !hasTransparency; y++) {
        const QRgb* row = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        for (int x = 0; x < argb.width(); x++) {
            if (qAlpha(row[x]) < 255) {
                hasTransparency = true;
                break;
            }
        }
    }

    for (int y = 0; y < argb.height(); y++) {
        const QRgb* in = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        QRgb* out = reinterpret_cast<QRgb*>(mask.scanLine(y));
        for (int x = 0; x < argb.width(); x++) {
            const int coverage = hasTransparency
                    ? qAlpha(in[x])
                    : 255 - qGray(in[x]);
            out[x] = qRgba(255, 255, 255, coverage);
        }
    }
    return mask;
}

bool BrushTexture::load(const QString& path)
{
    clear();
    if (path.isEmpty()) {
        return false;
    }

    const QImage image(path);
    if (image.isNull()) {
        return false;
    }

    mMask = maskFromImage(image);
    mPath = path;
    return true;
}

void BrushTexture::clear()
{
    mMask = QImage();
    mPath.clear();
    mTipCache.clear();
    mPatternCache.clear();
}

QImage BrushTexture::tip(int size, const QColor& color) const
{
    if (!isValid() || size < 1) {
        return QImage();
    }

    const quint64 key = (quint64(size) << 32) | quint64(color.rgba());
    const auto cached = mTipCache.constFind(key);
    if (cached != mTipCache.constEnd()) {
        return cached.value();
    }

    const QImage scaled = mMask.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    QImage result(size, size, QImage::Format_ARGB32);
    for (int y = 0; y < size; y++) {
        const QRgb* in = reinterpret_cast<const QRgb*>(scaled.constScanLine(y));
        QRgb* out = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (int x = 0; x < size; x++) {
            const int alpha = qAlpha(in[x]) * color.alpha() / 255;
            out[x] = qRgba(color.red(), color.green(), color.blue(), alpha);
        }
    }

    if (mTipCache.size() >= kMaxCacheEntries) {
        mTipCache.clear();
    }
    mTipCache.insert(key, result);
    return result;
}

QImage BrushTexture::patternTile(qreal scalePercent, qreal strengthPercent) const
{
    if (!isValid()) {
        return QImage();
    }

    const int width = qMax(1, qRound(mMask.width() * scalePercent / 100.0));
    const int height = qMax(1, qRound(mMask.height() * scalePercent / 100.0));
    const int strength = qRound(qBound(0.0, strengthPercent, 100.0));

    const quint64 key = cacheKey(width, height, strength);
    const auto cached = mPatternCache.constFind(key);
    if (cached != mPatternCache.constEnd()) {
        return cached.value();
    }

    const QImage scaled = mMask.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    // Strength 0 leaves the alpha at 255 (no effect), strength 100 keeps the coverage.
    QImage result(width, height, QImage::Format_ARGB32);
    for (int y = 0; y < height; y++) {
        const QRgb* in = reinterpret_cast<const QRgb*>(scaled.constScanLine(y));
        QRgb* out = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (int x = 0; x < width; x++) {
            const qreal coverage = qAlpha(in[x]);
            const int alpha = qRound(255 - (255 - coverage) * strength / 100.0);
            out[x] = qRgba(255, 255, 255, alpha);
        }
    }

    if (mPatternCache.size() >= kMaxCacheEntries) {
        mPatternCache.clear();
    }
    mPatternCache.insert(key, result);
    return result;
}

QImage BrushTexture::renderDab(const StrokeDab& dab, const QColor& color, QPoint& origin) const
{
    if (!isValid()) {
        return QImage();
    }

    if (dab.textureMode == TextureMode::Stamp) {
        // The tip size follows the brush Size alone; there is no separate texture scale.
        const int size = qMax(1, qRound(dab.width));
        const QImage upright = tip(size, color);
        if (upright.isNull()) {
            return QImage();
        }

        // Each dab gets its own angle: the fixed rotation plus a random offset
        // of up to half a turn each way at 100% randomness.
        qreal angle = dab.textureRotation;
        if (dab.textureFollowDirection) {
            angle += dab.directionAngle;
        }
        if (dab.textureRandomness > 0.0) {
            const qreal spread = dab.textureRandomness / 100.0 * 180.0;
            angle += (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * spread;
        }

        if (std::fmod(angle, 360.0) == 0.0) {
            origin = QPoint(qRound(dab.point.x() - size / 2.0),
                            qRound(dab.point.y() - size / 2.0));
            return upright;
        }

        // Rotating a square tip needs room for its diagonal. The rotated tip is
        // drawn centred in a square canvas of that size, which is then placed on
        // the dab point the same way as the upright tip.
        const int side = qCeil(size * 1.4142135623730951) + 2;
        origin = QPoint(qRound(dab.point.x() - side / 2.0),
                        qRound(dab.point.y() - side / 2.0));

        QImage rotated(side, side, QImage::Format_ARGB32_Premultiplied);
        rotated.fill(Qt::transparent);

        QPainter painter(&rotated);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.translate(side / 2.0, side / 2.0);
        painter.rotate(angle);
        painter.drawImage(QPointF(-size / 2.0, -size / 2.0), upright);
        painter.end();

        return rotated.convertToFormat(QImage::Format_ARGB32);
    }

    if (dab.textureMode == TextureMode::Pattern) {
        // A little margin keeps the anti-aliased edge of the dab inside the image.
        const int size = qMax(1, qRound(dab.width) + 2);
        origin = QPoint(qRound(dab.point.x() - size / 2.0),
                        qRound(dab.point.y() - size / 2.0));

        QImage dabImage(size, size, QImage::Format_ARGB32_Premultiplied);
        dabImage.fill(Qt::transparent);

        const QPointF local = dab.point - origin;
        const qreal radius = 0.5 * dab.width;

        QBrush shape(color, Qt::SolidPattern);
        if (dab.useFeather) {
            QRadialGradient gradient(local, radius);
            applyFeatherStops(gradient, color, dab.feather);
            shape = QBrush(gradient);
        }

        QPainter painter(&dabImage);
        painter.setRenderHint(QPainter::Antialiasing, dab.antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(shape);
        painter.drawEllipse(QRectF(local.x() - radius, local.y() - radius, dab.width, dab.width));

        // Multiply the dab alpha by the pattern. The painter is translated so its
        // user space is canvas space: the tile stays fixed on the canvas while the
        // stroke moves over it.
        painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        painter.translate(QPointF(-origin));
        const QImage tile = patternTile(dab.textureScale, dab.textureStrength);
        painter.fillRect(QRectF(origin, QSizeF(size, size)), QBrush(tile));
        painter.end();

        return dabImage;
    }

    return QImage();
}
