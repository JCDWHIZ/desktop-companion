#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

namespace assistant {

// What the user agreed that he may remember. A plain file on this computer that
// they can read, trim and empty at any time.
class AssistantMemory final {
public:
    struct Entry {
        QString id;
        QString text;
        QDateTime createdAt;
    };

    static constexpr int maxEntries = 100;
    static constexpr int maxLength = 300;

    explicit AssistantMemory(QString filePath = defaultFilePath());

    [[nodiscard]] static QString defaultFilePath();

    [[nodiscard]] const QList<Entry>& entries() const noexcept { return entries_; }
    // Each returns whether the change is safely on disk.
    bool add(const QString& text);
    bool remove(const QString& id);
    bool clear();

private:
    void load();
    [[nodiscard]] bool save(const QList<Entry>& entries);

    QString filePath_;
    QList<Entry> entries_;
};

} // namespace assistant
