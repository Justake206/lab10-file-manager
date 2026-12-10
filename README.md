# Лабораторная работа №10. Файловый менеджер (QFileSystemModel, QTreeView)

**Дисциплина:** Основы кроссплатформенного программирования  
**Тема:** QFileSystemModel, QTreeView, QFile/QDir/QFileInfo, JSON/Text/Binary сериализация, QStandardPaths, QFileSystemWatcher  
**Вариант:** FileManagerDemo — файловый менеджер + проект в JSON

**Выполнил:** Красненькин Р. А.  
**Группа:** ПИЖ-б-о-24-1  
**Направление:** 09.03.04 «Программная инженерия»

**Год:** 2026

---

## Цель работы

Освоить работу с файловой системой в Qt: научиться использовать `QFile`, `QDir`, `QFileInfo`, `QFileSystemWatcher`, строить дерево каталогов через `QFileSystemModel` + `QTreeView`, читать/записывать текстовые и бинарные файлы, сериализовать данные проекта в JSON и корректно размещать файлы через `QStandardPaths`.

---

## Постановка задачи

Разработать GUI-приложение `FileManagerDemo`, демонстрирующее:

- дерево файловой системы через `QFileSystemModel` + `QTreeView` (ленивая загрузка, авто-обновление);
- панель свойств выбранного элемента (`QFileInfo`: имя, путь, размер, тип, даты, права) + свободное место на томе (`QStorageInfo`);
- контекстное меню: копировать, переименовать, удалить, просмотр текста;
- создание каталога, смену корня, предпросмотр текстового файла (UTF-8);
- проект из элементов (`title`, `comment`, `priority`, `created`) с сохранением в **JSON**, **текст** и **бинарный** формат;
- атомарную запись JSON через `QSaveFile`;
- `QStandardPaths::AppDataLocation` для размещения файла проекта;
- `QFileSystemWatcher` — наблюдение за каталогом и файлом проекта;
- автосохранение проекта при закрытии окна;
- логирование `qDebug()`: `[INIT]`, `[TREE]`, `[DIR]`, `[COPY]`, `[RENAME]`, `[DELETE]`, `[PREVIEW]`, `[ITEM]`, `[SAVE]`, `[LOAD]`, `[EXPORT-TXT]`, `[IMPORT-TXT]`, `[EXPORT-BIN]`, `[IMPORT-BIN]`, `[WATCH]`, `[PROJECT]`, `[WARN]`.

---

## Теоретическое обоснование

**1. Классы файловой системы.** `QFile` — содержимое конкретного файла (открытие, чтение, запись, копирование, переименование, удаление); каждый метод возвращает признак успеха, его обязательно проверять. `QDir` — каталоги (перечисление, создание/удаление дерева, фильтрация, сборка путей); разделитель в Qt — прямой слэш `/`, корректно понимается на всех платформах. `QFileInfo` — метаинформация без открытия файла (размер, даты, права, тип, расширение). `QFileSystemWatcher` — наблюдение за изменениями (сигналы `directoryChanged`, `fileChanged`).

**2. Дерево каталогов: QFileSystemModel + QTreeView.** `QFileSystemModel` не копирует диск в память, заполняется лениво по мере раскрытия узлов, сама отслеживает изменения. `setRootPath` задаёт корень наблюдения модели, `setRootIndex` — какой узел показан в представлении (нужны оба). Модель четырёхколоночная (имя, размер, тип, дата). Путь выбранного элемента — `model->filePath(index)`, а не текст ячейки (может быть локализован). По умолчанию модель read-only; редактирование имён — `setReadOnly(false)`.

**3. Метаинформация и свободное место.** Для панели свойств достаточно `QFileInfo`. Размер удобно показывать через `QLocale().formattedDataSize()`. Свободное место — `QStorageInfo::bytesAvailable()` + `isValid()`/`isReady()`, чтобы предупредить о нехватке места до операции, а не после частичной записи.

**4. Текстовые файлы: QTextStream.** Работает поверх `QFile`, берёт на себя кодировку и построчный ввод-вывод. В Qt 6 кодировка задаётся `setEncoding(QStringConverter::Utf8)` (метод `setCodec` из Qt 5 удалён). Режим `QIODevice::Text` включает преобразование переводов строк под платформу. Проверка `file.error()` после `flush()` ловит ситуации, когда буфер не удалось сбросить на диск.

**5. Бинарные файлы: QDataStream.** Сериализует типы Qt напрямую (строки, числа, даты, контейнеры). Компактнее и быстрее текстового, но не читается глазами и требует согласованной версии формата: `setVersion(QDataStream::Qt_6_0)`. Магическое число и версия структуры в начале файла позволяют отличить «свой» формат от чужого. При чтении проверяется `stream.status()`: повреждённый или обрезанный файл не должен приводить к молчаливому мусору.

**6. JSON: QJsonDocument, QJsonObject, QJsonArray.** Компромисс между читаемостью и структурой: файл можно открыть в редакторе, положить в систему контроля версий, прочитать другой программой. Объект хранит пары «ключ – значение», массив — упорядоченный список, документ оборачивает их и умеет превращать в текст и обратно. Поле версии формата обязательно: позволяет менять структуру и не ломать старые файлы. Ошибка разбора (`QJsonParseError`) проверяется отдельно от ошибки открытия файла. Типы полей проверяются при чтении (`isDouble`, `isString`, `isArray`): JSON не имеет схемы, файл мог быть отредактирован вручную.

**7. QStandardPaths и кроссплатформенность.** Писать данные рядом с исполняемым файлом нельзя: на Windows каталог установки обычно защищён от записи, на macOS приложение — это пакет, на Linux бинарник может лежать в системном каталоге. Правильные места определяет `QStandardPaths` (`AppDataLocation`, `TempLocation`, `DocumentsLocation`). Каталог данных приложения зависит от имени организации и имени приложения, поэтому они задаются в `main()` **до** создания окна. Сам каталог может не существовать — его создают через `QDir().mkpath()`.

**8. Надёжная запись и обработка ошибок.** Каждая файловая операция может провалиться, причина должна быть названа пользователю. Типовые отказы: файла нет, путь указывает на каталог, нет прав, том переполнен, имя назначения занято. `QFile::copy()` не перезаписывает существующий файл и просто возвращает `false` — перезапись реализуется явно. Для сохранения важных данных применяют `QSaveFile`: запись идёт во временный файл, `commit()` атомарно заменяет целевой; если запись оборвалась, старый файл остаётся целым. Удаление каталога — `QDir::removeRecursively()`, а не `QFile::remove()`, и только после подтверждения пользователя.

**9. Наблюдение за изменениями: QFileSystemWatcher.** Излучает `directoryChanged(path)` и `fileChanged(path)`. Ограничения: после удаления, переименования или атомарной замены файла наблюдение за этим путём прекращается — путь нужно добавлять повторно. На некоторых платформах есть лимит на число наблюдаемых объектов, поэтому наблюдать стоит за конкретным рабочим каталогом, а не за всем диском.

**10. Контекстное меню представления.** Чтобы меню вызывалось правой кнопкой, представлению задают политику `Qt::CustomContextMenu` и подключаются к `customContextMenuRequested(QPoint)`. Точка приходит в координатах области просмотра, в глобальные переводится через `viewport()->mapToGlobal()`. Действия меню создаются локально, выбранное действие сравнивается с указателями — проще и надёжнее строковых сравнений.

**11. Граница Q_OBJECT.** `ProjectData` — обычный класс данных (сигналов/слотов/свойств нет) → `Q_OBJECT` не нужен. `MainWindow` вводит слоты (меню, кнопки) → `Q_OBJECT` обязателен. Это продолжает линию ЛР4–9.

---

## Структура проекта

```text
FileManagerDemo/
├── .gitignore
├── README.md
├── FileManagerDemo.sln
├── FileManagerDemo.vcxproj (+ .filters)
├── main.cpp
├── mainwindow.h / .cpp        ← MainWindow (Q_OBJECT): UI, слоты, наблюдатель
├── projectdata.h / .cpp       ← ProjectData (без Q_OBJECT): JSON/Text/Binary
└── screenshots/
```
Пример работы программы
Скриншот 1. Главное окно
![Главное окно](screenshots/01-window.png)

1. Как показать дерево каталогов в окне?
Используйте связку QFileSystemModel + QTreeView. QFileSystemModel предоставляет данные файловой системы, а QTreeView отображает их в виде дерева. Ключевой момент: модель не начнёт загружать данные, пока вы не вызовете setRootPath().

cpp
QFileSystemModel *model = new QFileSystemModel(this);
model->setRootPath(QDir::currentPath()); // Задаём корень
QTreeView *tree = new QTreeView(this);
tree->setModel(model);
tree->setRootIndex(model->index(QDir::currentPath())); // Указываем, что показывать
2. Как получить размер, даты и права файла, не открывая его?
Класс QFileInfo даёт метаданные без открытия содержимого. Методы: size() (размер), lastModified()/created() (даты), permissions() (права).

cpp
QFileInfo info("D:/file.txt");
qint64 size = info.size();
QDateTime mod = info.lastModified();
QFile::Permissions perms = info.permissions();
3. Как узнать свободное место на диске перед копированием?
Класс QStorageInfo. bytesAvailable() возвращает доступное пользователю место (может быть меньше общего свободного из-за квот), bytesFree() — общее свободное место на томе.

cpp
QStorageInfo storage("D:/");
qint64 available = storage.bytesAvailable();
4. Как скопировать файл и корректно обработать существующее назначение?
QFile::copy() не перезаписывает существующий файл — он вернёт false, если файл с таким именем уже есть. Поэтому сначала проверяйте существование или удаляйте/переименовывайте назначение вручную.

cpp
if (QFile::exists(newPath)) {
    // Вариант: удалить или переименовать старое
    QFile::remove(newPath);
}
bool ok = QFile::copy(oldPath, newPath);
5. Как переименовать файл и не потерять данные при занятом имени?
QFile::rename() также не перезаписывает существующий файл — вернёт false. Если имя занято, сначала обработайте конфликт (удалить/переименовать старый файл), и только потом вызывайте rename.

cpp
if (!QFile::rename(oldName, newName)) {
    // Имя занято или другая ошибка — обработать
}
6. Как удалить каталог с содержимым и почему файловый метод не подходит?
Файловый метод (QFile::remove) удаляет только файлы, не каталоги. Для каталога с содержимым используйте QDir::removeRecursively() — он рекурсивно удаляет всё внутри.

cpp
QDir dir("D:/temp_folder");
bool ok = dir.removeRecursively();
Почему не файловый метод: QFile::remove не умеет работать с каталогами; для пустого каталога есть QDir::rmdir(), но он требует пустоты.

7. Как сохранить данные проекта в JSON и прочитать обратно?
Используйте QJsonDocument, QJsonObject, QJsonArray. Запись: собрать объект → QJsonDocument(obj).toJson() → записать в QFile. Чтение: прочитать файл → QJsonDocument::fromJson() → object().

cpp
// Сохранение
QJsonObject obj;
obj["name"] = "Project";
QFile file("data.json");
file.open(QIODevice::WriteOnly);
file.write(QJsonDocument(obj).toJson());

// Чтение
file.open(QIODevice::ReadOnly);
QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
QJsonObject loaded = doc.object();
8. Как сделать сохранение надёжным при переполнении диска?
Используйте QSaveFile. Он пишет во временный файл, и только при успехе (вызов commit()) атомарно заменяет целевой файл. При ошибке (например, диск полон) временный файл удаляется, а старые данные остаются нетронутыми.

cpp
QSaveFile file("data.json");
if (file.open(QIODevice::WriteOnly)) {
    file.write(data);
    if (!file.commit()) {
        // Ошибка записи — старый файл цел
    }
}
9. Как правильно выбрать место для файлов приложения на разных системах?
Класс QStandardPaths. Для данных приложения используйте AppDataLocation (постоянные данные) или AppLocalDataLocation (локальные). Он вернёт корректный путь для Windows/macOS/Linux.

cpp
QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
10. Как записать и прочитать текстовый файл с кириллицей?
QTextStream по умолчанию использует UTF-8, что корректно для кириллицы. Явно задайте кодировку для надёжности: setEncoding(QStringConverter::Utf8).

cpp
QFile file("text.txt");
file.open(QIODevice::WriteOnly);
QTextStream out(&file);
out.setEncoding(QStringConverter::Utf8);
out << "Привет, мир!";
11. Как записать и прочитать бинарный файл, чтобы он читался в будущем?
QDataStream обеспечивает независимость от порядка байт и ОС. Для совместимости в будущем: зафиксируйте версию потока (setVersion(QDataStream::Qt_6_0)) и запишите заголовок с магическим числом и версией формата в начале файла.

cpp
QDataStream out(&file);
out.setVersion(QDataStream::Qt_6_0);
out << (quint32)0xA0B0C0D0; // Магическое число
out << (qint32)1;            // Версия формата
// ... данные
12. Как отреагировать на изменение файла другой программой?
QFileSystemWatcher отслеживает пути и emits сигнал fileChanged(const QString&) при изменении, переименовании или удалении файла.

cpp
QFileSystemWatcher *watcher = new QFileSystemWatcher(this);
watcher->addPath("D:/config.ini");
connect(watcher, &QFileSystemWatcher::fileChanged, this, [](const QString &path){
    qDebug() << "Файл изменён:" << path;
});
Нюанс: после переименования/удаления файла watcher перестаёт его отслеживать — нужно заново вызвать addPath().

13. Как показать контекстное меню на дереве?
Установите политику Qt::CustomContextMenu для QTreeView и подключитесь к сигналу customContextMenuRequested(const QPoint&). В слоте создайте QMenu и вызовите exec().

cpp
tree->setContextMenuPolicy(Qt::CustomContextMenu);
connect(tree, &QTreeView::customContextMenuRequested, this, [this, tree](const QPoint &pos){
    QModelIndex index = tree->indexAt(pos);
    if (!index.isValid()) return;
    QMenu menu;
    menu.addAction("Действие");
    menu.exec(tree->viewport()->mapToGlobal(pos));
});

