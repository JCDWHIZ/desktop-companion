#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

// The conversation in terms that belong to no particular AI provider.
namespace assistant {

struct ToolSpec {
    QString name;
    QString description;
    QJsonObject schema;
};

struct ToolCall {
    QString id;
    QString name;
    QJsonObject arguments;
};

struct ToolResult {
    QString id;
    QString text;
    bool failed{false};
};

struct Turn {
    enum class Role { User, Assistant, Tools };

    Role role{Role::User};
    QString text;
    QList<ToolCall> calls;          // Assistant
    QList<ToolResult> results;      // Tools
    // The answer exactly as the provider wrote it. Some require it back unchanged.
    QJsonArray native;
};

// Turns are only ever added at the end, or the last unanswered ones removed:
// providers may reject a history that was edited.
struct Request {
    QString system;
    QList<Turn> turns;
    QList<ToolSpec> tools;
};

struct Reply {
    enum class End { Complete, ToolUse, CutOff, Refused };

    End end{End::Complete};
    Turn turn;
};

} // namespace assistant
