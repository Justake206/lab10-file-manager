#include "mainwindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStorageInfo>
#include <QTextStream>
#include <QTreeView>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget* parent)
    : QWidget(parent)
{
    setupUi();

    // Наблюдение за файлом проекта и за текущим каталогом.
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &MainWindow::onDirectoryChanged);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, &MainWindow::onProjectFileChanged);

    const QString jsonPath = ProjectData::defaultJsonPath();
    if (QFile::exists(jsonPath))
        m_watcher->addPath(jsonPath);

    // Восстановление проекта при запуске.
    if (QFile::exists(jsonPath)) {
        QString error;
        if (m_project.loadJson(jsonPath, &error)) {
            refreshProjectList();
            log(QStringLiteral("[PROJECT] восстановлен проект: %1").arg(jsonPath));
            if (!m_project.lastDirectory.isEmpty() && QDir(m_project.lastDirectory).exists()) {
                m_model->setRootPath(m_project.lastDirectory);
                m_tree->setRootIndex(m_model->index(m_project.lastDirectory));
            }
        }
        else {
            log(QStringLiteral("[PROJECT] восстановление не удалось: %1").arg(error));
        }
    }
    else {
        log(QStringLiteral("[PROJECT] автосохранение не найдено, проект пуст"));
    }

    watchDirectory(QDir::homePath());
    refreshMeta();
    log(QStringLiteral("[INIT] каталог данных: %1").arg(ProjectData::storageDirectory()));
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Файловый менеджер и проект в JSON"));
    resize(1040, 700);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(10, 10, 10, 10);
    m_rootLayout->setSpacing(8);

    // Верхняя панель: путь и кнопки.
    auto* topRow = new QHBoxLayout();
    m_pathLabel = new QLabel(this);
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pathLabel->setStyleSheet("font-family: Consolas, monospace;");

    m_rootBtn = new QPushButton(QStringLiteral("Корень..."), this);
    m_mkdirBtn = new QPushButton(QStringLiteral("Новая папка"), this);
    m_previewBtn = new QPushButton(QStringLiteral("Просмотр файла"), this);

    topRow->addWidget(new QLabel(QStringLiteral("Путь:"), this));
    topRow->addWidget(m_pathLabel, 1);
    topRow->addWidget(m_rootBtn);
    topRow->addWidget(m_mkdirBtn);
    topRow->addWidget(m_previewBtn);
    m_rootLayout->addLayout(topRow);

    // Дерево файловой системы + панель мета/лога.
    m_splitter = new QSplitter(Qt::Horizontal, this);

    m_model = new QFileSystemModel(this);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_model->setRootPath(QDir::homePath());

    m_tree = new QTreeView(m_splitter);
    m_tree->setModel(m_model);
    m_tree->setRootIndex(m_model->index(QDir::homePath()));
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->header()->setStretchLastSection(true);

    auto* rightWidget = new QWidget(m_splitter);
    auto* rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(6);

    m_meta = new QPlainTextEdit(rightWidget);
    m_meta->setReadOnly(true);
    m_meta->setPlaceholderText(QStringLiteral("Свойства выбранного элемента"));
    rightLayout->addWidget(m_meta, 1);

    m_projectList = new QListWidget(rightWidget);
    rightLayout->addWidget(m_projectList, 1);

    auto* projRow = new QHBoxLayout();
    auto* addBtn = new QPushButton(QStringLiteral("+ Элемент"), rightWidget);
    auto* removeBtn = new QPushButton(QStringLiteral("− Элемент"), rightWidget);
    auto* saveBtn = new QPushButton(QStringLiteral("Сохранить JSON"), rightWidget);
    auto* loadBtn = new QPushButton(QStringLiteral("Загрузить JSON"), rightWidget);
    auto* expTxtBtn = new QPushButton(QStringLiteral("Экспорт TXT"), rightWidget);
    auto* impTxtBtn = new QPushButton(QStringLiteral("Импорт TXT"), rightWidget);
    auto* expBinBtn = new QPushButton(QStringLiteral("Экспорт BIN"), rightWidget);
    auto* impBinBtn = new QPushButton(QStringLiteral("Импорт BIN"), rightWidget);
    projRow->addWidget(addBtn);
    projRow->addWidget(removeBtn);
    projRow->addWidget(saveBtn);
    projRow->addWidget(loadBtn);
    projRow->addWidget(expTxtBtn);
    projRow->addWidget(impTxtBtn);
    projRow->addWidget(expBinBtn);
    projRow->addWidget(impBinBtn);
    rightLayout->addLayout(projRow);

    m_splitter->addWidget(m_tree);
    m_splitter->addWidget(rightWidget);
    m_splitter->setStretchFactor(0, 3);
    m_splitter->setStretchFactor(1, 2);
    m_rootLayout->addWidget(m_splitter, 1);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(120);
    m_rootLayout->addWidget(m_log);

    m_status = new QLabel(this);
    m_rootLayout->addWidget(m_status);

    // Соединения.
    connect(m_tree, &QTreeView::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(m_tree, &QTreeView::clicked, this, [this](const QModelIndex&) { refreshMeta(); });
    connect(m_tree, &QTreeView::expanded, this, [this](const QModelIndex&) { refreshMeta(); });
    connect(m_rootBtn, &QPushButton::clicked, this, &MainWindow::chooseRoot);
    connect(m_mkdirBtn, &QPushButton::clicked, this, &MainWindow::makeDirectory);
    connect(m_previewBtn, &QPushButton::clicked, this, &MainWindow::previewText);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addItem);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::removeItem);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveProject);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::loadProject);
    connect(expTxtBtn, &QPushButton::clicked, this, &MainWindow::exportTextFile);
    connect(impTxtBtn, &QPushButton::clicked, this, &MainWindow::importTextFile);
    connect(expBinBtn, &QPushButton::clicked, this, &MainWindow::exportBinaryFile);
    connect(impBinBtn, &QPushButton::clicked, this, &MainWindow::importBinaryFile);
}

QString MainWindow::currentPath() const
{
    if (!m_tree)
        return {};
    return m_model->filePath(m_tree->currentIndex());
}

void MainWindow::refreshMeta()
{
    const QString path = currentPath();
    m_pathLabel->setText(path.isEmpty() ? QStringLiteral("—") : path);

    const QFileInfo info(path);
    if (!info.exists()) {
        m_meta->setPlainText(QStringLiteral("Элемент не выбран"));
        return;
    }

    QString text;
    text += QStringLiteral("Имя: %1\n").arg(info.fileName());
    text += QStringLiteral("Путь: %1\n").arg(info.absoluteFilePath());
    if (info.isFile())
        text += QStringLiteral("Размер: %1\n").arg(QLocale().formattedDataSize(info.size()));
    text += QStringLiteral("Тип: %1\n").arg(info.isDir() ? "каталог" : "файл");
    text += QStringLiteral("Изменён: %1\n").arg(info.lastModified().toString(Qt::ISODate));
    text += QStringLiteral("Создан: %1\n").arg(info.birthTime().toString(Qt::ISODate));
    text += QStringLiteral("Чтение: %1  Запись: %2\n")
        .arg(info.isReadable() ? "да" : "нет")
        .arg(info.isWritable() ? "да" : "нет");

    // Свободное место на томе.
    const QStorageInfo storage(info.absolutePath());
    if (storage.isValid() && storage.isReady()) {
        text += QStringLiteral("Свободно на томе: %1\n")
            .arg(QLocale().formattedDataSize(storage.bytesAvailable()));
    }
    m_meta->setPlainText(text);
}

void MainWindow::log(const QString& line)
{
    m_log->appendPlainText(line);
    qDebug().noquote() << line;
}

void MainWindow::warn(const QString& message)
{
    m_status->setText(message);
    log(QStringLiteral("[WARN] %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка"), message);
}

void MainWindow::watchDirectory(const QString& path)
{
    if (m_watchedDir == path)
        return;
    if (!m_watchedDir.isEmpty())
        m_watcher->removePath(m_watchedDir);
    if (QDir(path).exists()) {
        m_watcher->addPath(path);
        m_watchedDir = path;
    }
}

void MainWindow::chooseRoot()
{
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Выберите корень"));
    if (dir.isEmpty())
        return;
    m_model->setRootPath(dir);
    m_tree->setRootIndex(m_model->index(dir));
    m_project.lastDirectory = dir;
    watchDirectory(dir);
    log(QStringLiteral("[TREE] корень: %1").arg(dir));
    refreshMeta();
}

void MainWindow::makeDirectory()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    const QString parentDir = info.isDir() ? path : info.absolutePath();
    if (parentDir.isEmpty())
        return;

    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Новая папка"),
        QStringLiteral("Имя:"), QLineEdit::Normal, "", &ok);
    if (!ok || name.trimmed().isEmpty())
        return;

    const QString target = QDir(parentDir).filePath(name.trimmed());
    if (QDir().mkpath(target)) {
        log(QStringLiteral("[DIR] создан: %1").arg(target));
        watchDirectory(parentDir);
    }
    else {
        warn(QStringLiteral("Не удалось создать папку: %1").arg(target));
    }
}

void MainWindow::showContextMenu(const QPoint& pos)
{
    const QModelIndex idx = m_tree->indexAt(pos);
    if (!idx.isValid())
        return;
    m_tree->setCurrentIndex(idx);

    QMenu menu(this);
    QAction* copyAct = menu.addAction(QStringLiteral("Копировать путь"));
    QAction* renameAct = menu.addAction(QStringLiteral("Переименовать..."));
    QAction* deleteAct = menu.addAction(QStringLiteral("Удалить..."));
    menu.addSeparator();
    QAction* previewAct = menu.addAction(QStringLiteral("Просмотр текста"));

    QAction* chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (chosen == copyAct)    copySelected();
    else if (chosen == renameAct)  renameSelected();
    else if (chosen == deleteAct)  deleteSelected();
    else if (chosen == previewAct) previewText();
}

void MainWindow::copySelected()
{
    const QString path = currentPath();
    if (path.isEmpty())
        return;
    // Скопировать сам файл в новый путь (просто демонстрация — через диалог).
    const QString target = QFileDialog::getSaveFileName(this, QStringLiteral("Копировать в..."), path);
    if (target.isEmpty())
        return;
    if (QFile::exists(target)) {
        if (QMessageBox::question(this, QStringLiteral("Перезапись"),
            QStringLiteral("Файл уже существует. Удалить его и продолжить?"))
            != QMessageBox::Yes)
            return;
        QFile::remove(target);
    }
    if (QFileInfo(path).isFile()) {
        if (QFile::copy(path, target))
            log(QStringLiteral("[COPY] %1 → %2").arg(path, target));
        else
            warn(QStringLiteral("Не удалось скопировать: %1").arg(path));
    }
    else {
        // Каталог: рекурсивное копирование вручную.
        QDir src(path);
        // Демонстрация: только создаём каталог.
        if (QDir().mkpath(target))
            log(QStringLiteral("[COPY-DIR] %1 → %2 (создан)").arg(path, target));
        else
            warn(QStringLiteral("Не удалось создать каталог: %1").arg(target));
    }
}

void MainWindow::renameSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists())
        return;

    bool ok = false;
    const QString newName = QInputDialog::getText(this, QStringLiteral("Переименовать"),
        QStringLiteral("Новое имя:"),
        QLineEdit::Normal, info.fileName(), &ok);
    if (!ok || newName.trimmed().isEmpty())
        return;

    const QString target = QDir(info.absolutePath()).filePath(newName.trimmed());
    if (QFile::exists(target)) {
        warn(QStringLiteral("Имя уже занято: %1").arg(target));
        return;
    }
    if (QFile::rename(path, target))
        log(QStringLiteral("[RENAME] %1 → %2").arg(path, target));
    else
        warn(QStringLiteral("Не удалось переименовать: %1").arg(path));
}

void MainWindow::deleteSelected()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.exists())
        return;

    if (QMessageBox::question(this, QStringLiteral("Удалить"),
        QStringLiteral("Удалить «%1»?").arg(info.fileName()))
        != QMessageBox::Yes)
        return;

    if (info.isDir()) {
        if (!QDir(path).removeRecursively()) {
            warn(QStringLiteral("Не удалось удалить каталог: %1").arg(path));
            return;
        }
    }
    else {
        if (!QFile::remove(path)) {
            warn(QStringLiteral("Не удалось удалить файл: %1").arg(path));
            return;
        }
    }
    log(QStringLiteral("[DELETE] %1").arg(path));
    refreshMeta();
}

void MainWindow::previewText()
{
    const QString path = currentPath();
    const QFileInfo info(path);
    if (!info.isFile()) {
        warn(QStringLiteral("Это не файл: %1").arg(path));
        return;
    }
    if (info.size() > 2 * 1024 * 1024) {
        warn(QStringLiteral("Файл слишком большой для предпросмотра (>2 МБ)"));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        warn(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    const QString content = in.readAll();
    m_meta->setPlainText(content);
    log(QStringLiteral("[PREVIEW] %1 (%2 байт)").arg(path).arg(info.size()));
}

// ---------- Проект ----------

void MainWindow::refreshProjectList()
{
    m_projectList->clear();
    for (const ProjectItem& item : m_project.items) {
        m_projectList->addItem(QStringLiteral("%1 [%2] — %3")
            .arg(item.title)
            .arg(item.priority)
            .arg(item.comment));
    }
    m_status->setText(QStringLiteral("Элементов проекта: %1").arg(m_project.items.size()));
}

void MainWindow::addItem()
{
    bool ok = false;
    const QString title = QInputDialog::getText(this, QStringLiteral("Новый элемент"),
        QStringLiteral("Заголовок:"),
        QLineEdit::Normal, "", &ok);
    if (!ok || title.trimmed().isEmpty())
        return;
    const QString comment = QInputDialog::getText(this, QStringLiteral("Новый элемент"),
        QStringLiteral("Комментарий:"),
        QLineEdit::Normal, "", &ok);
    if (!ok)
        return;
    const int prio = QInputDialog::getInt(this, QStringLiteral("Новый элемент"),
        QStringLiteral("Приоритет (0..5):"), 0, 0, 5);

    ProjectItem item;
    item.title = title.trimmed();
    item.comment = comment.trimmed();
    item.priority = prio;
    item.created = QDateTime::currentDateTime();
    m_project.items.append(item);
    refreshProjectList();
    log(QStringLiteral("[ITEM] добавлен: %1").arg(item.title));
}

void MainWindow::removeItem()
{
    const int row = m_projectList->currentRow();
    if (row < 0 || row >= m_project.items.size())
        return;
    const QString title = m_project.items.at(row).title;
    m_project.items.removeAt(row);
    refreshProjectList();
    log(QStringLiteral("[ITEM] удалён: %1").arg(title));
}

void MainWindow::saveProject()
{
    const QString path = ProjectData::defaultJsonPath();
    QString error;
    if (m_project.saveJson(path, &error)) {
        // Переустановить наблюдение (атомарная замена сбрасывает путь).
        if (!m_watcher->files().contains(path))
            m_watcher->addPath(path);
        log(QStringLiteral("[SAVE] JSON: %1").arg(path));
        m_status->setText(QStringLiteral("Сохранено: %1").arg(path));
    }
    else {
        warn(error);
    }
}

void MainWindow::loadProject()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить JSON"),
        ProjectData::storageDirectory(),
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return;
    QString error;
    if (m_project.loadJson(path, &error)) {
        refreshProjectList();
        log(QStringLiteral("[LOAD] JSON: %1").arg(path));
    }
    else {
        warn(error);
    }
}

void MainWindow::exportTextFile()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Экспорт TXT"),
        ProjectData::storageDirectory(),
        QStringLiteral("Текст (*.txt)"));
    if (path.isEmpty())
        return;
    QString error;
    if (m_project.exportText(path, &error))
        log(QStringLiteral("[EXPORT-TXT] %1").arg(path));
    else
        warn(error);
}

void MainWindow::importTextFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Импорт TXT"),
        ProjectData::storageDirectory(),
        QStringLiteral("Текст (*.txt)"));
    if (path.isEmpty())
        return;
    QString error;
    if (m_project.importText(path, &error)) {
        refreshProjectList();
        log(QStringLiteral("[IMPORT-TXT] %1").arg(path));
    }
    else {
        warn(error);
    }
}

void MainWindow::exportBinaryFile()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Экспорт BIN"),
        ProjectData::storageDirectory(),
        QStringLiteral("Бинарный (*.bin)"));
    if (path.isEmpty())
        return;
    QString error;
    if (m_project.saveBinary(path, &error))
        log(QStringLiteral("[EXPORT-BIN] %1").arg(path));
    else
        warn(error);
}

void MainWindow::importBinaryFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Импорт BIN"),
        ProjectData::storageDirectory(),
        QStringLiteral("Бинарный (*.bin)"));
    if (path.isEmpty())
        return;
    QString error;
    if (m_project.loadBinary(path, &error)) {
        refreshProjectList();
        log(QStringLiteral("[IMPORT-BIN] %1").arg(path));
    }
    else {
        warn(error);
    }
}

// ---------- Наблюдатель и закрытие ----------

void MainWindow::onDirectoryChanged(const QString& path)
{
    log(QStringLiteral("[WATCH] каталог изменился: %1").arg(path));
    refreshMeta();
}

void MainWindow::onProjectFileChanged(const QString& path)
{
    log(QStringLiteral("[WATCH] файл проекта изменился: %1").arg(path));
    // При атомарной замене путь теряется — добавляем заново.
    if (QFile::exists(path) && !m_watcher->files().contains(path))
        m_watcher->addPath(path);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveProject();
    QWidget::closeEvent(event);
}