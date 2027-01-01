#pragma once

#include "assistant/AssistantProvider.h"

#include <QMap>
#include <QUrl>

namespace assistant {

// A model on this computer, served by Ollama, LM Studio or anything else that
// offers the common chat-completions interface.
class LocalProvider final : public AssistantProvider {
    Q_OBJECT

public:
    LocalProvider(QUrl address, QString model);

    // Only this computer: anything further away would not be "local".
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

    QUrl address_;
    QString model_;
    QString text_;
    QMap<int, PartialCall> calls_;
    QString finishReason_;
    bool sawDone_{false};
};

} // namespace assistant
