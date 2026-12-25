#ifndef STROKEOPTIONSWIDGET_H
#define STROKEOPTIONSWIDGET_H

#include "basewidget.h"
#include "pencildef.h"

#include <QButtonGroup>
#include <QPushButton>
#include <QWidget>

class Editor;
class BaseTool;
class QCheckBox;
class SpinSlider;
class QSpinBox;

class StrokeTool;

namespace Ui {
class StrokeOptionsWidget;
}

class StrokeOptionsWidget : public BaseWidget
{
    Q_OBJECT

public:
    explicit StrokeOptionsWidget(Editor* editor, QWidget *parent = nullptr);
    ~StrokeOptionsWidget();

    void updateUI() override;
    void initUI() override;

private:
    void makeConnectionFromModelToUI(StrokeTool* strokeTool);
    void makeConnectionFromUIToModel();
    void updateToolConnections(BaseTool* tool);

    void setWidthValue(qreal);
    void setOpacityValue(qreal);
    void setSpacingValue(qreal);
    void setSpacingPressureEnabled(bool);
    void setFeatherValue(qreal);
    void setFeatherEnabled(bool);
    void setPenInvisibilityEnabled(bool);
    void setPressureEnabled(bool);
    void setAntiAliasingEnabled(bool);
    void setStabilizerLevel(int);
    void setFillContourEnabled(bool);
    void setBezierPathEnabled(bool);
    void setClosedPathEnabled(bool);
    void setPressureOpacityEnabled(bool enabled);
    void setAlwaysFeatherEnabled(bool enabled);

    void setVisibility(BaseTool*);
    void onTipTypeSelected(int textureMode);

private:
    Ui::StrokeOptionsWidget *ui;

    StrokeTool* mCurrentTool = nullptr;

    // Head of the Brush Tip panel: Round (no texture) or Special (texture tip).
    QWidget* mTipTypeWidget = nullptr;
    QButtonGroup* mTipTypeGroup = nullptr;
    QPushButton* mRoundButton = nullptr;
    QPushButton* mSpecialButton = nullptr;

    Editor* mEditor = nullptr;

};

#endif // STROKEOPTIONSWIDGET_H
