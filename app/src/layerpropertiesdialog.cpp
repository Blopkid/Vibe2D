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
#include "layerpropertiesdialog.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LayerPropertiesDialog::LayerPropertiesDialog(const QString& name, const QColor& trackColor,
                                             const QColor& defaultColor, QWidget* parent)
    : QDialog(parent), mTrackColor(trackColor), mDefaultColor(defaultColor)
{
    setWindowTitle(tr("Layer Properties"));

    mNameEdit = new QLineEdit(name, this);
    mColorButton = new QPushButton(this);
    QPushButton* resetButton = new QPushButton(tr("Default"), this);

    QHBoxLayout* colorLayout = new QHBoxLayout;
    colorLayout->addWidget(mColorButton, 1);
    colorLayout->addWidget(resetButton);

    QFormLayout* form = new QFormLayout;
    form->addRow(tr("Layer name:"), mNameEdit);
    form->addRow(tr("Track color:"), colorLayout);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(form);
    mainLayout->addWidget(buttons);

    connect(mColorButton, &QPushButton::clicked, this, &LayerPropertiesDialog::chooseColor);
    connect(resetButton, &QPushButton::clicked, this, &LayerPropertiesDialog::resetColor);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    updateColorButton();
}

QColor LayerPropertiesDialog::defaultTrackColor(Layer::LAYER_TYPE type)
{
    switch (type)
    {
    case Layer::BITMAP: return QColor(51, 155, 252);
    case Layer::VECTOR: return QColor(70, 205, 123);
    case Layer::SOUND:  return QColor(255, 141, 112);
    case Layer::CAMERA: return QColor(253, 202, 92);
    case Layer::GROUP:  return QColor(150, 150, 160);
    default:            return QColor(128, 128, 128);
    }
}

QString LayerPropertiesDialog::name() const
{
    return mNameEdit->text().trimmed();
}

void LayerPropertiesDialog::chooseColor()
{
    QColor initial = mTrackColor.isValid() ? mTrackColor : mDefaultColor;
    QColor picked = QColorDialog::getColor(initial, this, tr("Track color"));
    if (picked.isValid())
    {
        mTrackColor = picked;
        updateColorButton();
    }
}

void LayerPropertiesDialog::resetColor()
{
    mTrackColor = QColor();
    updateColorButton();
}

void LayerPropertiesDialog::updateColorButton()
{
    const QColor shown = mTrackColor.isValid() ? mTrackColor : mDefaultColor;
    mColorButton->setText(mTrackColor.isValid() ? shown.name() : tr("Default (%1)").arg(shown.name()));
    mColorButton->setStyleSheet(QString("background-color: %1;").arg(shown.name()));
}
