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

#include "styledfiledialog.h"

#include <QComboBox>
#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QVBoxLayout>

namespace {

// "Images (*.png *.jpg);;All files (*)" -> entries and their patterns.
void parseFilters(const QString& filters, QStringList* entries, QList<QStringList>* patterns)
{
    if (filters.trimmed().isEmpty()) {
        return;
    }
    const QStringList parts = filters.split(QStringLiteral(";;"), Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        const QString entry = part.trimmed();
        const int open = entry.lastIndexOf(QLatin1Char('('));
        const int close = entry.lastIndexOf(QLatin1Char(')'));
        QStringList list;
        if (open >= 0 && close > open) {
            list = entry.mid(open + 1, close - open - 1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        } else {
            list = { QStringLiteral("*") };
        }
        entries->append(entry);
        patterns->append(list);
    }
}

}

StyledFileDialog::StyledFileDialog(QWidget* parent, const QString& title, const QString& directory,
                                   const QString& filters, Mode mode) :
    QDialog(parent),
    mMode(mode)
{
    setWindowTitle(title);
    resize(1000, 640);
    setStyleSheet(QStringLiteral(
        "StyledFileDialog { background: #2a2a2a; color: #dddddd; }"
        "QListWidget, QListView, QLineEdit, QComboBox { background: #1f1f1f; color: #dddddd;"
        "  border: 1px solid #3a3a3a; border-radius: 3px; }"
        "QPushButton { background: #3a3a3a; color: #dddddd; border: 1px solid #4a4a4a;"
        "  border-radius: 3px; padding: 4px 10px; }"
        "QPushButton:hover { background: #4a4a4a; }"
        "QPushButton:disabled { color: #777777; }"
        "QLabel { color: #bbbbbb; }"));

    // Places: standard folders and mounted volumes.
    mPlaces = new QListWidget;
    QFileIconProvider icons;
    const QList<QPair<QString, QStandardPaths::StandardLocation>> standard = {
        { tr("Home"), QStandardPaths::HomeLocation },
        { tr("Desktop"), QStandardPaths::DesktopLocation },
        { tr("Documents"), QStandardPaths::DocumentsLocation },
        { tr("Downloads"), QStandardPaths::DownloadLocation },
        { tr("Pictures"), QStandardPaths::PicturesLocation },
    };
    for (const auto& place : standard) {
        const QString path = QStandardPaths::writableLocation(place.second);
        if (path.isEmpty()) {
            continue;
        }
        QListWidgetItem* item = new QListWidgetItem(icons.icon(QFileIconProvider::Folder), place.first);
        item->setData(Qt::UserRole, path);
        mPlaces->addItem(item);
    }
    // Only real disks and partitions: skip system and virtual file systems.
    const QStringList virtualTypes = { "tmpfs", "squashfs", "devtmpfs", "proc", "sysfs", "cgroup",
                                       "cgroup2", "ramfs", "autofs", "overlay", "fuse.snapfuse", "securityfs" };
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        if (!volume.isValid() || !volume.isReady() || volume.isReadOnly()
            || virtualTypes.contains(QString::fromUtf8(volume.fileSystemType()))) {
            continue;
        }
        const QString label = volume.displayName().isEmpty() ? volume.rootPath() : volume.displayName();
        QListWidgetItem* item = new QListWidgetItem(icons.icon(QFileIconProvider::Drive), label);
        item->setData(Qt::UserRole, volume.rootPath());
        mPlaces->addItem(item);
    }
    connect(mPlaces, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        navigate(item->data(Qt::UserRole).toString());
    });

    // Centre: path bar, navigation and the file grid.
    mBackButton = new QPushButton(QStringLiteral("←"));
    mForwardButton = new QPushButton(QStringLiteral("→"));
    mUpButton = new QPushButton(QStringLiteral("↑"));
    for (QPushButton* button : { mBackButton, mForwardButton, mUpButton }) {
        button->setFixedWidth(32);
    }
    connect(mBackButton, &QPushButton::clicked, this, &StyledFileDialog::goBack);
    connect(mForwardButton, &QPushButton::clicked, this, &StyledFileDialog::goForward);
    connect(mUpButton, &QPushButton::clicked, this, &StyledFileDialog::goUp);

    mPath = new QLineEdit;
    connect(mPath, &QLineEdit::returnPressed, this, [this] { navigate(mPath->text()); });

    mSearch = new QLineEdit;
    mSearch->setPlaceholderText(tr("Search"));
    mSearch->setClearButtonEnabled(true);

    QHBoxLayout* pathBar = new QHBoxLayout;
    pathBar->addWidget(mBackButton);
    pathBar->addWidget(mForwardButton);
    pathBar->addWidget(mUpButton);
    pathBar->addWidget(mPath, 1);
    pathBar->addWidget(mSearch);

    mModel = new QFileSystemModel(this);
    mModel->setNameFilterDisables(false);
    mModel->setFilter(mode == Mode::Directory
                      ? (QDir::AllDirs | QDir::NoDotAndDotDot)
                      : (QDir::AllEntries | QDir::NoDotAndDotDot));

    mProxy = new QSortFilterProxyModel(this);
    mProxy->setSourceModel(mModel);
    mProxy->setFilterKeyColumn(0);
    connect(mSearch, &QLineEdit::textChanged, mProxy, &QSortFilterProxyModel::setFilterFixedString);

    mView = new QListView;
    mView->setModel(mProxy);
    mView->setViewMode(QListView::IconMode);
    mView->setResizeMode(QListView::Adjust);
    mView->setMovement(QListView::Static);
    mView->setWordWrap(true);
    mView->setIconSize(QSize(64, 64));
    mView->setGridSize(QSize(104, 96));
    mView->setSelectionMode(mode == Mode::ExistingFiles ? QAbstractItemView::ExtendedSelection
                                                        : QAbstractItemView::SingleSelection);
    connect(mView, &QListView::activated, this, &StyledFileDialog::onItemActivated);
    connect(mView->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { onSelectionChanged(); });

    // Right: options, filled by the caller.
    QWidget* optionsPanel = new QWidget;
    optionsPanel->setFixedWidth(240);
    QVBoxLayout* optionsOuter = new QVBoxLayout(optionsPanel);
    optionsOuter->setContentsMargins(0, 0, 0, 0);
    optionsOuter->addWidget(new QLabel(tr("Options")));
    mOptionsLayout = new QVBoxLayout;
    optionsOuter->addLayout(mOptionsLayout);
    optionsOuter->addStretch(1);

    QVBoxLayout* centre = new QVBoxLayout;
    centre->addLayout(pathBar);
    centre->addWidget(mView, 1);

    QWidget* centrePanel = new QWidget;
    centrePanel->setLayout(centre);

    QSplitter* body = new QSplitter(Qt::Horizontal);
    body->addWidget(mPlaces);
    body->addWidget(centrePanel);
    body->addWidget(optionsPanel);
    body->setStretchFactor(1, 1);
    body->setSizes({ 180, 580, 240 });

    // Bottom: file name, filter and the action buttons.
    mName = new QLineEdit;
    mName->setPlaceholderText(tr("File name"));
    mFilterCombo = new QComboBox;
    QPushButton* cancel = new QPushButton(tr("Cancel"));
    const QString acceptText = mode == Mode::SaveFile ? tr("Save")
                             : mode == Mode::Directory ? tr("Select folder")
                             : tr("Open");
    QPushButton* accept = new QPushButton(acceptText);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(accept, &QPushButton::clicked, this, &StyledFileDialog::onAccept);

    QHBoxLayout* bottom = new QHBoxLayout;
    bottom->addWidget(mName, 1);
    if (mode != Mode::Directory) {
        bottom->addWidget(mFilterCombo);
    }
    bottom->addWidget(cancel);
    bottom->addWidget(accept);

    QVBoxLayout* root = new QVBoxLayout(this);
    root->addWidget(body, 1);
    root->addLayout(bottom);

    // Filters and the starting folder.
    parseFilters(filters, &mFilterEntries, &mFilterPatterns);
    if (mode != Mode::Directory) {
        mFilterCombo->addItems(mFilterEntries);
        connect(mFilterCombo, &QComboBox::currentIndexChanged, this, &StyledFileDialog::onFilterChanged);
        if (!mFilterPatterns.isEmpty()) {
            mModel->setNameFilters(mFilterPatterns.first());
        }
    }

    QString start = directory;
    if (start.isEmpty() || !QFileInfo(start).isDir()) {
        start = QDir::homePath();
    }
    navigate(start);
}

QVBoxLayout* StyledFileDialog::optionsLayout() const
{
    return mOptionsLayout;
}

QString StyledFileDialog::selectedFilter() const
{
    const int index = mFilterCombo ? mFilterCombo->currentIndex() : -1;
    return index >= 0 && index < mFilterEntries.size() ? mFilterEntries.at(index) : QString();
}

void StyledFileDialog::setFilterByEntry(const QString& entry)
{
    const int index = mFilterEntries.indexOf(entry);
    if (index >= 0 && mFilterCombo) {
        mFilterCombo->setCurrentIndex(index);
    }
}

QString StyledFileDialog::currentDirectory() const
{
    return mModel->rootPath();
}

void StyledFileDialog::navigate(const QString& path, bool recordHistory)
{
    const QString clean = QDir::cleanPath(path);
    if (!QFileInfo(clean).isDir()) {
        return;
    }

    mModel->setRootPath(clean);
    mView->setRootIndex(mProxy->mapFromSource(mModel->index(clean)));
    mPath->setText(clean);
    mSelected.clear();

    if (recordHistory) {
        mHistory = mHistory.mid(0, mHistoryIndex + 1);
        mHistory.append(clean);
        mHistoryIndex = mHistory.size() - 1;
    }
    updateNavButtons();
}

void StyledFileDialog::updateNavButtons()
{
    mBackButton->setEnabled(mHistoryIndex > 0);
    mForwardButton->setEnabled(mHistoryIndex < mHistory.size() - 1);
    const QString current = currentDirectory();
    mUpButton->setEnabled(!QDir(current).isRoot());
}

void StyledFileDialog::goBack()
{
    if (mHistoryIndex > 0) {
        --mHistoryIndex;
        navigate(mHistory.at(mHistoryIndex), false);
    }
}

void StyledFileDialog::goForward()
{
    if (mHistoryIndex < mHistory.size() - 1) {
        ++mHistoryIndex;
        navigate(mHistory.at(mHistoryIndex), false);
    }
}

void StyledFileDialog::goUp()
{
    QDir dir(currentDirectory());
    dir.cdUp();
    navigate(dir.absolutePath());
}

void StyledFileDialog::onItemActivated(const QModelIndex& proxyIndex)
{
    const QModelIndex source = mProxy->mapToSource(proxyIndex);
    const QString path = mModel->filePath(source);
    if (mModel->isDir(source)) {
        navigate(path);
        return;
    }
    if (mMode == Mode::SaveFile) {
        mName->setText(QFileInfo(path).fileName());
        onAccept();
        return;
    }
    if (mMode == Mode::ExistingFile || mMode == Mode::ExistingFiles) {
        mSelected = { path };
        accept();
    }
}

void StyledFileDialog::onSelectionChanged()
{
    mSelected.clear();
    const QModelIndexList indexes = mView->selectionModel()->selectedIndexes();
    for (const QModelIndex& proxyIndex : indexes) {
        if (proxyIndex.column() != 0) {
            continue;
        }
        const QModelIndex source = mProxy->mapToSource(proxyIndex);
        const bool isDir = mModel->isDir(source);
        if (mMode == Mode::Directory) {
            if (isDir) {
                mSelected.append(mModel->filePath(source));
            }
        } else if (!isDir) {
            mSelected.append(mModel->filePath(source));
        }
    }

    if (mMode == Mode::SaveFile && mSelected.size() == 1) {
        mName->setText(QFileInfo(mSelected.first()).fileName());
    }
}

void StyledFileDialog::onFilterChanged(int index)
{
    if (index >= 0 && index < mFilterPatterns.size()) {
        mModel->setNameFilters(mFilterPatterns.at(index));
    }
}

void StyledFileDialog::onAccept()
{
    switch (mMode) {
    case Mode::ExistingFile:
    case Mode::ExistingFiles:
        if (mSelected.isEmpty()) {
            return;
        }
        if (mMode == Mode::ExistingFile) {
            mSelected = { mSelected.first() };
        }
        break;

    case Mode::SaveFile: {
        const QString name = mName->text().trimmed();
        if (name.isEmpty()) {
            return;
        }
        const QString path = QDir(currentDirectory()).filePath(name);
        if (QFileInfo::exists(path)) {
            const QMessageBox::StandardButton answer = QMessageBox::question(
                this, tr("Overwrite file"),
                tr("\"%1\" already exists. Replace it?").arg(name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) {
                return;
            }
        }
        mSelected = { path };
        break;
    }

    case Mode::Directory:
        if (mSelected.isEmpty()) {
            mSelected = { currentDirectory() };
        }
        break;
    }
    accept();
}

QString StyledFileDialog::getOpenFileName(QWidget* parent, const QString& caption, const QString& directory,
                                          const QString& filter, QString* selectedFilter)
{
    StyledFileDialog dialog(parent, caption, directory, filter, Mode::ExistingFile);
    if (selectedFilter) {
        dialog.setFilterByEntry(*selectedFilter);
    }
    if (dialog.exec() != QDialog::Accepted) {
        return QString();
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedFilter();
    }
    return dialog.selectedPaths().value(0);
}

QStringList StyledFileDialog::getOpenFileNames(QWidget* parent, const QString& caption, const QString& directory,
                                               const QString& filter, QString* selectedFilter)
{
    StyledFileDialog dialog(parent, caption, directory, filter, Mode::ExistingFiles);
    if (selectedFilter) {
        dialog.setFilterByEntry(*selectedFilter);
    }
    if (dialog.exec() != QDialog::Accepted) {
        return {};
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedFilter();
    }
    return dialog.selectedPaths();
}

QString StyledFileDialog::getSaveFileName(QWidget* parent, const QString& caption, const QString& directory,
                                          const QString& filter, QString* selectedFilter)
{
    StyledFileDialog dialog(parent, caption, directory, filter, Mode::SaveFile);
    if (selectedFilter) {
        dialog.setFilterByEntry(*selectedFilter);
    }
    if (dialog.exec() != QDialog::Accepted) {
        return QString();
    }
    if (selectedFilter) {
        *selectedFilter = dialog.selectedFilter();
    }
    return dialog.selectedPaths().value(0);
}

QString StyledFileDialog::getExistingDirectory(QWidget* parent, const QString& caption, const QString& directory)
{
    StyledFileDialog dialog(parent, caption, directory, QString(), Mode::Directory);
    if (dialog.exec() != QDialog::Accepted) {
        return QString();
    }
    return dialog.selectedPaths().value(0);
}
