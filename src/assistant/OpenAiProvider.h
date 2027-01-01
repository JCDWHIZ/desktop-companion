#pragma once

#include "assistant/AssistantProvider.h"

#include <QMap>
#include <QUrl>

namespace assistant {

// Any remote service that speaks OpenAI's Chat Completions interface over HTTPS:
// OpenAI (ChatGPT), Google Gemini, NVIDIA NIM (Nemotron & more), DeepSeek,
// OpenRouter, Groq, Mistral, xAI, and similar services.
class OpenAiProvider final : public AssistantProvider {
    Q_OBJECT

public:
    OpenAiProvider(QString serviceName, QUrl baseUrl, QString apiKey, QString model);

    // Remote services must use HTTPS with no embedded credentials.
    [[nodiscard]] static bool isAcceptable(const QUrl& address);

    [[nodiscard]] QString destination() const override;

protected:
    [[nodiscard]] QNetworkRequest httpRequest() const override;
    [[nodiscard]] QByteArray httpBody(const Request& request) const override;
    void beginReply() override;
    [[nodiscard]] std::optional<QString> consume(const QByteArray& event) override;
    [[nodiscard]] std::optional<Reply> endReply() override;
    [[nodiscard]] QString explain(int status, const QString& detail) const override;

private:
    struct PartialCall { QString id, name; QByteArray arguments; };

    QString serviceName_;
    QUrl baseUrl_;
    QString apiKey_;
    QString model_;
    QString text_;
    QMap<int, PartialCall> calls_;
    QString finishReason_;
    bool sawDone_{false};
};

} // namespace assistant
