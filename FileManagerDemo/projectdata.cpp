#include "projectdata.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

namespace {
    constexpr quint32 kMagic = 0x464D4431; // "FMD1"
    constexpr quint32 kBinaryVersion = 1;
    constexpr int kJsonVersion = 1;

    QString itemToLine(const ProjectItem& item)
    {
        return QStringLiteral("%1\t%2\t%3\t%4")
            .arg(item.title, item.comment)
            .arg(item.priority)
            .arg(item.created.toString(Qt::ISODate));
    }
} // namespace

QString ProjectData::storageDirectory()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir); // каталога может не быть — создаём всю цепочку
    return dir;
}

QString ProjectData::defaultJsonPath()
{
    return QDir(storageDirectory()).filePath(QStringLiteral("project.json"));
}

void ProjectData::setError(QString* error, const QString& text)
{
    if (error)
        *error = text;
}

// ---------- JSON ----------

bool ProjectData::saveJson(const QString& path, QString* error) const
{
    QJsonArray array;
    for (const ProjectItem& item : items) {
        QJsonObject obj;
        obj["title"] = item.title;
        obj["comment"] = item.comment;
        obj["priority"] = item.priority;
        obj["created"] = item.created.toString(Qt::ISODate);
        array.append(obj);
    }

    QJsonObject root;
    root["formatVersion"] = kJsonVersion;
    root["savedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["lastDirectory"] = lastDirectory;
    root["items"] = array;

    // Атомарная запись: при сбое старый файл остаётся целым.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл для записи: %1")
            .arg(file.errorString()));
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        setError(error, QStringLiteral("Запись не завершена: %1").arg(file.errorString()));
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Не удалось сохранить файл (место/права): %1")
            .arg(file.errorString()));
        return false;
    }
    return true;
}

bool ProjectData::loadJson(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.exists()) {
        setError(error, QStringLiteral("Файл проекта не найден: %1").arg(path));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        setError(error, QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString()));
        return false;
    }
    if (!doc.isObject()) {
        setError(error, QStringLiteral("Ожидался JSON-объект верхнего уровня"));
        return false;
    }

    const QJsonObject root = doc.object();
    if (root.value("formatVersion").toInt() != kJsonVersion) {
        setError(error, QStringLiteral("Неподдерживаемая версия формата"));
        return false;
    }

    QList<ProjectItem> loaded;
    const QJsonArray array = root.value("items").toArray();
    for (const QJsonValue& value : array) {
        const QJsonObject obj = value.toObject();
        ProjectItem item;
        item.title = obj.value("title").toString();
        item.comment = obj.value("comment").toString();
        item.priority = obj.value("priority").toInt();
        item.created = QDateTime::fromString(obj.value("created").toString(), Qt::ISODate);
        loaded.append(item);
    }

    items = loaded;
    lastDirectory = root.value("lastDirectory").toString();
    return true;
}

// ---------- Текст ----------

bool ProjectData::exportText(const QString& path, QString* error) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "# FileManagerDemo text export v1\n";
    out << "# title\tcomment\tpriority\tcreated\n";
    for (const ProjectItem& item : items)
        out << itemToLine(item) << '\n';
    out.flush();
    if (file.error() != QFile::NoError) {
        setError(error, QStringLiteral("Ошибка записи: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

bool ProjectData::importText(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    QList<ProjectItem> loaded;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QStringList fields = line.split('\t');
        if (fields.size() < 4) {
            setError(error, QStringLiteral("Строка повреждена: %1").arg(line));
            return false;
        }
        ProjectItem item;
        item.title = fields.at(0);
        item.comment = fields.at(1);
        item.priority = fields.at(2).toInt();
        item.created = QDateTime::fromString(fields.at(3), Qt::ISODate);
        loaded.append(item);
    }
    items = loaded;
    return true;
}

// ---------- Бинарный формат ----------

bool ProjectData::saveBinary(const QString& path, QString* error) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_0);
    out << kMagic << kBinaryVersion << lastDirectory << qint32(items.size());
    for (const ProjectItem& item : items)
        out << item.title << item.comment << qint32(item.priority) << item.created;
    if (file.error() != QFile::NoError) {
        setError(error, QStringLiteral("Ошибка записи: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

bool ProjectData::loadBinary(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_0);

    quint32 magic = 0;
    quint32 version = 0;
    in >> magic >> version;
    if (magic != kMagic) {
        setError(error, QStringLiteral("Это не файл проекта (не совпало магическое число)"));
        return false;
    }
    if (version != kBinaryVersion) {
        setError(error, QStringLiteral("Неподдерживаемая версия бинарного формата"));
        return false;
    }

    QString dir;
    qint32 count = 0;
    in >> dir >> count;
    if (count < 0 || count > 1000000) {
        setError(error, QStringLiteral("Некорректное количество элементов"));
        return false;
    }

    QList<ProjectItem> loaded;
    for (qint32 i = 0; i < count; ++i) {
        ProjectItem item;
        qint32 priority = 0;
        in >> item.title >> item.comment >> priority >> item.created;
        item.priority = priority;
        loaded.append(item);
    }
    if (in.status() != QDataStream::Ok) {
        setError(error, QStringLiteral("Файл повреждён или обрезан"));
        return false;
    }

    items = loaded;
    lastDirectory = dir;
    return true;
}