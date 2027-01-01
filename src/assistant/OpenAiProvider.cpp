#include "assistant/OpenAiProvider.h"

#include <QJsonDocument>

#include <utility>

using namespace Qt::StringLiterals;

namespace assistant {

OpenAiProvider::OpenAiProvider(QString serviceName, QUrl baseUrl, QString apiKey, QString model)
    : serviceName_(std::move(serviceName)), baseUrl_(std::move(baseUrl)),
      apiKey_(std::move(apiKey)), model_(std::move(model))
{
}

bool OpenAiProvider::isAcceptable(const QUrl& address)
{
    return address.isValid() && address.scheme() == "https"_L1 && !address.host().isEmpty() && address.userInfo().isEmpty();
}

QString OpenAiProvider::destination() const { return tr("%1 (%2, over the internet)").arg(model_, serviceName_); }

QNetworkRequest OpenAiProvider::httpRequest() const
{
    auto url = baseUrl_;
    auto path = url.path();
    while (path.endsWith(u'/')) path.chop(1);
    if (!path.endsWith("/chat/completions"_L1)) path += "/chat/completions"_L1;
    url.setPath(path);
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + apiKey_.toUtf8());
    request.setRawHeader("Accept", "text/event-stream");
    request.setTransferTimeout(120'000);
    return request;
}

QByteArray OpenAiProvider::httpBody(const Request& request) const
{
    QJsonArray messages{QJsonObject{{"role"_L1, "system"_L1}, {"content"_L1, request.system}}};
    for (const auto& turn : request.turns) {
        switch (turn.role) {
        case Turn::Role::User:
            messages << QJsonObject{{"role"_L1, "user"_L1}, {"content"_L1, turn.text}};
            break;
        case Turn::Role::Assistant: {
            QJsonArray calls;
            for (const auto& call : turn.calls)
                calls << QJsonObject{{"id"_L1, call.id}, {"type"_L1, "function"_L1},
                                     {"function"_L1, QJsonObject{{"name"_L1, call.name},
                                         {"arguments"_L1, QString::fromUtf8(QJsonDocument(call.arguments).toJson(QJsonDocument::Compact))}}}};
            QJsonObject message{{"role"_L1, "assistant"_L1}};
            message["content"_L1] = (turn.text.isEmpty() && !calls.isEmpty()) ? QJsonValue(QJsonValue::Null) : QJsonValue(turn.text);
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
    // Disable Nemotron thinking mode for quick companion replies and to avoid
    // long silent reasoning stalls on integrate.api.nvidia.com.
    if (baseUrl_.host().compare("integrate.api.nvidia.com"_L1, Qt::CaseInsensitive) == 0
        && model_.startsWith("nvidia/nemotron"_L1, Qt::CaseInsensitive)) {
        body["chat_template_kwargs"_L1] = QJsonObject{{"enable_thinking"_L1, false}};
    }
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void OpenAiProvider::beginReply()
{
    text_.clear();
    calls_.clear();
    finishReason_.clear();
    sawDone_ = false;
}

std::optional<QString> OpenAiProvider::consume(const QByteArray& data)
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
        const auto name = function.value("name"_L1).toString();
        int index = 0;
        if (part.contains("index"_L1)) index = part.value("index"_L1).toInt();
        else if (name.isEmpty() && !calls_.isEmpty()) index = calls_.lastKey();
        else index = static_cast<int>(calls_.size());
        auto& call = calls_[index];
        if (const auto id = part.value("id"_L1).toString(); !id.isEmpty()) call.id = id;
        if (!name.isEmpty()) call.name = name;
        call.arguments += function.value("arguments"_L1).toString().toUtf8();
    }
    if (const auto reason = choice.value("finish_reason"_L1).toString(); !reason.isEmpty())
        finishReason_ = reason.toLower();
    return std::nullopt;
}

std::optional<Reply> OpenAiProvider::endReply()
{
    if (finishReason_.isEmpty() && !(sawDone_ && (!text_.isEmpty() || !calls_.isEmpty()))) return std::nullopt;
    Reply reply;
    reply.turn.role = Turn::Role::Assistant;
    if (finishReason_ == "content_filter"_L1) {
        reply.end = Reply::End::Refused;
        return reply;
    }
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

QString OpenAiProvider::explain(int status, const QString& detail) const
{
    switch (status) {
    case 0: return detail.isEmpty()
        ? tr("I could not reach %1. Is the internet connection working?").arg(serviceName_)
        : tr("Could not get a response from %1: %2").arg(serviceName_, detail);
    case 401: return tr("%1 did not accept the API key. Please check it in the assistant settings.").arg(serviceName_);
    case 403: return tr("This API key is not allowed to do that at %1. %2").arg(serviceName_, detail);
    case 404: return tr("The model \"%1\" or address was not found at %2. %3").arg(model_, serviceName_, detail);
    case 429: return tr("Too many requests, or the usage limit at %1 is reached. Please try again later. %2").arg(serviceName_, detail);
    default: break;
    }
    return status >= 500 ? tr("%1 has a problem right now (%2). Please try again later. %3").arg(serviceName_).arg(status).arg(detail)
                         : tr("%1 rejected the request (%2). %3").arg(serviceName_).arg(status).arg(detail);
}

} // namespace assistant
