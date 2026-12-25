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
#include "tooloptionwidget.h"
#include "ui_tooloptions.h"

#include <QSettings>
#include <QDebug>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include "brushtextureoptionswidget.h"
#include "handoptionswidget.h"
#include "cameraoptionswidget.h"
#include "bucketoptionswidget.h"
#include "strokeoptionswidget.h"
#include "transformoptionswidget.h"
#include "spinslider.h"
#include "editor.h"
#include "util.h"
#include "layer.h"
#include "layermanager.h"
#include "stroketool.h"
#include "toolmanager.h"
#include "basewidget.h"


ToolOptionWidget::ToolOptionWidget(QWidget* parent) : BaseDocker(parent)
{
    setWindowTitle(tr("Options", "Window title of tool option panel like pen width, feather etc.."));

    QWidget* innerWidget = new QWidget;
    setWidget(innerWidget);
    ui = new Ui::ToolOptions;
    ui->setupUi(innerWidget);
}

ToolOptionWidget::~ToolOptionWidget()
{
    delete ui;
}

void ToolOptionWidget::initUI()
{
    mBucketOptionsWidget = new BucketOptionsWidget(editor(), this);
    mCameraOptionsWidget = new CameraOptionsWidget(editor(), this);

    mBucketOptionsWidget->setHidden(true);
    mCameraOptionsWidget->setHidden(true);

    mStrokeOptionsWidget = new StrokeOptionsWidget(editor(), this);

    mBrushTextureOptionsWidget = new BrushTextureOptionsWidget(editor(), this);
    mBrushTextureOptionsWidget->initUI();

    mTransformOptionsWidget = new TransformOptionsWidget(editor(), this);
    mHandOptionsWidget = new HandOptionsWidget(editor(), this);
    ui->scrollAreaWidgetContents->layout()->addWidget(mBucketOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addWidget(mCameraOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addWidget(mStrokeOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addWidget(mBrushTextureOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addWidget(mTransformOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addWidget(mHandOptionsWidget);
    ui->scrollAreaWidgetContents->layout()->addItem(new QSpacerItem(0, 0, QSizePolicy::MinimumExpanding, QSizePolicy::Expanding));

    // The category list sits under a "Properties" heading, in the left column of the splitter.
    QWidget* sectionColumn = new QWidget;
    QVBoxLayout* columnLayout = new QVBoxLayout(sectionColumn);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(2);
    QLabel* propertiesLabel = new QLabel(tr("Properties"));
    columnLayout->addWidget(propertiesLabel);
    columnLayout->addWidget(ui->sectionList);
    ui->sectionSplitter->insertWidget(0, sectionColumn);

    // Selecting a category on the left shows only that category on the right.
    connect(ui->sectionList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const int row = ui->sectionList->row(item);
        if (row < 0 || row >= mNavSections.size()) { return; }
        mSelectedWidget = mNavSections.at(row).widget;
        applySelection();
    });

    // Initial width of the category list; the splitter handle lets the user resize it.
    ui->sectionSplitter->setSizes({ 88, 200 });
    ui->sectionSplitter->setStretchFactor(1, 1);

    makeConnectionToEditor(editor());
    updateUI();
}

void ToolOptionWidget::updateUI()
{
    BaseTool* currentTool = editor()->tools()->currentTool();
    Q_ASSERT(currentTool);

    updateUIForTool(currentTool);
}

void ToolOptionWidget::makeConnectionToEditor(Editor* editor)
{
    connect(editor->tools(), &ToolManager::toolChanged, this, &ToolOptionWidget::onToolChanged);
    connect(editor->tools(), &ToolManager::toolsReset, this, &ToolOptionWidget::onToolsReset);
    connect(editor->layers(), &LayerManager::currentLayerChanged, this, &ToolOptionWidget::onLayerChanged);
}

void ToolOptionWidget::setWidgetVisibility(BaseWidget* widget, bool isVisible)
{
    widget->setVisible(isVisible);

    if (isVisible) {
        widget->updateUI();
    }
}

void ToolOptionWidget::updateUIForTool(BaseTool* tool)
{
    setWidgetVisibility(mBucketOptionsWidget, tool->type() == BUCKET);
    setWidgetVisibility(mCameraOptionsWidget, tool->type() == CAMERA);
    setWidgetVisibility(mTransformOptionsWidget, editor()->tools()->isTransformTool(tool));
    setWidgetVisibility(mHandOptionsWidget, tool->type() == HAND);

    // The brush has one category, Brush Tip, which holds the tip type switch and its settings.
    rebuildSectionList(tool);
}

void ToolOptionWidget::rebuildSectionList(BaseTool* tool)
{
    const bool isStroke = editor()->tools()->isStrokeTool(tool);
    const bool isBrush = tool->type() == BRUSH;

    mNavSections.clear();
    if (isStroke) {
        mNavSections.append({ isBrush ? tr("Brush Tip") : tr("Main"), mStrokeOptionsWidget });
    }

    // Keep the current category if this tool still offers it; otherwise fall back to the first one.
    bool stillListed = false;
    for (const SectionEntry& entry : mNavSections) {
        stillListed = stillListed || entry.widget == mSelectedWidget;
    }
    if (!stillListed) {
        mSelectedWidget = mNavSections.isEmpty() ? nullptr : mNavSections.first().widget;
    }

    ui->sectionList->blockSignals(true);
    ui->sectionList->clear();
    for (const SectionEntry& entry : mNavSections) {
        ui->sectionList->addItem(entry.title);
    }
    ui->sectionList->blockSignals(false);
    ui->sectionList->setVisible(!mNavSections.isEmpty());

    applySelection();
}

void ToolOptionWidget::applySelection()
{
    // Only the selected category is visible; every other category stays hidden.
    setWidgetVisibility(mStrokeOptionsWidget, mStrokeOptionsWidget == mSelectedWidget);
    // The tip settings belong to the Brush Tip category, so they show with the stroke settings.
    const bool brushTipSelected = mSelectedWidget == mStrokeOptionsWidget
            && editor()->tools()->currentTool()->type() == BRUSH;
    setWidgetVisibility(mBrushTextureOptionsWidget, brushTipSelected);

    int row = -1;
    for (int i = 0; i < mNavSections.size(); ++i) {
        if (mNavSections.at(i).widget == mSelectedWidget) { row = i; }
    }
    ui->sectionList->setCurrentRow(row);
}

void ToolOptionWidget::onLayerChanged(int layerIndex)
{
    LayerManager* layerManager = editor()->layers();
    Layer* layer = layerManager->getLayer(layerIndex);
    if (layer->type() != layerManager->currentLayer()->type()) {
        return;
    }

    updateUIForTool(editor()->tools()->currentTool());
}

void ToolOptionWidget::onToolChanged(ToolType toolType)
{
    BaseTool* tool = editor()->tools()->getTool(toolType);
    updateUIForTool(tool);
}

void ToolOptionWidget::onToolsReset()
{
    updateUIForTool(editor()->tools()->currentTool());
}
