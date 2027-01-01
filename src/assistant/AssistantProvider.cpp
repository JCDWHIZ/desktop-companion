#include "assistant/AssistantProvider.h"

#include <QJsonDocument>
#include <QNetworkReply>

namespace assistant {

AssistantProvider::~AssistantProvider() { cancel(); }

void AssistantProvider::send(const Request& request)
{
    cancel();
    decoder_.reset();
    errorBody_.clear();
    beginReply();
    auto http = httpRequest();
    http.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // A redirect could carry the key and the conversation somewhere else.
    http.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    http.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    http.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    // Avoid Windows HTTP/2 flow-control stalls on long-lived SSE POST streams.
    http.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    reply_ = network_.post(http, httpBody(request));
    connect(reply_, &QNetworkReply::readyRead, this, &AssistantProvider::read);
    connect(reply_, &QNetworkReply::finished, this, &AssistantProvider::complete);
}

void AssistantProvider::cancel()
{
    if (!reply_) return;
    auto* reply = reply_.data();
    reply_.clear();
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void AssistantProvider::read()
{
    if (!reply_) return;
    const auto bytes = reply_->readAll();
    if (reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
        if (errorBody_.size() < 64 * 1024) errorBody_ += bytes;
        return;
    }
    for (const auto& event : decoder_.feed(bytes)) {
        if (const auto problem = consume(event)) {
            fail(*problem);
            return;
        }
        if (!reply_) return;        // a listener cancelled
    }
}

void AssistantProvider::complete()
{
    read();
    if (!reply_) return;
    const int status = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200) {
        const auto doc = QJsonDocument::fromJson(errorBody_);
        QString detail;
        if (doc.isArray() && !doc.array().isEmpty()) {
            const auto first = doc.array().at(0).toObject();
            const auto error = first.value(QStringLiteral("error"));
            detail = error.isObject() ? error.toObject().value(QStringLiteral("message")).toString() : error.toString();
        } else if (doc.isObject()) {
            const auto object = doc.object();
            const auto error = object.value(QStringLiteral("error"));
            if (error.isObject()) detail = error.toObject().value(QStringLiteral("message")).toString();
            else if (error.isString()) detail = error.toString();
            if (detail.isEmpty()) detail = object.value(QStringLiteral("detail")).toString();
            if (detail.isEmpty()) detail = object.value(QStringLiteral("title")).toString();
            if (detail.isEmpty()) detail = object.value(QStringLiteral("message")).toString();
        }
        if (status == 0 && detail.isEmpty()) {
            const auto err = reply_->error();
            if (err == QNetworkReply::OperationCanceledError || err == QNetworkReply::TimeoutError)
                detail = tr("The request timed out before the server responded.");
            else if (err != QNetworkReply::NoError)
                detail = reply_->errorString();
        }
        fail(explain(status, detail.left(400)));
        return;
    }
    const auto reply = endReply();
    if (!reply) {
        fail(tr("The answer stopped before it was complete. Please try again."));
        return;
    }
    reply_->deleteLater();
    reply_.clear();
    emit finished(*reply);
}

void AssistantProvider::fail(const QString& message)
{
    cancel();
    emit failed(message);
}

} // namespace assistant
