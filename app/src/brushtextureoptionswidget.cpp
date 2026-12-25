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

#include "brushtextureoptionswidget.h"

#include <QCheckBox>

#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QVBoxLayout>

#include "brushtiplibrary.h"
#include "brushtool.h"
#include "editor.h"
#include "styledfiledialog.h"
#include "spinslider.h"
#include "toolmanager.h"

namespace {
// TextureMode value of the stamp (Special) tip.
constexpr int kStampMode = 1;
constexpr int kTipIconSize = 32;
constexpr int kTipCellSize = 44;
// The grid starts at three rows; the splitter lets the user change it.
constexpr int kGridRows = 3;
}

BrushTextureOptionsWidget::BrushTextureOptionsWidget(Editor* editor, QWidget* parent) :
    BaseWidget(parent),
    mEditor(editor)
{
    mContent = new QWidget;

    // Top part: the tip grid with its actions. The splitter handle below it resizes the grid.
    QWidget* tipPanel = new QWidget;
    QLabel* heading = new QLabel(tr("Imported tips"));

    mTipGrid = new QListWidget;
    mTipGrid->setViewMode(QListView::IconMode);
    mTipGrid->setFlow(QListView::LeftToRight);
    mTipGrid->setWrapping(true);
    mTipGrid->setResizeMode(QListView::Adjust);
    mTipGrid->setMovement(QListView::Static);
    mTipGrid->setSelectionMode(QAbstractItemView::SingleSelection);
    mTipGrid->setIconSize(QSize(kTipIconSize, kTipIconSize));
    mTipGrid->setGridSize(QSize(kTipCellSize, kTipCellSize));
    mTipGrid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mTipGrid->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    mImportButton = new QPushButton(tr("Import..."));
    mInstallButton = new QPushButton(tr("Install pack..."));
    mInstallButton->setToolTip(tr("Install every image of a folder as tips"));
    mDeleteButton = new QPushButton;
    mDeleteButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    mDeleteButton->setToolTip(tr("Delete the selected tip"));
    mDeleteButton->setEnabled(false);

    QHBoxLayout* actions = new QHBoxLayout;
    actions->setContentsMargins(0, 0, 0, 0);
    actions->addWidget(mImportButton);
    actions->addWidget(mInstallButton);
    actions->addWidget(mDeleteButton);

    mStatusLabel = new QLabel;
    mStatusLabel->setWordWrap(true);

    QVBoxLayout* tipLayout = new QVBoxLayout(tipPanel);
    tipLayout->setContentsMargins(0, 0, 0, 0);
    tipLayout->addWidget(heading);
    tipLayout->addWidget(mTipGrid, 1);
    tipLayout->addLayout(actions);
    tipLayout->addWidget(mStatusLabel);

    // Bottom part: the sliders.
    QWidget* settingsPanel = new QWidget;
    mStrengthSlider = new SpinSlider;
    mRotationSlider = new SpinSlider;
    mRandomnessSlider = new SpinSlider;
    mFollowDirectionBox = new QCheckBox(tr("Follow direction"));
    mFollowDirectionBox->setToolTip(tr("Rotate the tip along the direction of the stroke"));

    QVBoxLayout* settingsLayout = new QVBoxLayout(settingsPanel);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    settingsLayout->addWidget(mStrengthSlider);
    // Strength has no effect on stamp tips yet; it is kept (hidden) for when a texture
    // can be placed under a tip. Show it again by removing this line.
    mStrengthSlider->setVisible(false);
    settingsLayout->addWidget(mRotationSlider);
    settingsLayout->addWidget(mRandomnessSlider);
    settingsLayout->addWidget(mFollowDirectionBox);

    mSplitter = new QSplitter(Qt::Vertical);
    mSplitter->setChildrenCollapsible(false);
    mSplitter->addWidget(tipPanel);
    mSplitter->addWidget(settingsPanel);
    mSplitter->setStretchFactor(1, 1);
    // Three rows of tips at first, then the sliders.
    mSplitter->setSizes({ kGridRows * kTipCellSize + 130, 200 });

    QVBoxLayout* contentLayout = new QVBoxLayout(mContent);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->addWidget(mSplitter);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mContent);
}

BrushTool* BrushTextureOptionsWidget::brushTool() const
{
    if (!mEditor || !mEditor->tools()) {
        return nullptr;
    }
    return static_cast<BrushTool*>(mEditor->tools()->getTool(BRUSH));
}

void BrushTextureOptionsWidget::initUI()
{
    mStrengthSlider->init(tr("Strength"), SpinSlider::LINEAR, 0.0, 100.0);
    mRotationSlider->init(tr("Rotation"), SpinSlider::LINEAR, 0.0, 360.0);
    mRandomnessSlider->init(tr("Randomness"), SpinSlider::LINEAR, 0.0, 100.0);

    connect(mImportButton, &QPushButton::clicked, this, &BrushTextureOptionsWidget::onImportImage);
    connect(mInstallButton, &QPushButton::clicked, this, &BrushTextureOptionsWidget::onInstallPack);
    connect(mDeleteButton, &QPushButton::clicked, this, &BrushTextureOptionsWidget::onDeleteTip);
    connect(mTipGrid, &QListWidget::itemClicked, this, &BrushTextureOptionsWidget::onTipClicked);
    connect(mTipGrid, &QListWidget::currentItemChanged, this, [this] { updateButtons(); });

    connect(mStrengthSlider, &SpinSlider::valueChanged, this, [this](qreal value) {
        if (BrushTool* tool = brushTool()) { tool->setTextureStrength(value); }
    });
    connect(mRotationSlider, &SpinSlider::valueChanged, this, [this](qreal value) {
        if (BrushTool* tool = brushTool()) { tool->setTextureRotation(value); }
    });
    connect(mFollowDirectionBox, &QCheckBox::clicked, this, [this](bool enabled) {
        if (BrushTool* tool = brushTool()) { tool->setTextureFollowDirection(enabled); }
    });
    connect(mRandomnessSlider, &SpinSlider::valueChanged, this, [this](qreal value) {
        if (BrushTool* tool = brushTool()) { tool->setTextureRandomness(value); }
    });

    // Switching between Round and Special happens in the Brush Tip panel,
    // so this panel follows the tip type whenever it changes.
    if (BrushTool* tool = brushTool()) {
        connect(tool, &StrokeTool::textureModeChanged, this, &BrushTextureOptionsWidget::updateUI);
    }

    updateUI();
}

void BrushTextureOptionsWidget::updateUI()
{
    BrushTool* tool = brushTool();
    if (!tool) {
        return;
    }

    const StrokeToolProperties& props = tool->strokeToolProperties();

    mContent->setVisible(props.textureMode() == kStampMode);

    {
        QSignalBlocker blocker(mStrengthSlider);
        mStrengthSlider->setValue(props.textureStrength());
    }
    {
        QSignalBlocker blocker(mRotationSlider);
        mRotationSlider->setValue(props.textureRotation());
    }
    {
        QSignalBlocker blocker(mRandomnessSlider);
        mRandomnessSlider->setValue(props.textureRandomness());
    }
    {
        QSignalBlocker blocker(mFollowDirectionBox);
        mFollowDirectionBox->setChecked(props.textureFollowDirection());
    }

    refreshTipGrid();
}

void BrushTextureOptionsWidget::refreshTipGrid()
{
    BrushTool* tool = brushTool();
    const QString current = tool ? tool->texturePath() : QString();

    QSignalBlocker blocker(mTipGrid);
    mTipGrid->clear();
    for (const QString& path : BrushTipLibrary::tips()) {
        QListWidgetItem* item = new QListWidgetItem(QIcon(path), QString());
        item->setToolTip(QFileInfo(path).completeBaseName());
        item->setData(Qt::UserRole, path);
        mTipGrid->addItem(item);
        if (path == current) {
            mTipGrid->setCurrentItem(item);
        }
    }
    updateButtons();
}

void BrushTextureOptionsWidget::updateButtons()
{
    mDeleteButton->setEnabled(mTipGrid->currentItem() != nullptr);
}

void BrushTextureOptionsWidget::showStatus(const QString& text)
{
    mStatusLabel->setText(text);
}

void BrushTextureOptionsWidget::onTipClicked(QListWidgetItem* item)
{
    BrushTool* tool = brushTool();
    if (!tool || !item) {
        return;
    }

    const QString path = item->data(Qt::UserRole).toString();
    if (!tool->setTexturePath(path)) {
        showStatus(tr("Could not load this tip."));
        return;
    }
    showStatus(QString());
}

void BrushTextureOptionsWidget::onImportImage()
{
    BrushTool* tool = brushTool();
    if (!tool) {
        return;
    }

    // Only image files are listed.
    const QString imageFilter = tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff *.webp)");
    const QString path = StyledFileDialog::getOpenFileName(this, tr("Import tip image"), QString(), imageFilter);
    if (path.isEmpty()) {
        return;
    }

    // The tip is copied into the tips folder, so the grid keeps it after the original moves.
    const QStringList imported = BrushTipLibrary::importTips(path);
    if (imported.isEmpty() || !tool->setTexturePath(imported.first())) {
        showStatus(tr("Could not load this image."));
        return;
    }

    showStatus(QString());
    refreshTipGrid();
}

void BrushTextureOptionsWidget::onInstallPack()
{
    BrushTool* tool = brushTool();
    if (!tool) {
        return;
    }

    // The warning sits in the options panel of the folder dialog.
    StyledFileDialog dialog(this, tr("Choose a folder with tip images"), QString(), QString(),
                            StyledFileDialog::Mode::Directory);
    QLabel* warning = new QLabel(tr("Too heavy files can take longer to load or crash. Be careful."));
    warning->setWordWrap(true);
    warning->setStyleSheet(QStringLiteral("color: #d08a00;"));
    dialog.optionsLayout()->addWidget(warning);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const QString folder = dialog.selectedPaths().value(0);
    if (folder.isEmpty()) {
        return;
    }

    const int installed = BrushTipLibrary::installPack(folder);
    if (installed == 0) {
        showStatus(tr("No tip images found in that folder."));
    } else {
        showStatus(tr("Installed %n tip(s).", "", installed));
    }
    refreshTipGrid();
}

void BrushTextureOptionsWidget::onDeleteTip()
{
    BrushTool* tool = brushTool();
    QListWidgetItem* item = mTipGrid->currentItem();
    if (!tool || !item) {
        return;
    }

    const QString path = item->data(Qt::UserRole).toString();
    const QString name = QFileInfo(path).completeBaseName();

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Delete tip"),
        tr("Delete the tip \"%1\"? This cannot be undone.").arg(name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    if (!BrushTipLibrary::removeTip(path)) {
        showStatus(tr("Could not delete this tip."));
        return;
    }

    // If the deleted tip was the active one, the brush goes back to having no tip image.
    if (tool->texturePath() == path) {
        tool->setTexturePath(QString());
    }

    showStatus(tr("Tip deleted."));
    refreshTipGrid();
}
