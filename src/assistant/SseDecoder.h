#pragma once

#include <QByteArray>
#include <QList>

namespace assistant {

// Splits a stream of server-sent events into the data of each event, however
// the network cuts it into pieces.
class SseDecoder final {
public:
    [[nodiscard]] QList<QByteArray> feed(const QByteArray& bytes)
    {
        QList<QByteArray> events;
        pending_ += bytes;
        qsizetype start = 0;
        for (qsizetype end; (end = pending_.indexOf('\n', start)) >= 0; start = end + 1) {
            auto line = pending_.mid(start, end - start);
            if (line.endsWith('\r')) line.chop(1);
            if (line.isEmpty()) {
                if (!data_.isEmpty()) events << data_;
                data_.clear();
            } else if (line.startsWith("data:")) {
                if (!data_.isEmpty()) data_ += '\n';
                data_ += line.mid(line.startsWith("data: ") ? 6 : 5);
            }
        }
        pending_.remove(0, start);
        return events;
    }

    void reset() { pending_.clear(); data_.clear(); }

private:
    QByteArray pending_;
    QByteArray data_;
};

} // namespace assistant
