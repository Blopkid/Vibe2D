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

#ifndef STYLEDFILEDIALOG_H
#define STYLEDFILEDIALOG_H

#include <QDialog>
#include <QModelIndex>
#include <QStringList>

class QComboBox;
class QFileSystemModel;
class QLineEdit;
class QListView;
class QListWidget;
class QPushButton;
class QSortFilterProxyModel;
class QVBoxLayout;

/// File dialog laid out like Blender's file browser: places on the left, path bar and
/// file grid in the centre, an options panel on the right, and the file name and the
/// action button at the bottom. The options panel is filled by the caller, so each
/// task (import, export, install) shows its own settings.
///
/// The static functions take the same arguments as QFileDialog, so existing calls can
/// switch to this dialog without other changes. Filters use Qt's format:
/// "Images (*.png *.jpg);;All files (*)".
class StyledFileDialog : public QDialog
{
    Q_OBJECT
public:
    enum class Mode { ExistingFile, ExistingFiles, SaveFile, Directory };

    StyledFileDialog(QWidget* parent, const QString& title, const QString& directory,
                     const QString& filters, Mode mode);

    /// Layout of the right-hand options panel. The caller adds its widgets here.
    QVBoxLayout* optionsLayout() const;

    /// Paths chosen when the dialog is accepted.
    QStringList selectedPaths() const { return mSelected; }

    /// Filter entry currently chosen, in the same form as the filter string.
    QString selectedFilter() const;

    static QString getOpenFileName(QWidget* parent, const QString& caption, const QString& directory,
                                   const QString& filter, QString* selectedFilter = nullptr);
    static QStringList getOpenFileNames(QWidget* parent, const QString& caption, const QString& directory,
                                        const QString& filter, QString* selectedFilter = nullptr);
    static QString getSaveFileName(QWidget* parent, const QString& caption, const QString& directory,
                                   const QString& filter, QString* selectedFilter = nullptr);
    static QString getExistingDirectory(QWidget* parent, const QString& caption, const QString& directory);

private:
    void navigate(const QString& path, bool recordHistory = true);
    void goBack();
    void goForward();
    void goUp();
    void onItemActivated(const QModelIndex& proxyIndex);
    void onSelectionChanged();
    void onFilterChanged(int index);
    void onAccept();
    void setFilterByEntry(const QString& entry);
    QString currentDirectory() const;
    void updateNavButtons();

    Mode mMode;
    QFileSystemModel* mModel = nullptr;
    QSortFilterProxyModel* mProxy = nullptr;
    QListView* mView = nullptr;
    QListWidget* mPlaces = nullptr;
    QLineEdit* mPath = nullptr;
    QLineEdit* mSearch = nullptr;
    QLineEdit* mName = nullptr;
    QComboBox* mFilterCombo = nullptr;
    QPushButton* mBackButton = nullptr;
    QPushButton* mForwardButton = nullptr;
    QPushButton* mUpButton = nullptr;
    QVBoxLayout* mOptionsLayout = nullptr;

    QStringList mFilterEntries;   // full text of each filter, as shown in the combo
    QList<QStringList> mFilterPatterns;
    QStringList mHistory;
    int mHistoryIndex = -1;
    QStringList mSelected;
};

#endif // STYLEDFILEDIALOG_H
