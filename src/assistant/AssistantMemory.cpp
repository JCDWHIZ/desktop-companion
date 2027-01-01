#include "assistant/AssistantMemory.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <utility>

using namespace Qt::StringLiterals;

namespace assistant {

AssistantMemory::AssistantMemory(QString filePath) : filePath_(std::move(filePath)) { load(); }

QString AssistantMemory::defaultFilePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(u"memory.json"_s);
}

void AssistantMemory::load()
{
    QFile file(filePath_);
    if (!file.open(QIODevice::ReadOnly)) return;
    const auto document = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!document.isObject() || document.object().value("version"_L1).toInt() != 1) {
        // Unreadable, or from a newer version: set aside instead of overwritten.
        QFile::remove(filePath_ + ".unreadable"_L1);
        QFile::rename(filePath_, filePath_ + ".unreadable"_L1);
        return;
    }
    for (const auto& value : document.object().value("entries"_L1).toArray()) {
        const auto entry = value.toObject();
        entries_ << Entry{entry.value("id"_L1).toString(), entry.value("text"_L1).toString(),
                          QDateTime::fromString(entry.value("createdAt"_L1).toString(), Qt::ISODate)};
    }
}

bool AssistantMemory::save(const QList<Entry>& entries)
{
    QJsonArray list;
    for (const auto& entry : entries)
        list << QJsonObject{{"id"_L1, entry.id}, {"text"_L1, entry.text},
                            {"createdAt"_L1, entry.createdAt.toString(Qt::ISODate)}};
    QDir().mkpath(QFileInfo(filePath_).path());
    QSaveFile file(filePath_);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(QJsonDocument(QJsonObject{{"version"_L1, 1}, {"entries"_L1, list}}).toJson());
    if (!file.commit()) return false;
    entries_ = entries;
    return true;
}

bool AssistantMemory::add(const QString& text)
{
    const auto clean = text.simplified();
    if (clean.isEmpty() || clean.size() > maxLength || entries_.size() >= maxEntries) return false;
    for (const auto& entry : entries_)
        if (entry.text.compare(clean, Qt::CaseInsensitive) == 0) return true;
    auto entries = entries_;
    entries << Entry{QUuid::createUuid().toString(QUuid::WithoutBraces), clean, QDateTime::currentDateTimeUtc()};
    return save(entries);
}

bool AssistantMemory::remove(const QString& id)
{
    auto entries = entries_;
    entries.removeIf([&id](const Entry& entry) { return entry.id == id; });
    return save(entries);
}

bool AssistantMemory::clear() { return save({}); }

} // namespace assistant
