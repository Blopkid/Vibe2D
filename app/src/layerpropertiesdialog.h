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
#ifndef LAYERPROPERTIESDIALOG_H
#define LAYERPROPERTIESDIALOG_H

#include <QDialog>
#include <QColor>
#include "layer.h"

class QLineEdit;
class QPushButton;

/**
 * Dialog to rename a layer and choose its timeline track color.
 * An invalid trackColor() means "use the default color for the layer type".
 */
class LayerPropertiesDialog : public QDialog
{
    Q_OBJECT
public:
    LayerPropertiesDialog(const QString& name, const QColor& trackColor,
                          const QColor& defaultColor, QWidget* parent = nullptr);

    QString name() const;
    QColor trackColor() const { return mTrackColor; }

    /** Track color used when a layer has no custom color */
    static QColor defaultTrackColor(Layer::LAYER_TYPE type);

private slots:
    void chooseColor();
    void resetColor();

private:
    void updateColorButton();

    QLineEdit* mNameEdit = nullptr;
    QPushButton* mColorButton = nullptr;
    QColor mTrackColor;
    QColor mDefaultColor;
};

#endif // LAYERPROPERTIESDIALOG_H
