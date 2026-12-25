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
#ifndef TOOLOPTIONDOCKWIDGET_H
#define TOOLOPTIONDOCKWIDGET_H

#include <QList>
#include <QString>

#include "basedocker.h"
#include "pencildef.h"

namespace Ui
{
    class ToolOptions;
}

class BaseWidget;
class Editor;
class BaseTool;
class BrushTextureOptionsWidget;
class BucketOptionsWidget;
class CameraOptionsWidget;
class HandOptionsWidget;
class StrokeOptionsWidget;
class TransformOptionsWidget;

class ToolOptionWidget : public BaseDocker
{
    Q_OBJECT
public:
    explicit ToolOptionWidget(QWidget* parent);
    virtual ~ToolOptionWidget() override;

    void initUI() override;
    void updateUI() override;

    void makeConnectionToEditor(Editor* editor);

public slots:
    void onToolsReset();
    void onToolChanged(ToolType);
    void onLayerChanged(int index);

private:
    struct SectionEntry
    {
        QString title;
        BaseWidget* widget;
    };

    void setWidgetVisibility(BaseWidget* widget, bool visible);
    void updateUIForTool(BaseTool* tool);
    void rebuildSectionList(BaseTool* tool);
    void applySelection();

private:
    Ui::ToolOptions* ui = nullptr;

    BucketOptionsWidget* mBucketOptionsWidget = nullptr;
    CameraOptionsWidget* mCameraOptionsWidget = nullptr;
    StrokeOptionsWidget* mStrokeOptionsWidget = nullptr;
    BrushTextureOptionsWidget* mBrushTextureOptionsWidget = nullptr;
    TransformOptionsWidget* mTransformOptionsWidget = nullptr;
    HandOptionsWidget* mHandOptionsWidget = nullptr;

    // Categories listed on the left for the current tool, and the one shown on the right.
    QList<SectionEntry> mNavSections;
    BaseWidget* mSelectedWidget = nullptr;
};

#endif // TOOLOPTIONDOCKWIDGET_H
