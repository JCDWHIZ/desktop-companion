#pragma once

#include "assistant/AssistantMemory.h"
#include "assistant/AssistantProvider.h"
#include "assistant/ToolBox.h"

#include <memory>

namespace assistant {

struct SharedFile {
    QString name;
    QString text;
};

// One conversation: keeps the turns, lets the model use tools, and stops for the
// user's permission. The conversation lives in memory only.
class Assistant final : public QObject {
    Q_OBJECT

public:
    Assistant(AssistantMemory& memory, ToolBox tools, QObject* parent = nullptr);

    // Starts a new conversation. Null switches the assistant off.
    void use(std::unique_ptr<AssistantProvider> provider, bool mayAct);
    void startOver();

    [[nodiscard]] bool isReady() const noexcept { return provider_ != nullptr; }
    [[nodiscard]] bool isBusy() const noexcept { return busy_; }
    [[nodiscard]] QString destination() const { return provider_ ? provider_->destination() : QString(); }

    void ask(const QString& text, const QList<SharedFile>& files = {});
    // Gives up on the current question as if it had not been asked.
    void stop();
    void answerPermission(bool allowed);

signals:
    void busyChanged(bool busy);
    void textArrived(const QString& text);
    void permissionNeeded(const QString& question);
    // For the local audit trail: which tool, and what became of it.
    void toolHandled(const QString& tool, const QString& outcome);
    // `note` tells the user about an answer that is not complete.
    void answered(const QString& text, const QString& note);
    void failed(const QString& message);

private:
    static constexpr int maxRounds = 6;

    void request();
    void handle(const Reply& reply);
    void nextCall();
    void finishCall(const ToolResult& result, const QString& outcome);
    void giveUp(const QString& message);
    void setBusy(bool busy);
    [[nodiscard]] QString systemPrompt() const;

    AssistantMemory& memory_;
    ToolBox tools_;
    std::unique_ptr<AssistantProvider> provider_;
    Request conversation_;
    qsizetype answeredTurns_{0};    // where to return to if a question fails
    int rounds_{0};
    QList<ToolCall> waiting_;
    QList<ToolResult> results_;
    bool mayAct_{false};
    bool busy_{false};
    bool asking_{false};
};

} // namespace assistant
