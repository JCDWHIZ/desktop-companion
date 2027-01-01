#include "assistant/LocalProvider.h"

#include <QHostAddress>
#include <QJsonDocument>

#include <utility>

using namespace Qt::StringLiterals;

namespace assistant {

LocalProvider::LocalProvider(QUrl address, QString model) : address_(std::move(address)), model_(std::move(model)) {}

bool LocalProvider::isAcceptable(const QUrl& address)
{
    if (!address.isValid() || (address.scheme() != "http"_L1 && address.scheme() != "https"_L1)) return false;
    return address.host() == "localhost"_L1 || QHostAddress(address.host()).isLoopback();
}

QString LocalProvider::destination() const { return tr("%1, on this computer").arg(model_); }

QNetworkRequest LocalProvider::httpRequest() const
{
    auto url = address_;
    auto path = url.path();
    while (path.endsWith(u'/')) path.chop(1);
    if (!path.endsWith("/v1"_L1)) path += "/v1"_L1;
    url.setPath(path + "/chat/completions"_L1);
    QNetworkRequest request(url);
    request.setTransferTimeout(10 * 60'000);        // loading a model can take minutes
    return request;
}

QByteArray LocalProvider::httpBody(const Request& request) const
{
    QJsonArray messages{QJsonObject{{"role"_L1, "system"_L1}, {"content"_L1, request.system}}};
    for (const auto& turn : request.turns) {
        switch (turn.role) {
        case Turn::Role::User:
            messages << QJsonObject{{"role"_L1, "user"_L1}, {"content"_L1, turn.text}};
            break;
        case Turn::Role::Assistant: {
            QJsonObject message{{"role"_L1, "assistant"_L1}, {"content"_L1, turn.text}};
            QJsonArray calls;
            for (const auto& call : turn.calls)
                calls << QJsonObject{{"id"_L1, call.id}, {"type"_L1, "function"_L1},
                                     {"function"_L1, QJsonObject{{"name"_L1, call.name},
                                         {"arguments"_L1, QString::fromUtf8(QJsonDocument(call.arguments).toJson(QJsonDocument::Compact))}}}};
            if (!calls.isEmpty()) message["tool_calls"_L1] = calls;
            messages << message;
            break;
        }
        case Turn::Role::Tools:
            for (const auto& result : turn.results)
                messages << QJsonObject{{"role"_L1, "tool"_L1}, {"tool_call_id"_L1, result.id}, {"content"_L1, result.text}};
            break;
        }
    }
    QJsonObject body{{"model"_L1, model_}, {"stream"_L1, true}, {"messages"_L1, messages}};
    QJsonArray tools;
    for (const auto& tool : request.tools)
        tools << QJsonObject{{"type"_L1, "function"_L1},
                             {"function"_L1, QJsonObject{{"name"_L1, tool.name}, {"description"_L1, tool.description},
                                                         {"parameters"_L1, tool.schema}}}};
    if (!tools.isEmpty()) body["tools"_L1] = tools;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void LocalProvider::beginReply()
{
    text_.clear();
    calls_.clear();
    finishReason_.clear();
    sawDone_ = false;
}

std::optional<QString> LocalProvider::consume(const QByteArray& data)
{
    if (data == "[DONE]") {
        sawDone_ = true;
        return std::nullopt;
    }
    const auto event = QJsonDocument::fromJson(data).object();
    if (const auto error = event.value("error"_L1); !error.isUndefined() && !error.isNull())
        return explain(500, error.isObject() ? error.toObject().value("message"_L1).toString() : error.toString());
    const auto choices = event.value("choices"_L1).toArray();
    if (choices.isEmpty()) return std::nullopt;
    const auto choice = choices.at(0).toObject();
    const auto delta = choice.value("delta"_L1).toObject();
    if (const auto text = delta.value("content"_L1).toString(); !text.isEmpty()) {
        text_ += text;
        emit textArrived(text);
    }
    for (const auto& value : delta.value("tool_calls"_L1).toArray()) {
        const auto part = value.toObject();
        const auto function = part.value("function"_L1).toObject();
        auto& call = calls_[part.value("index"_L1).toInt()];
        if (const auto id = part.value("id"_L1).toString(); !id.isEmpty()) call.id = id;
        if (const auto name = function.value("name"_L1).toString(); !name.isEmpty()) call.name = name;
        call.arguments += function.value("arguments"_L1).toString().toUtf8();
    }
    if (const auto reason = choice.value("finish_reason"_L1).toString(); !reason.isEmpty()) finishReason_ = reason;
    return std::nullopt;
}

std::optional<Reply> LocalProvider::endReply()
{
    if (finishReason_.isEmpty() && !(sawDone_ && (!text_.isEmpty() || !calls_.isEmpty()))) return std::nullopt;
    Reply reply;
    reply.turn.role = Turn::Role::Assistant;
    reply.turn.text = text_;
    if (finishReason_ == "length"_L1) {
        if (!calls_.isEmpty()) return std::nullopt;
        reply.end = Reply::End::CutOff;
    }
    for (auto it = calls_.cbegin(); it != calls_.cend(); ++it) {
        const auto parsed = QJsonDocument::fromJson(it->arguments.isEmpty() ? QByteArray("{}") : it->arguments);
        if (!parsed.isObject()) return std::nullopt;
        reply.turn.calls << ToolCall{it->id.isEmpty() ? u"call_%1"_s.arg(it.key()) : it->id, it->name, parsed.object()};
        reply.end = Reply::End::ToolUse;
    }
    if (reply.turn.text.isEmpty() && reply.turn.calls.isEmpty()) return std::nullopt;
    return reply;
}

QString LocalProvider::explain(int status, const QString& detail) const
{
    if (status == 0) return tr("No local model is answering at %1. Is Ollama or LM Studio running?").arg(address_.toString());
    if (status == 404) return tr("The model \"%1\" was not found there. %2").arg(model_, detail);
    return tr("The local model reported a problem (%1). %2").arg(status).arg(detail);
}

} // namespace assistant
