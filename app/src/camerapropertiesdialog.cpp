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

#include "camerapropertiesdialog.h"
#include "ui_camerapropertiesdialog.h"
#include "app_util.h"

#include <QBoxLayout>
#include <QColorDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

CameraPropertiesDialog::CameraPropertiesDialog(const QString& name, int width, int height, QWidget* parent,
                                               const QColor& trackColor, const QColor& defaultTrackColor) :
    QDialog(parent),
    ui(new Ui::CameraPropertiesDialog),
    mTrackColor(trackColor),
    mDefaultTrackColor(defaultTrackColor)
{
    ui->setupUi(this);
    makeDialogStayOnTop(*this);

    ui->nameBox->setText(name);
    ui->widthBox->setValue(width);
    ui->heightBox->setValue(height);

    // Add a track color row just above the button box (last item of the vertical layout)
    mColorButton = new QPushButton(this);
    QPushButton* resetButton = new QPushButton(tr("Default"), this);
    QHBoxLayout* colorLayout = new QHBoxLayout;
    colorLayout->addWidget(new QLabel(tr("Track color:"), this));
    colorLayout->addWidget(mColorButton, 1);
    colorLayout->addWidget(resetButton);
    if (auto box = qobject_cast<QBoxLayout*>(layout()))
    {
        box->insertLayout(box->count() - 1, colorLayout);
    }

    connect(mColorButton, &QPushButton::clicked, this, &CameraPropertiesDialog::chooseColor);
    connect(resetButton, &QPushButton::clicked, this, &CameraPropertiesDialog::resetColor);
    updateColorButton();
}

void CameraPropertiesDialog::chooseColor()
{
    QColor initial = mTrackColor.isValid() ? mTrackColor : mDefaultTrackColor;
    QColor picked = QColorDialog::getColor(initial, this, tr("Track color"));
    if (picked.isValid())
    {
        mTrackColor = picked;
        updateColorButton();
    }
}

void CameraPropertiesDialog::resetColor()
{
    mTrackColor = QColor();
    updateColorButton();
}

void CameraPropertiesDialog::updateColorButton()
{
    const QColor shown = mTrackColor.isValid() ? mTrackColor : mDefaultTrackColor;
    mColorButton->setText(mTrackColor.isValid() ? shown.name() : tr("Default (%1)").arg(shown.name()));
    mColorButton->setStyleSheet(QString("background-color: %1;").arg(shown.name()));
}

CameraPropertiesDialog::~CameraPropertiesDialog()
{
    delete ui;
}

QString CameraPropertiesDialog::getName()
{
    return ui->nameBox->text();
}

void CameraPropertiesDialog::setName(const QString& name)
{
    ui->nameBox->setText(name);
}

int CameraPropertiesDialog::getWidth()
{
    return ui->widthBox->value();
}

void CameraPropertiesDialog::setWidth(int width)
{
    ui->widthBox->setValue(width);
}

int CameraPropertiesDialog::getHeight()
{
    return ui->heightBox->value();
}

void CameraPropertiesDialog::setHeight(int height)
{
    ui->heightBox->setValue(height);
}
