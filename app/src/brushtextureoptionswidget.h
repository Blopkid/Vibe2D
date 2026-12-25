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

#ifndef BRUSHTEXTUREOPTIONSWIDGET_H
#define BRUSHTEXTUREOPTIONSWIDGET_H

#include "basewidget.h"

class BrushTool;
class Editor;
class QCheckBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSplitter;
class QWidget;
class SpinSlider;

/// Special tip settings of the Brush tool: the imported tip grid, strength,
/// rotation and randomness. The tip size follows the brush Size. Only visible when the tip type is Special.
class BrushTextureOptionsWidget : public BaseWidget
{
    Q_OBJECT
public:
    explicit BrushTextureOptionsWidget(Editor* editor, QWidget* parent = nullptr);

    void initUI() override;
    void updateUI() override;

private:
    BrushTool* brushTool() const;
    void onImportImage();
    void onInstallPack();
    void onDeleteTip();
    void onTipClicked(QListWidgetItem* item);
    void refreshTipGrid();
    void updateButtons();
    void showStatus(const QString& text);

    Editor* mEditor = nullptr;
    QWidget* mContent = nullptr;
    QSplitter* mSplitter = nullptr;
    QListWidget* mTipGrid = nullptr;
    QLabel* mStatusLabel = nullptr;
    QPushButton* mImportButton = nullptr;
    QPushButton* mInstallButton = nullptr;
    QPushButton* mDeleteButton = nullptr;
    SpinSlider* mStrengthSlider = nullptr;
    SpinSlider* mRotationSlider = nullptr;
    SpinSlider* mRandomnessSlider = nullptr;
    QCheckBox* mFollowDirectionBox = nullptr;
};

#endif // BRUSHTEXTUREOPTIONSWIDGET_H
