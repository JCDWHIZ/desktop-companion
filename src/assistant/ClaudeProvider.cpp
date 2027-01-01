#include "assistant/ClaudeProvider.h"

#include <QJsonDocument>

#include <utility>

using namespace Qt::StringLiterals;

namespace assistant {
namespace {
QString typeOf(const QJsonObject& object) { return object.value("type"_L1).toString(); }

void append(QJsonObject& block, QLatin1StringView key, const QJsonValue& more)
{
    block[key] = block.value(key).toString() + more.toString();
}
} // namespace

ClaudeProvider::ClaudeProvider(QString apiKey, QString model, QUrl endpoint)
    : apiKey_(std::move(apiKey)), model_(std::move(model)), endpoint_(std::move(endpoint))
{
}

QString ClaudeProvider::destination() const { return tr("Claude, by Anthropic (over the internet)"); }

QNetworkRequest ClaudeProvider::httpRequest() const
{
    QNetworkRequest request(endpoint_);
    request.setRawHeader("x-api-key", apiKey_.toUtf8());
    request.setRawHeader("anthropic-version", "2026-10-21");
    if (hasFallback()) request.setRawHeader("anthropic-beta", "server-side-fallback-2026-07-01");
    request.setTransferTimeout(120'000);      // of silence; the service sends pings while thinking
    return request;
}

QByteArray ClaudeProvider::httpBody(const Request& request) const
{
    QJsonArray messages;
    for (const auto& turn : request.turns) {
        QJsonArray content;
        switch (turn.role) {
        case Turn::Role::User:
            content << QJsonObject{{"type"_L1, "text"_L1}, {"text"_L1, turn.text}};
            break;
        case Turn::Role::Assistant:
            content = turn.native;
            break;
        case Turn::Role::Tools:
            for (const auto& result : turn.results)
                content << QJsonObject{{"type"_L1, "tool_result"_L1}, {"tool_use_id"_L1, result.id},
                                       {"content"_L1, result.text}, {"is_error"_L1, result.failed}};
            break;
        }
        messages << QJsonObject{{"role"_L1, turn.role == Turn::Role::Assistant ? "assistant"_L1 : "user"_L1},
                                {"content"_L1, content}};
    }
    QJsonObject body{
        {"model"_L1, model_},
        {"max_tokens"_L1, 16000},
        {"stream"_L1, true},
        {"system"_L1, request.system},
        {"messages"_L1, messages},
        // Small talk: quick answers matter more than long thought.
        {"output_config"_L1, QJsonObject{{"effort"_L1, "low"_L1}}},
        {"cache_control"_L1, QJsonObject{{"type"_L1, "ephemeral"_L1}}},
    };
    if (hasFallback()) body["fallbacks"_L1] = "default"_L1;
    QJsonArray tools;
    for (const auto& tool : request.tools)
        tools << QJsonObject{{"name"_L1, tool.name}, {"description"_L1, tool.description},
                             {"input_schema"_L1, tool.schema}, {"eager_input_streaming"_L1, true}};
    if (!tools.isEmpty()) body["tools"_L1] = tools;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void ClaudeProvider::beginReply()
{
    blocks_.clear();
    toolInput_.clear();
    stopReason_.clear();
    complete_ = false;
}

std::optional<QString> ClaudeProvider::consume(const QByteArray& data)
{
    const auto event = QJsonDocument::fromJson(data).object();
    const auto type = typeOf(event);
    const int index = event.value("index"_L1).toInt();
    if (type == "content_block_start"_L1) {
        blocks_[index] = event.value("content_block"_L1).toObject();
    } else if (type == "content_block_delta"_L1) {
        const auto delta = event.value("delta"_L1).toObject();
        const auto kind = typeOf(delta);
        auto& block = blocks_[index];
        if (kind == "text_delta"_L1) {
            append(block, "text"_L1, delta.value("text"_L1));
            emit textArrived(delta.value("text"_L1).toString());
        } else if (kind == "thinking_delta"_L1) {
            append(block, "thinking"_L1, delta.value("thinking"_L1));
        } else if (kind == "signature_delta"_L1) {
            append(block, "signature"_L1, delta.value("signature"_L1));
        } else if (kind == "input_json_delta"_L1) {
            toolInput_[index] += delta.value("partial_json"_L1).toString().toUtf8();
        }
    } else if (type == "message_delta"_L1) {
        const auto reason = event.value("delta"_L1).toObject().value("stop_reason"_L1).toString();
        if (!reason.isEmpty()) stopReason_ = reason;
    } else if (type == "message_stop"_L1) {
        complete_ = true;
    } else if (type == "error"_L1) {
        const auto error = event.value("error"_L1).toObject();
        return explain(typeOf(error) == "overloaded_error"_L1 ? 529 : 500, error.value("message"_L1).toString().left(400));
    }
    return std::nullopt;
}

std::optional<Reply> ClaudeProvider::endReply()
{
    if (!complete_) return std::nullopt;
    Reply reply;
    reply.turn.role = Turn::Role::Assistant;
    if (stopReason_ == "refusal"_L1) {
        reply.end = Reply::End::Refused;
        return reply;
    }
    const bool usesTools = stopReason_ == "tool_use"_L1;
    if (usesTools) reply.end = Reply::End::ToolUse;
    else if (stopReason_ != "end_turn"_L1 && stopReason_ != "stop_sequence"_L1) reply.end = Reply::End::CutOff;

    // Where another model took over, the first one's thoughts and tool calls
    // before that point must not be sent back or acted on.
    int takeover = -1;
    for (auto it = blocks_.cbegin(); it != blocks_.cend(); ++it)
        if (typeOf(it.value()) == "fallback"_L1) takeover = it.key();

    for (auto it = blocks_.begin(); it != blocks_.end(); ++it) {
        auto& block = it.value();
        const auto type = typeOf(block);
        if (it.key() < takeover && type != "text"_L1 && type != "fallback"_L1) continue;
        if (type == "text"_L1) {
            if (block.value("text"_L1).toString().isEmpty()) continue;
            reply.turn.text += block.value("text"_L1).toString();
        } else if (type == "tool_use"_L1) {
            // Half an instruction is never carried out.
            if (!usesTools) return std::nullopt;
            if (const auto input = toolInput_.value(it.key()); !input.isEmpty()) {
                const auto parsed = QJsonDocument::fromJson(input);
                if (!parsed.isObject()) return std::nullopt;
                block["input"_L1] = parsed.object();
            }
            reply.turn.calls << ToolCall{block.value("id"_L1).toString(), block.value("name"_L1).toString(),
                                         block.value("input"_L1).toObject()};
        }
        reply.turn.native << block;
    }
    if (reply.turn.native.isEmpty() || (usesTools && reply.turn.calls.isEmpty())) return std::nullopt;
    return reply;
}

QString ClaudeProvider::explain(int status, const QString& detail) const
{
    switch (status) {
    case 0: return detail.isEmpty()
        ? tr("I could not reach Anthropic. Is the internet connection working?")
        : tr("Could not get a response from Anthropic: %1").arg(detail);
    case 401: return tr("Anthropic did not accept the API key. Please check it in the assistant settings.");
    case 403: return tr("This API key is not allowed to do that. %1").arg(detail);
    case 429: return tr("Too many requests, or the usage limit is reached. Please try again later. %1").arg(detail);
    case 529: return tr("Anthropic is very busy right now. Please try again in a moment.");
    default: break;
    }
    return status >= 500 ? tr("Anthropic has a problem right now (%1). Please try again later.").arg(status)
                         : tr("Anthropic rejected the request (%1). %2").arg(status).arg(detail);
}

} // namespace assistant
