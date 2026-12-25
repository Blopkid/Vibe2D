#include "brushpresetsdocker.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStyle>
#include <QVBoxLayout>

#include "basetool.h"
#include "editor.h"
#include "stroketool.h"
#include "toolmanager.h"

namespace {

const char* kFileName = "brush_presets.json";
const char* kKeyFolders = "folders";
const char* kKeyPresets = "presets";
const char* kKeyName = "name";
const char* kKeyFolder = "folder";
const char* kKeyParams = "params";

const int kRoleName = Qt::UserRole;

const QSize kPreviewSize(160, 36);
const int kCellSpacing = 4;
const int kGroupIndent = 18;   // left indent of brushes inside a folder
const int kHeaderHeight = 30;
const int kLabelHeight = 26;
const QString kNoFolderLabel = QStringLiteral("(sin carpeta)");

/// The preset being dragged. Set while a drag is running, so any list or header
/// in this docker can tell where the preset came from.
struct DragPayload {
    bool valid = false;
    QString name;
    QString folder;
};
DragPayload gDrag;

QString presetsFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dir).filePath(QString::fromLatin1(kFileName));
}

struct Store {
    QStringList folders;
    QJsonArray presets;
};

Store readStore()
{
    Store store;
    QFile file(presetsFilePath());
    if (!file.open(QIODevice::ReadOnly)) { return store; }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    for (const QJsonValue& v : root.value(QLatin1String(kKeyFolders)).toArray()) {
        store.folders << v.toString();
    }
    store.presets = root.value(QLatin1String(kKeyPresets)).toArray();
    // Folders referenced by presets always exist, even if the list was not saved.
    for (const QJsonValue& v : store.presets) {
        const QString folder = v.toObject().value(QLatin1String(kKeyFolder)).toString();
        if (!folder.isEmpty() && !store.folders.contains(folder)) { store.folders << folder; }
    }
    return store;
}

bool writeStore(const Store& store)
{
    const QString path = presetsFilePath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) { return false; }

    QJsonArray folders;
    for (const QString& f : store.folders) { folders.append(f); }

    QJsonObject root;
    root.insert(QLatin1String(kKeyFolders), folders);
    root.insert(QLatin1String(kKeyPresets), store.presets);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) { return false; }
    return file.write(QJsonDocument(root).toJson()) >= 0;
}

int indexOfPreset(const QJsonArray& presets, const QString& name, const QString& folder)
{
    for (int i = 0; i < presets.size(); ++i) {
        const QJsonObject o = presets.at(i).toObject();
        if (o.value(QLatin1String(kKeyName)).toString() == name
            && o.value(QLatin1String(kKeyFolder)).toString() == folder) {
            return i;
        }
    }
    return -1;
}

/// Reads the brush parameters from the tool. Texture image paths are not stored,
/// because they depend on the machine.
QJsonObject captureParams(const StrokeTool* tool)
{
    const StrokeToolProperties& p = tool->strokeToolProperties();
    QJsonObject o;
    o.insert("width", p.width());
    o.insert("feather", p.feather());
    o.insert("featherEnabled", p.featherEnabled());
    o.insert("stabilizerLevel", p.stabilizerLevel());
    o.insert("pressureEnabled", p.pressureEnabled());
    o.insert("invisibilityEnabled", p.invisibilityEnabled());
    o.insert("antiAliasingEnabled", p.AntiAliasingEnabled());
    o.insert("fillContourEnabled", p.fillContourEnabled());
    o.insert("tipType", p.tipType());
    o.insert("pressureOpacityEnabled", p.pressureOpacityEnabled());
    o.insert("alwaysFeatherEnabled", p.alwaysFeatherEnabled());
    o.insert("compositionMode", p.compositionMode());
    o.insert("opacity", p.opacity());
    o.insert("flow", p.flow());
    o.insert("spacing", p.spacing());
    o.insert("spacingPressureEnabled", p.spacingPressureEnabled());
    o.insert("textureMode", p.textureMode());
    o.insert("textureScale", p.textureScale());
    o.insert("textureStrength", p.textureStrength());
    o.insert("textureRotation", p.textureRotation());
    o.insert("textureRandomness", p.textureRandomness());
    o.insert("textureFollowDirection", p.textureFollowDirection());
    return o;
}

/// Writes the saved parameters back through the tool setters, so the tool
/// options UI is notified of every change. Missing keys keep their current value.
void applyParams(StrokeTool* tool, const QJsonObject& o)
{
    auto real = [&o](const char* key, qreal fallback) {
        return o.contains(QLatin1String(key)) ? o.value(QLatin1String(key)).toDouble() : fallback;
    };
    auto integer = [&o](const char* key, int fallback) {
        return o.contains(QLatin1String(key)) ? o.value(QLatin1String(key)).toInt() : fallback;
    };
    auto flag = [&o](const char* key, bool fallback) {
        return o.contains(QLatin1String(key)) ? o.value(QLatin1String(key)).toBool() : fallback;
    };

    const StrokeToolProperties& p = tool->strokeToolProperties();
    tool->setWidth(real("width", p.width()));
    tool->setFeather(real("feather", p.feather()));
    tool->setFeatherEnabled(flag("featherEnabled", p.featherEnabled()));
    tool->setStablizationLevel(integer("stabilizerLevel", p.stabilizerLevel()));
    tool->setPressureEnabled(flag("pressureEnabled", p.pressureEnabled()));
    tool->setStrokeInvisibleEnabled(flag("invisibilityEnabled", p.invisibilityEnabled()));
    tool->setAntiAliasingEnabled(flag("antiAliasingEnabled", p.AntiAliasingEnabled()));
    tool->setFillContourEnabled(flag("fillContourEnabled", p.fillContourEnabled()));
    tool->setTipType(integer("tipType", p.tipType()));
    tool->setPressureOpacityEnabled(flag("pressureOpacityEnabled", p.pressureOpacityEnabled()));
    tool->setAlwaysFeatherEnabled(flag("alwaysFeatherEnabled", p.alwaysFeatherEnabled()));
    tool->setCompositionMode(integer("compositionMode", p.compositionMode()));
    tool->setOpacity(real("opacity", p.opacity()));
    tool->setFlow(real("flow", p.flow()));
    tool->setSpacing(real("spacing", p.spacing()));
    tool->setSpacingPressureEnabled(flag("spacingPressureEnabled", p.spacingPressureEnabled()));
    tool->setTextureMode(integer("textureMode", p.textureMode()));
    tool->setTextureScale(real("textureScale", p.textureScale()));
    tool->setTextureStrength(real("textureStrength", p.textureStrength()));
    tool->setTextureRotation(real("textureRotation", p.textureRotation()));
    tool->setTextureRandomness(real("textureRandomness", p.textureRandomness()));
    tool->setTextureFollowDirection(flag("textureFollowDirection", p.textureFollowDirection()));
}

/// Draws a short S-shaped stroke with round dabs, using the preset's size, spacing,
/// hardness and opacity. This is an approximation for browsing presets; it does not
/// run the real stroke engine and ignores the texture tip.
QIcon strokePreview(const QJsonObject& params)
{
    const StrokeToolProperties defaults;
    const qreal featherMax = defaults.getInfo(StrokeToolProperties::FEATHER_VALUE).maxReal();
    const qreal widthMax = defaults.getInfo(StrokeToolProperties::WIDTH_VALUE).maxReal();

    const qreal width = qBound(1.0, params.value("width").toDouble(4.0), widthMax);
    const qreal diameter = qMin<qreal>(width, kPreviewSize.height() - 6);
    const qreal spacing = qMax<qreal>(0.05, params.value("spacing").toDouble(10.0) / 100.0);
    const qreal opacity = qBound(0.0, params.value("opacity").toDouble(100.0) / 100.0, 1.0);
    // The hardness slider is the inverse of feather (see StrokeOptionsWidget).
    const qreal feather = qBound(0.0, params.value("feather").toDouble(0.0), featherMax);
    const qreal hardness = featherMax > 0 ? 1.0 - feather / featherMax : 1.0;

    QImage image(kPreviewSize * 2, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(2.0);
    image.fill(Qt::transparent);

    const QColor ink = QApplication::palette().color(QPalette::WindowText);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setOpacity(opacity);

    QPainterPath path;
    const qreal w = kPreviewSize.width();
    const qreal h = kPreviewSize.height();
    path.moveTo(10, h * 0.65);
    path.cubicTo(w * 0.35, h * 0.05, w * 0.55, h * 0.95, w - 10, h * 0.35);

    const qreal pitch = qMax<qreal>(1.0, diameter * spacing);
    const qreal length = path.length();
    for (qreal d = 0; d <= length; d += pitch) {
        const QPointF p = path.pointAtPercent(path.percentAtLength(d));
        QRadialGradient g(p, diameter / 2.0);
        QColor outer = ink;
        outer.setAlpha(0);
        g.setColorAt(0.0, ink);
        g.setColorAt(qBound(0.0, hardness, 0.99), ink);
        g.setColorAt(1.0, outer);
        painter.setPen(Qt::NoPen);
        painter.setBrush(g);
        painter.drawEllipse(p, diameter / 2.0, diameter / 2.0);
    }
    painter.end();
    return QIcon(QPixmap::fromImage(image));
}

} // namespace

// ---------------------------------------------------------------------------
// PresetListWidget
// ---------------------------------------------------------------------------

PresetListWidget::PresetListWidget(const QString& folder, QWidget* parent) :
    QListWidget(parent),
    mFolder(folder)
{
    setViewMode(QListView::IconMode);
    setFlow(QListView::LeftToRight);
    setWrapping(true);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setUniformItemSizes(true);
    setSpacing(kCellSpacing);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);

    connect(this, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        emit presetClicked(mFolder, item->data(kRoleName).toString());
    });
}

void PresetListWidget::updateGrid()
{
    const int cellWidth = qMax(60, (viewport()->width() - kCellSpacing * 3) / 2);
    const int cellHeight = kPreviewSize.height() + kLabelHeight;
    setGridSize(QSize(cellWidth, cellHeight));
    setIconSize(QSize(cellWidth - 12, kPreviewSize.height()));

    const int rows = qMax(1, (count() + 1) / 2);
    setFixedHeight(rows * (cellHeight + kCellSpacing) + 2 * frameWidth() + kCellSpacing);
}

void PresetListWidget::startDrag(Qt::DropActions supportedActions)
{
    if (const QListWidgetItem* item = currentItem()) {
        gDrag = DragPayload { true, item->data(kRoleName).toString(), mFolder };
    }
    QListWidget::startDrag(supportedActions);
    gDrag = DragPayload();
}

void PresetListWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (gDrag.valid) { event->acceptProposedAction(); } else { event->ignore(); }
}

void PresetListWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (gDrag.valid) { event->acceptProposedAction(); } else { event->ignore(); }
}

void PresetListWidget::dropEvent(QDropEvent* event)
{
    // The docker rebuilds the lists, so we only report the move and let it update the file.
    if (!gDrag.valid) { event->ignore(); return; }
    event->setDropAction(Qt::MoveAction);
    event->accept();
    emit presetDropped(gDrag.name, gDrag.folder, mFolder);
}

void PresetListWidget::resizeEvent(QResizeEvent* event)
{
    QListWidget::resizeEvent(event);
    updateGrid();
}

// ---------------------------------------------------------------------------
// FolderHeaderWidget
// ---------------------------------------------------------------------------

FolderHeaderWidget::FolderHeaderWidget(const QString& folder, QWidget* parent) :
    QToolButton(parent),
    mFolder(folder)
{
    const int side = 18;
    setCheckable(true);
    setChecked(true);
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setIcon(style()->standardIcon(QStyle::SP_DirIcon).pixmap(side, side));
    setIconSize(QSize(side, side));
    setText(QStringLiteral("\u25BE  %1").arg(folder));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(kHeaderHeight);
    // Same look as the preview cells: a bordered card that spans the full width.
    setStyleSheet(QStringLiteral("QToolButton { padding: 4px 8px; text-align: left;"
                                 " border: 1px solid palette(mid); border-radius: 4px; }"));
    setAcceptDrops(true);
    setContextMenuPolicy(Qt::CustomContextMenu);
    setAutoRaise(true);

    connect(this, &QToolButton::toggled, this, [this](bool expanded) {
        setText(QStringLiteral("%1  %2").arg(expanded ? QStringLiteral("\u25BE") : QStringLiteral("\u25B8"), mFolder));
    });
    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QMenu menu(this);
        QAction* remove = menu.addAction(tr("Delete folder"));
        if (menu.exec(mapToGlobal(pos)) == remove) { emit deleteFolderRequested(mFolder); }
    });
}

void FolderHeaderWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (gDrag.valid) { event->acceptProposedAction(); } else { event->ignore(); }
}

void FolderHeaderWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (gDrag.valid) { event->acceptProposedAction(); } else { event->ignore(); }
}

void FolderHeaderWidget::dropEvent(QDropEvent* event)
{
    if (!gDrag.valid) { event->ignore(); return; }
    event->setDropAction(Qt::MoveAction);
    event->accept();
    emit presetDropped(gDrag.name, gDrag.folder, mFolder);
}

// ---------------------------------------------------------------------------
// BrushPresetsDocker
// ---------------------------------------------------------------------------

BrushPresetsDocker::BrushPresetsDocker(QWidget* parent) :
    BaseDocker(parent)
{
    setWindowTitle(tr("Brush Presets", "Window title of the brush presets docker"));

    QWidget* inner = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(inner);
    layout->setContentsMargins(4, 4, 4, 4);

    mScroll = new QScrollArea;
    mScroll->setWidgetResizable(true);
    mScroll->setFrameShape(QFrame::NoFrame);
    mScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(mScroll, 1);

    QHBoxLayout* buttons = new QHBoxLayout;
    mNewFolderButton = new QPushButton(tr("New folder"));
    mSaveButton = new QPushButton(tr("Save"));
    mSaveButton->setToolTip(tr("Save the current brush parameters as a preset"));
    mDeleteButton = new QPushButton(tr("Delete"));
    buttons->addWidget(mNewFolderButton);
    buttons->addWidget(mSaveButton);
    buttons->addWidget(mDeleteButton);
    layout->addLayout(buttons);

    connect(mNewFolderButton, &QPushButton::clicked, this, &BrushPresetsDocker::onNewFolderClicked);
    connect(mSaveButton, &QPushButton::clicked, this, &BrushPresetsDocker::onSaveClicked);
    connect(mDeleteButton, &QPushButton::clicked, this, &BrushPresetsDocker::onDeleteClicked);

    setWidget(inner);
}

BrushPresetsDocker::~BrushPresetsDocker()
{
}

void BrushPresetsDocker::initUI()
{
    refresh();
}

void BrushPresetsDocker::updateUI()
{
    refresh();
}

StrokeTool* BrushPresetsDocker::brushTool() const
{
    if (editor() == nullptr || editor()->tools() == nullptr) { return nullptr; }
    StrokeTool* tool = editor()->tools()->currentStrokeTool();
    if (tool == nullptr || tool->type() != BRUSH) { return nullptr; }
    return tool;
}

void BrushPresetsDocker::setSelection(const QString& folder, const QString& name)
{
    mSelectedFolder = folder;
    mSelectedName = name;
    mHasSelection = true;
    mDeleteButton->setEnabled(true);
}

void BrushPresetsDocker::refresh()
{
    const Store store = readStore();
    const QIcon folderIcon = style()->standardIcon(QStyle::SP_DirIcon);

    QWidget* container = new QWidget;
    QVBoxLayout* sections = new QVBoxLayout(container);
    sections->setContentsMargins(0, 0, 0, 0);
    sections->setSpacing(6);

    auto makeList = [this, &store](const QString& folder) {
        PresetListWidget* list = new PresetListWidget(folder);
        for (const QJsonValue& value : store.presets) {
            const QJsonObject entry = value.toObject();
            if (entry.value(QLatin1String(kKeyFolder)).toString() != folder) { continue; }
            const QString name = entry.value(QLatin1String(kKeyName)).toString();
            QListWidgetItem* item = new QListWidgetItem(strokePreview(entry.value(QLatin1String(kKeyParams)).toObject()), name);
            item->setData(kRoleName, name);
            list->addItem(item);
        }
        connect(list, &PresetListWidget::presetClicked, this, &BrushPresetsDocker::onPresetClicked);
        connect(list, &PresetListWidget::presetDropped, this, &BrushPresetsDocker::onPresetDropped);
        return list;
    };

    for (const QString& folder : store.folders) {
        FolderHeaderWidget* header = new FolderHeaderWidget(folder);
        PresetListWidget* list = makeList(folder);
        // Brushes inside a folder are indented to show they are grouped.
        list->setContentsMargins(kGroupIndent, 0, 0, 0);
        const bool expanded = !mCollapsedFolders.contains(folder);
        header->setChecked(expanded);
        list->setVisible(expanded);

        connect(header, &QToolButton::toggled, this, [this, folder, list](bool checked) {
            list->setVisible(checked);
            if (checked) { mCollapsedFolders.removeAll(folder); }
            else if (!mCollapsedFolders.contains(folder)) { mCollapsedFolders << folder; }
        });
        connect(header, &FolderHeaderWidget::presetDropped, this, &BrushPresetsDocker::onPresetDropped);
        connect(header, &FolderHeaderWidget::deleteFolderRequested, this, &BrushPresetsDocker::onDeleteFolder);

        sections->addWidget(header);
        sections->addWidget(list);
    }

    // Presets without a folder go below the folders; the list is always there so it can be a drop target.
    sections->addWidget(makeList(QString()));
    sections->addStretch(1);

    // setWidget() does not take ownership of the old widget, so retire it ourselves.
    if (QWidget* old = mScroll->takeWidget()) { old->deleteLater(); }
    mScroll->setWidget(container);

    if (mHasSelection) {
        const bool stillExists = [&] {
            for (const QJsonValue& v : store.presets) {
                const QJsonObject o = v.toObject();
                if (o.value(QLatin1String(kKeyName)).toString() == mSelectedName
                    && o.value(QLatin1String(kKeyFolder)).toString() == mSelectedFolder) { return true; }
            }
            return false;
        }();
        if (!stillExists) { mHasSelection = false; }
    }
    mDeleteButton->setEnabled(mHasSelection);
}

void BrushPresetsDocker::onNewFolderClicked()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New folder"), tr("Folder name:"),
                                               QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty()) { return; }

    Store store = readStore();
    if (store.folders.contains(name)) { return; }
    store.folders << name;
    if (!writeStore(store)) {
        QMessageBox::warning(this, tr("Brush Presets"), tr("Could not write the presets file:\n%1").arg(presetsFilePath()));
        return;
    }
    refresh();
}

void BrushPresetsDocker::onSaveClicked()
{
    StrokeTool* tool = brushTool();
    if (tool == nullptr) {
        QMessageBox::information(this, tr("Brush Presets"), tr("Select the Brush tool to save a preset."));
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save brush preset"),
                                               tr("Preset name:"), QLineEdit::Normal,
                                               QString(), &ok).trimmed();
    if (!ok || name.isEmpty()) { return; }

    Store store = readStore();

    QStringList choices { kNoFolderLabel };
    choices << store.folders;
    int defaultIndex = 0;
    if (mHasSelection && !mSelectedFolder.isEmpty()) { defaultIndex = choices.indexOf(mSelectedFolder); }

    const QString picked = QInputDialog::getItem(this, tr("Save brush preset"), tr("Folder:"),
                                                 choices, qMax(0, defaultIndex), true, &ok).trimmed();
    if (!ok) { return; }
    const QString folder = (picked.isEmpty() || picked == kNoFolderLabel) ? QString() : picked;
    if (!folder.isEmpty() && !store.folders.contains(folder)) { store.folders << folder; }

    QJsonObject entry;
    entry.insert(QLatin1String(kKeyName), name);
    entry.insert(QLatin1String(kKeyFolder), folder);
    entry.insert(QLatin1String(kKeyParams), captureParams(tool));

    // Saving with the same name and folder replaces that preset.
    const int index = indexOfPreset(store.presets, name, folder);
    if (index >= 0) { store.presets.replace(index, entry); } else { store.presets.append(entry); }

    if (!writeStore(store)) {
        QMessageBox::warning(this, tr("Brush Presets"), tr("Could not write the presets file:\n%1").arg(presetsFilePath()));
        return;
    }
    refresh();
}

void BrushPresetsDocker::applyPreset(const QString& folder, const QString& name)
{
    StrokeTool* tool = brushTool();
    if (tool == nullptr) {
        QMessageBox::information(this, tr("Brush Presets"), tr("Select the Brush tool to apply a preset."));
        return;
    }
    const Store store = readStore();
    const int index = indexOfPreset(store.presets, name, folder);
    if (index >= 0) {
        applyParams(tool, store.presets.at(index).toObject().value(QLatin1String(kKeyParams)).toObject());
    }
}

void BrushPresetsDocker::onPresetClicked(const QString& folder, const QString& name)
{
    setSelection(folder, name);
    applyPreset(folder, name);
}

void BrushPresetsDocker::onPresetDropped(const QString& name, const QString& fromFolder, const QString& toFolder)
{
    if (fromFolder == toFolder) { return; }

    Store store = readStore();
    const int index = indexOfPreset(store.presets, name, fromFolder);
    if (index < 0) { return; }
    if (indexOfPreset(store.presets, name, toFolder) >= 0) {
        QMessageBox::information(this, tr("Brush Presets"),
                                 tr("A preset named \"%1\" already exists in that folder.").arg(name));
        return;
    }

    if (!toFolder.isEmpty() && !store.folders.contains(toFolder)) { store.folders << toFolder; }
    QJsonObject entry = store.presets.at(index).toObject();
    entry.insert(QLatin1String(kKeyFolder), toFolder);
    store.presets.replace(index, entry);

    if (mHasSelection && mSelectedName == name && mSelectedFolder == fromFolder) {
        setSelection(toFolder, name);
    }
    if (!writeStore(store)) {
        QMessageBox::warning(this, tr("Brush Presets"), tr("Could not write the presets file:\n%1").arg(presetsFilePath()));
        return;
    }
    refresh();
}

void BrushPresetsDocker::onDeleteClicked()
{
    if (!mHasSelection) { return; }

    const auto answer = QMessageBox::question(this, tr("Delete brush preset"),
        tr("Delete the preset \"%1\"?").arg(mSelectedName));
    if (answer != QMessageBox::Yes) { return; }

    Store store = readStore();
    const int index = indexOfPreset(store.presets, mSelectedName, mSelectedFolder);
    if (index >= 0) { store.presets.removeAt(index); }
    mHasSelection = false;

    if (!writeStore(store)) {
        QMessageBox::warning(this, tr("Brush Presets"), tr("Could not write the presets file:\n%1").arg(presetsFilePath()));
    }
    refresh();
}

void BrushPresetsDocker::onDeleteFolder(const QString& folder)
{
    Store store = readStore();
    int count = 0;
    for (const QJsonValue& v : store.presets) {
        if (v.toObject().value(QLatin1String(kKeyFolder)).toString() == folder) { ++count; }
    }
    const auto answer = QMessageBox::question(this, tr("Delete folder"),
        tr("Delete the folder \"%1\" and its %2 preset(s)?").arg(folder).arg(count));
    if (answer != QMessageBox::Yes) { return; }

    store.folders.removeAll(folder);
    QJsonArray kept;
    for (const QJsonValue& v : store.presets) {
        if (v.toObject().value(QLatin1String(kKeyFolder)).toString() != folder) { kept.append(v); }
    }
    store.presets = kept;
    mCollapsedFolders.removeAll(folder);
    if (mHasSelection && mSelectedFolder == folder) { mHasSelection = false; }

    if (!writeStore(store)) {
        QMessageBox::warning(this, tr("Brush Presets"), tr("Could not write the presets file:\n%1").arg(presetsFilePath()));
    }
    refresh();
}
