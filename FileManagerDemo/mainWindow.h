#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
#include "projectdata.h"

class QFileSystemModel;
class QFileSystemWatcher;
class QTreeView;
class QPlainTextEdit;
class QListWidget;
class QPushButton;
class QLabel;
class QSplitter;
class QVBoxLayout;

class MainWindow : public QWidget
{
    Q_OBJECT // слоты меню и кнопок

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override; // автосохранение

private slots:
    void showContextMenu(const QPoint& pos);
    void copySelected();
    void renameSelected();
    void deleteSelected();
    void makeDirectory();

    void chooseRoot();
    void previewText();

    void addItem();
    void removeItem();
    void saveProject();
    void loadProject();
    void exportTextFile();
    void importTextFile();
    void exportBinaryFile();
    void importBinaryFile();

    void onDirectoryChanged(const QString& path);
    void onProjectFileChanged(const QString& path);

private:
    void setupUi();
    void log(const QString& line);
    void warn(const QString& message);
    QString currentPath() const;
    void refreshMeta();
    void refreshProjectList();
    void watchDirectory(const QString& path);

    QFileSystemModel* m_model = nullptr;
    QTreeView* m_tree = nullptr;
    QFileSystemWatcher* m_watcher = nullptr;

    QPlainTextEdit* m_meta = nullptr;
    QPlainTextEdit* m_log = nullptr;
    QListWidget* m_projectList = nullptr;
    QLabel* m_status = nullptr;
    QLabel* m_pathLabel = nullptr;
    QSplitter* m_splitter = nullptr;

    QPushButton* m_rootBtn = nullptr;
    QPushButton* m_mkdirBtn = nullptr;
    QPushButton* m_previewBtn = nullptr;

    QVBoxLayout* m_rootLayout = nullptr;

    ProjectData m_project;
    QString m_watchedDir;
};

#endif 