#pragma once

#include "assistant/AssistantTypes.h"

#include <QUrl>

#include <functional>

namespace assistant {

// The complete list of things he can do. A model can only ask for these; every
// request is checked here, and anything with an effect needs the user's yes.
class ToolBox final {
public:
    struct Host {
        std::function<bool(const QString& action)> perform;     // wave, read, relax, check_time, sleep
        std::function<bool(const QString& text)> remember;
        std::function<bool(const QString& app)> openApp;
        std::function<bool(const QUrl& url)> openWebsite;
    };

    explicit ToolBox(Host host);

    // `mayAct` adds the tools that reach beyond the companion himself.
    [[nodiscard]] static QList<ToolSpec> specs(bool mayAct);

    // What is wrong with the request; empty if nothing.
    [[nodiscard]] static QString problem(const ToolCall& call, bool mayAct);
    // What to ask the user before a valid call runs; empty if it is harmless.
    [[nodiscard]] static QString question(const ToolCall& call);
    [[nodiscard]] ToolResult run(const ToolCall& call, bool mayAct) const;

private:
    Host host_;
};

} // namespace assistant
