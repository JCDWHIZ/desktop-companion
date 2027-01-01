#pragma once

#include "assistant/AssistantTypes.h"
#include "assistant/SseDecoder.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QPointer>

#include <optional>

class QNetworkReply;

namespace assistant {

// Sends one request at a time and reports the answer as it arrives. This is the
// only place where the companion's conversation leaves the process.
class AssistantProvider : public QObject {
    Q_OBJECT

public:
    ~AssistantProvider() override;

    // Shown to the user, so that it is always clear where their words go.
    [[nodiscard]] virtual QString destination() const = 0;

    void send(const Request& request);
    void cancel();

signals:
    void textArrived(const QString& text);
    void finished(const assistant::Reply& reply);
    void failed(const QString& message);

protected:
    AssistantProvider() = default;

    [[nodiscard]] virtual QNetworkRequest httpRequest() const = 0;
    [[nodiscard]] virtual QByteArray httpBody(const Request& request) const = 0;
    virtual void beginReply() = 0;
    // Returns an explanation if the stream reports a problem.
    [[nodiscard]] virtual std::optional<QString> consume(const QByteArray& event) = 0;
    // Empty while the answer is incomplete or unusable.
    [[nodiscard]] virtual std::optional<Reply> endReply() = 0;
    // `status` is 0 when no connection was made.
    [[nodiscard]] virtual QString explain(int status, const QString& detail) const = 0;

private:
    void read();
    void complete();
    void fail(const QString& message);

    QNetworkAccessManager network_;
    QPointer<QNetworkReply> reply_;
    SseDecoder decoder_;
    QByteArray errorBody_;
};

} // namespace assistant
