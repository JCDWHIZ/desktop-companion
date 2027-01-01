#include "assistant/ToolBox.h"

#include "assistant/AssistantMemory.h"

#include <QDateTime>
#include <QLocale>

#include <utility>

using namespace Qt::StringLiterals;

namespace assistant {
namespace {
const QStringList actions{u"wave"_s, u"read"_s, u"relax"_s, u"check_time"_s, u"sleep"_s};
const QStringList apps{u"notepad"_s, u"calculator"_s, u"paint"_s, u"file_explorer"_s, u"windows_settings"_s};

QJsonObject schema(const QString& parameter = {}, const QString& description = {}, const QStringList& choices = {})
{
    QJsonObject properties;
    QJsonArray required;
    if (!parameter.isEmpty()) {
        QJsonObject property{{"type"_L1, "string"_L1}, {"description"_L1, description}};
        if (!choices.isEmpty()) property["enum"_L1] = QJsonArray::fromStringList(choices);
        properties[parameter] = property;
        required << parameter;
    }
    return {{"type"_L1, "object"_L1}, {"properties"_L1, properties}, {"required"_L1, required},
            {"additionalProperties"_L1, false}};
}

QUrl website(const ToolCall& call) { return QUrl(call.arguments.value("url"_L1).toString(), QUrl::StrictMode); }
} // namespace

ToolBox::ToolBox(Host host) : host_(std::move(host)) {}

QList<ToolSpec> ToolBox::specs(bool mayAct)
{
    QList<ToolSpec> list{
        {u"current_time"_s, u"Returns the user's local date and time."_s, schema()},
        {u"companion_action"_s, u"Makes you, the robot on the desktop, do something visible."_s,
         schema(u"action"_s, u"What to do."_s, actions)},
        {u"remember"_s,
         u"Keeps one short fact about the user for later conversations. Use it only when the user asks you to "
         "remember something. The user is asked to approve it."_s,
         schema(u"fact"_s, u"The fact in one sentence, at most %1 characters."_s.arg(AssistantMemory::maxLength))},
    };
    if (mayAct) {
        list << ToolSpec{u"open_app"_s, u"Opens a program on the user's computer. The user is asked to approve it."_s,
                         schema(u"app"_s, u"Which program."_s, apps)}
             << ToolSpec{u"open_website"_s, u"Opens a web page in the user's browser. The user is asked to approve it. "
                                            "You do not get to see the page."_s,
                         schema(u"url"_s, u"The complete address, starting with https://"_s)};
    }
    return list;
}

QString ToolBox::problem(const ToolCall& call, bool mayAct)
{
    for (const auto& spec : specs(mayAct)) {
        if (spec.name != call.name) continue;
        const auto properties = spec.schema.value("properties"_L1).toObject();
        for (auto it = call.arguments.begin(); it != call.arguments.end(); ++it)
            if (!properties.contains(it.key())) return u"Unknown argument: %1"_s.arg(it.key());
        for (auto it = properties.begin(); it != properties.end(); ++it) {
            const auto value = call.arguments.value(it.key());
            if (!value.isString() || value.toString().trimmed().isEmpty()) return u"Missing argument: %1"_s.arg(it.key());
            const auto choices = it.value().toObject().value("enum"_L1).toArray();
            if (!choices.isEmpty() && !choices.contains(value)) return u"Not one of the allowed values: %1"_s.arg(it.key());
        }
        if (call.name == "remember"_L1 && call.arguments.value("fact"_L1).toString().simplified().size() > AssistantMemory::maxLength)
            return u"The fact is too long."_s;
        if (call.name == "open_website"_L1) {
            const auto url = website(call);
            if (!url.isValid() || url.scheme() != "https"_L1 || !url.host().contains(u'.') || !url.userInfo().isEmpty()
                || url.toEncoded().size() > 500)
                return u"Only complete, ordinary https:// addresses can be opened."_s;
        }
        return {};
    }
    return u"There is no such tool."_s;
}

QString ToolBox::question(const ToolCall& call)
{
    if (call.name == "remember"_L1)
        return u"May I remember this?\n\n%1"_s.arg(call.arguments.value("fact"_L1).toString().simplified());
    if (call.name == "open_app"_L1)
        return u"May I open this program?\n\n%1"_s.arg(call.arguments.value("app"_L1).toString().replace(u'_', u' '));
    // Encoded, so that look-alike letters in an address cannot hide.
    if (call.name == "open_website"_L1)
        return u"May I open this page in your browser?\n\n%1"_s.arg(QString::fromLatin1(website(call).toEncoded()));
    return {};
}

ToolResult ToolBox::run(const ToolCall& call, bool mayAct) const
{
    if (const auto wrong = problem(call, mayAct); !wrong.isEmpty()) return {call.id, wrong, true};
    if (call.name == "current_time"_L1)
        return {call.id, QLocale::c().toString(QDateTime::currentDateTime(), u"dddd, d MMMM yyyy, HH:mm"_s), false};
    bool done = false;
    if (call.name == "companion_action"_L1) done = host_.perform(call.arguments.value("action"_L1).toString());
    else if (call.name == "remember"_L1) done = host_.remember(call.arguments.value("fact"_L1).toString());
    else if (call.name == "open_app"_L1) done = host_.openApp(call.arguments.value("app"_L1).toString());
    else if (call.name == "open_website"_L1) done = host_.openWebsite(website(call));
    return {call.id, done ? u"Done."_s : u"That did not work."_s, !done};
}

} // namespace assistant
