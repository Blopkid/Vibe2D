#ifndef BRUSHPRESETSDOCKER_H
#define BRUSHPRESETSDOCKER_H

#include "basedocker.h"

#include <QListWidget>
#include <QStringList>
#include <QToolButton>

class QPushButton;
class QScrollArea;
class QVBoxLayout;
class StrokeTool;

/// Two-column grid of presets for one folder ("" = no folder).
/// A single click loads the preset; presets can be dragged to other folders.
class PresetListWidget : public QListWidget
{
    Q_OBJECT

public:
    explicit PresetListWidget(const QString& folder, QWidget* parent = nullptr);

    QString folder() const { return mFolder; }
    /// Sizes the cells to two columns for the current width and fits the height to the rows.
    void updateGrid();

signals:
    void presetClicked(const QString& folder, const QString& name);
    void presetDropped(const QString& name, const QString& fromFolder, const QString& toFolder);

protected:
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QString mFolder;
};

/// Collapsible header of a folder. Also accepts dropped presets.
class FolderHeaderWidget : public QToolButton
{
    Q_OBJECT

public:
    FolderHeaderWidget(const QString& folder, QWidget* parent = nullptr);

    QString folder() const { return mFolder; }

signals:
    void presetDropped(const QString& name, const QString& fromFolder, const QString& toFolder);
    void deleteFolderRequested(const QString& folder);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    QString mFolder;
};

/// Docker that saves and recalls brush presets, grouped in folders.
/// Each preset shows a small preview of a stroke drawn with its parameters.
/// Presets are stored locally as JSON in the application data folder.
class BrushPresetsDocker : public BaseDocker
{
    Q_OBJECT

public:
    explicit BrushPresetsDocker(QWidget* parent = nullptr);
    ~BrushPresetsDocker() override;

    void initUI() override;
    void updateUI() override;

private slots:
    void onNewFolderClicked();
    void onSaveClicked();
    void onDeleteClicked();
    void onPresetClicked(const QString& folder, const QString& name);
    void onPresetDropped(const QString& name, const QString& fromFolder, const QString& toFolder);
    void onDeleteFolder(const QString& folder);

private:
    void refresh();
    void setSelection(const QString& folder, const QString& name);
    void applyPreset(const QString& folder, const QString& name);
    StrokeTool* brushTool() const;

    QScrollArea* mScroll = nullptr;
    QWidget* mContainer = nullptr;
    QPushButton* mNewFolderButton = nullptr;
    QPushButton* mSaveButton = nullptr;
    QPushButton* mDeleteButton = nullptr;

    // Last clicked preset; the Delete button removes it.
    QString mSelectedFolder;
    QString mSelectedName;
    bool mHasSelection = false;

    // Folders the user collapsed; the rest are shown expanded.
    QStringList mCollapsedFolders;
};

#endif // BRUSHPRESETSDOCKER_H
