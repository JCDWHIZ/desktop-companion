#pragma once

#include "assistant/AssistantProvider.h"

#include <QHash>
#include <QMap>
#include <QUrl>

namespace assistant {

// Claude through Anthropic's Messages API. There is no official C++ library, so
// this speaks HTTP directly.
class ClaudeProvider final : public AssistantProvider {
    Q_OBJECT

public:
    ClaudeProvider(QString apiKey, QString model,
                   QUrl endpoint = QUrl(QStringLiteral("https://api.anthropic.com/v1/messages")));

    [[nodiscard]] QString destination() const override;

protected:
    [[nodiscard]] QNetworkRequest httpRequest() const override;
    [[nodiscard]] QByteArray httpBody(const Request& request) const override;
    void beginReply() override;
    [[nodiscard]] std::optional<QString> consume(const QByteArray& event) override;
    [[nodiscard]] std::optional<Reply> endReply() override;
    [[nodiscard]] QString explain(int status, const QString& detail) const override;

private:
    // If the chosen model's safety check declines, another model may answer.
    [[nodiscard]] bool hasFallback() const { return !model_.startsWith(QLatin1StringView("claude-haiku")); }

    QString apiKey_;
    QString model_;
    QUrl endpoint_;
    QMap<int, QJsonObject> blocks_;
    QHash<int, QByteArray> toolInput_;
    QString stopReason_;
    bool complete_{false};
};

} // namespace assistant
