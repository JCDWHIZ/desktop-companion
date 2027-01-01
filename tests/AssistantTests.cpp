// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "assistant/Assistant.h"
#include "assistant/ClaudeProvider.h"
#include "assistant/LocalProvider.h"
#include "assistant/OpenAiProvider.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include <cassert>
#include <cstdlib>
#include <iostream>

using namespace Qt::StringLiterals;
using namespace assistant;

namespace {
// Answers each request with the next prepared response, a few bytes at a time.
class FakeServer final : public QObject {
public:
    struct Response { int status{200}; QByteArray body; bool hang{false}; };

    QList<Response> responses;
    QList<QByteArray> headers;
    QList<QJsonObject> bodies;

    FakeServer()
    {
        const bool listening = server_.listen(QHostAddress::LocalHost);
        assert(listening);
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            auto* socket = server_.nextPendingConnection();
            auto* received = new QByteArray;
            connect(socket, &QObject::destroyed, this, [received] { delete received; });
            connect(socket, &QTcpSocket::readyRead, this, [this, socket, received] {
                *received += socket->readAll();
                const auto split = received->indexOf("\r\n\r\n");
                if (split < 0) return;
                const auto head = received->left(split);
                const auto lower = head.toLower();
                const auto at = lower.indexOf("content-length:");
                const auto length = lower.mid(at + 15, lower.indexOf('\r', at) - at - 15).trimmed().toInt();
                if (received->size() < split + 4 + length) return;
                headers << head;
                bodies << QJsonDocument::fromJson(received->mid(split + 4, length)).object();
                received->clear();
                assert(!responses.isEmpty());
                const auto response = responses.takeFirst();
                if (response.hang) return;
                socket->write("HTTP/1.1 " + QByteArray::number(response.status) + " X\r\nConnection: close\r\n\r\n");
                for (qsizetype i = 0; i < response.body.size(); i += 7) {
                    socket->write(response.body.mid(i, 7));
                    socket->flush();
                }
                socket->disconnectFromHost();
            });
        });
    }

    [[nodiscard]] QUrl url(const QString& path = {}) const
    {
        return QUrl(u"http://127.0.0.1:%1%2"_s.arg(server_.serverPort()).arg(path));
    }

private:
    QTcpServer server_;
};

QByteArray sse(const QStringList& events)
{
    QByteArray all;
    for (const auto& event : events) all += "event: x\r\ndata: " + event.toUtf8() + "\r\n\r\n";
    return all;
}

QByteArray claudeText(const QString& text, const QString& stop = u"end_turn"_s)
{
    return sse({uR"({"type":"message_start","message":{}})"_s,
                uR"({"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":"","signature":""}})"_s,
                uR"({"type":"content_block_delta","index":0,"delta":{"type":"signature_delta","signature":"SIG"}})"_s,
                uR"({"type":"content_block_stop","index":0})"_s, uR"({"type":"ping"})"_s,
                uR"({"type":"content_block_start","index":1,"content_block":{"type":"text","text":""}})"_s,
                uR"({"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"%1"}})"_s.arg(text.left(3)),
                uR"({"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"%1"}})"_s.arg(text.mid(3)),
                uR"({"type":"message_delta","delta":{"stop_reason":"%1"}})"_s.arg(stop), uR"({"type":"message_stop"})"_s});
}

QByteArray claudeTool(const QString& name, const QStringList& inputParts, const QString& stop = u"tool_use"_s)
{
    QStringList events{uR"({"type":"content_block_start","index":0,"content_block":{"type":"tool_use","id":"t1","name":"%1","input":{}}})"_s.arg(name)};
    for (auto part : inputParts)
        events << uR"({"type":"content_block_delta","index":0,"delta":{"type":"input_json_delta","partial_json":"%1"}})"_s.arg(part.replace(u'"', u"\\\""_s));
    events << uR"({"type":"message_delta","delta":{"stop_reason":"%1"}})"_s.arg(stop) << uR"({"type":"message_stop"})"_s;
    return sse(events);
}

// An assistant with everything it reports written down.
struct Bench {
    QTemporaryDir directory;
    AssistantMemory memory{directory.filePath(u"memory.json"_s)};
    QStringList done;
    Assistant assistant{memory, ToolBox({
        [this](const QString& action) { done << action; return true; },
        [this](const QString& text) { return memory.add(text); },
        [this](const QString& app) { done << app; return true; },
        [this](const QUrl& url) { done << url.toString(); return true; }})};
    QString streamed, answer, note, failure, question;
    QStringList audit;
    bool ended{false};

    Bench()
    {
        QObject::connect(&assistant, &Assistant::textArrived, [this](const QString& text) { streamed += text; });
        QObject::connect(&assistant, &Assistant::answered, [this](const QString& text, const QString& n) { answer = text; note = n; ended = true; });
        QObject::connect(&assistant, &Assistant::failed, [this](const QString& message) { failure = message; ended = true; });
        QObject::connect(&assistant, &Assistant::permissionNeeded, [this](const QString& q) { question = q; });
        QObject::connect(&assistant, &Assistant::toolHandled, [this](const QString& tool, const QString& outcome) { audit << tool + u':' + outcome; });
    }

    template <typename Condition> static bool waitFor(Condition condition)
    {
        QElapsedTimer timer;
        timer.start();
        while (!condition() && timer.elapsed() < 5000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        return condition();
    }

    void ask(const QString& text, const QList<SharedFile>& files = {})
    {
        streamed.clear(); answer.clear(); note.clear(); failure.clear(); question.clear();
        ended = false;
        assistant.ask(text, files);
    }
    bool settled() { return waitFor([this] { return ended; }); }
};

QJsonArray messages(const FakeServer& server, qsizetype i) { return server.bodies.at(i).value("messages"_L1).toArray(); }

void testClaude()
{
    FakeServer server;
    Bench bench;
    bench.assistant.use(std::make_unique<ClaudeProvider>(u"KEY"_s, u"claude-opus-5-6"_s, server.url(u"/v1/messages"_s)), false);

    server.responses = {{200, claudeText(u"Hällo there"_s)}, {200, claudeText(u"Again"_s)}};
    bench.ask(u"Hi"_s, {{u"a\"b.txt"_s, u"contents"_s}});
    assert(bench.assistant.isBusy() && bench.settled() && !bench.assistant.isBusy());
    assert(bench.answer == u"Hällo there"_s && bench.streamed == bench.answer && bench.note.isEmpty());
    assert(server.headers[0].toLower().contains("x-api-key: key"));
    assert(server.headers[0].toLower().contains("anthropic-version: 2026-10-21"));
    const auto& body = server.bodies[0];
    assert(body.value("model"_L1) == "claude-opus-5-6"_L1 && body.value("fallbacks"_L1) == "default"_L1);
    assert(!body.contains("temperature"_L1) && !body.contains("thinking"_L1));
    const auto sent = messages(server, 0)[0].toObject().value("content"_L1).toArray()[0].toObject().value("text"_L1).toString();
    assert(sent == u"<shared_file name=\"a'b.txt\">\ncontents\n</shared_file>\n\nHi"_s);
    // Tools that reach beyond him are not even offered unless allowed.
    for (const auto& tool : body.value("tools"_L1).toArray())
        assert(!tool.toObject().value("name"_L1).toString().startsWith("open_"_L1));

    // The earlier answer goes back unchanged, thinking included.
    bench.ask(u"More"_s);
    assert(bench.settled() && bench.answer == u"Again"_s);
    const auto history = messages(server, 1);
    assert(history.size() == 3 && history[0] == messages(server, 0)[0]);
    const auto thought = history[1].toObject().value("content"_L1).toArray()[0].toObject();
    assert(thought.value("type"_L1) == "thinking"_L1 && thought.value("signature"_L1) == "SIG"_L1);
    assert(server.bodies[1].value("system"_L1) == body.value("system"_L1));
}

void testProblems()
{
    FakeServer server;
    Bench bench;
    bench.assistant.use(std::make_unique<ClaudeProvider>(u"KEY"_s, u"claude-haiku-5-5"_s, server.url()), false);
    const auto asks = [&](FakeServer::Response response) {
        server.responses = {std::move(response)};
        bench.ask(u"Q"_s);
        const bool settled = bench.settled();
        assert(settled);
    };
    asks({401, R"({"type":"error","error":{"type":"authentication_error","message":"bad"}})"});
    assert(bench.failure.contains(u"API key"_s));
    assert(!server.bodies[0].contains("fallbacks"_L1));
    asks({200, claudeText(u"never shown"_s, u"refusal"_s)});
    assert(!bench.failure.isEmpty() && bench.answer.isEmpty());
    asks({200, claudeText(u"half"_s).left(200)});                                   // connection lost
    assert(!bench.failure.isEmpty());
    asks({200, sse({uR"({"type":"error","error":{"type":"overloaded_error","message":"x"}})"_s})});
    assert(bench.failure.contains(u"busy"_s));
    asks({200, claudeTool(u"companion_action"_s, {uR"({"action": "wa)"_s}, u"max_tokens"_s)});    // half an instruction
    assert(!bench.failure.isEmpty() && bench.done.isEmpty());
    asks({200, claudeTool(u"companion_action"_s, {uR"({"action": "wave)"_s})});     // broken instruction
    assert(!bench.failure.isEmpty() && bench.done.isEmpty());
    asks({302, "moved"});
    assert(!bench.failure.isEmpty());
    asks({200, claudeText(u"long"_s, u"max_tokens"_s)});
    assert(bench.answer == u"long"_s && !bench.note.isEmpty());
    // Failed questions leave no trace in the history.
    asks({200, claudeText(u"fine"_s)});
    assert(messages(server, server.bodies.size() - 1).size() == 3);

    // Stopping while waiting for an answer.
    server.responses = {{200, {}, true}, {200, claudeText(u"after"_s)}};
    bench.ask(u"Slow"_s);
    const auto before = server.bodies.size();
    const bool reached = Bench::waitFor([&] { return server.bodies.size() == before + 1; });
    assert(reached);
    bench.assistant.stop();
    assert(!bench.assistant.isBusy() && !bench.ended);
    bench.ask(u"Next"_s);
    assert(bench.settled() && bench.answer == u"after"_s);
    assert(messages(server, server.bodies.size() - 1).size() == 5);
}

void testTakeover()
{
    // Another model answers after the first one was stopped in the middle.
    FakeServer server;
    Bench bench;
    bench.assistant.use(std::make_unique<ClaudeProvider>(u"KEY"_s, u"claude-opus-5-6"_s, server.url()), false);
    server.responses = {{200, sse({
        uR"({"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":"","signature":"A"}})"_s,
        uR"({"type":"content_block_start","index":1,"content_block":{"type":"text","text":"One. "}})"_s,
        uR"({"type":"content_block_start","index":2,"content_block":{"type":"tool_use","id":"x","name":"companion_action","input":{}}})"_s,
        uR"({"type":"content_block_start","index":3,"content_block":{"type":"fallback","from":{"model":"a"},"to":{"model":"b"}}})"_s,
        uR"({"type":"content_block_start","index":4,"content_block":{"type":"text","text":"Two."}})"_s,
        uR"({"type":"message_delta","delta":{"stop_reason":"end_turn"}})"_s, uR"({"type":"message_stop"})"_s})},
        {200, claudeText(u"ok"_s)}};
    bench.ask(u"Q"_s);
    assert(bench.settled() && bench.answer == u"One. Two."_s && bench.done.isEmpty());
    bench.ask(u"Q2"_s);
    assert(bench.settled());
    QStringList types;
    for (const auto& block : messages(server, 1)[1].toObject().value("content"_L1).toArray()) types << block.toObject().value("type"_L1).toString();
    assert((types == QStringList{u"text"_s, u"fallback"_s, u"text"_s}));
}

void testTools()
{
    FakeServer server;
    Bench bench;
    bench.assistant.use(std::make_unique<ClaudeProvider>(u"KEY"_s, u"claude-opus-5-6"_s, server.url()), true);

    // Harmless: runs without asking.
    server.responses = {{200, claudeTool(u"companion_action"_s, {uR"({"act)"_s, uR"(ion": "wave"})"_s})}, {200, claudeText(u"Waved"_s)}};
    bench.ask(u"Wave"_s);
    assert(bench.settled() && bench.answer == u"Waved"_s && bench.question.isEmpty());
    assert(bench.done == QStringList{u"wave"_s});
    auto result = messages(server, 1).last().toObject().value("content"_L1).toArray()[0].toObject();
    assert(result.value("tool_use_id"_L1) == "t1"_L1 && !result.value("is_error"_L1).toBool());

    // With an effect: nothing happens before the yes, and nothing after a no.
    server.responses = {{200, claudeTool(u"open_website"_s, {uR"({"url": "https://example.com/a"})"_s})}, {200, claudeText(u"Okay"_s)}};
    bench.ask(u"Open it"_s);
    const bool asked = Bench::waitFor([&] { return !bench.question.isEmpty(); });
    assert(asked);
    assert(bench.question.contains(u"https://example.com/a"_s) && bench.done.size() == 1);
    bench.assistant.answerPermission(false);
    assert(bench.settled() && bench.done.size() == 1);
    result = messages(server, server.bodies.size() - 1).last().toObject().value("content"_L1).toArray()[0].toObject();
    assert(result.value("is_error"_L1).toBool());

    server.responses = {{200, claudeTool(u"remember"_s, {uR"({"fact": "Likes   tea"})"_s})}, {200, claudeText(u"Noted"_s)}};
    bench.ask(u"Remember I like tea"_s);
    const bool askedAgain = Bench::waitFor([&] { return !bench.question.isEmpty(); });
    assert(askedAgain && bench.memory.entries().isEmpty());
    bench.assistant.answerPermission(true);
    assert(bench.settled() && bench.memory.entries().size() == 1 && bench.memory.entries()[0].text == u"Likes tea"_s);

    // Not on the list: refused without asking.
    server.responses = {{200, claudeTool(u"run_shell"_s, {uR"({"command": "del *"})"_s})}, {200, claudeText(u"Sorry"_s)}};
    bench.ask(u"Delete all"_s);
    assert(bench.settled() && bench.question.isEmpty());
    assert((bench.audit == QStringList{u"companion_action:done"_s, u"open_website:declined"_s, u"remember:allowed"_s, u"unknown:rejected"_s}));

    // Never ends up in a loop.
    server.responses.clear();
    for (int i = 0; i < 6; ++i) server.responses << FakeServer::Response{200, claudeTool(u"current_time"_s, {})};
    bench.ask(u"Loop"_s);
    assert(bench.settled() && !bench.failure.isEmpty() && server.responses.isEmpty());

    // What he remembers reaches the next conversation, not the running one.
    assert(!server.bodies.last().value("system"_L1).toString().contains(u"Likes tea"_s));
    bench.assistant.startOver();
    server.responses = {{200, claudeText(u"Tea?"_s)}};
    bench.ask(u"Hello"_s);
    assert(bench.settled() && server.bodies.last().value("system"_L1).toString().contains(u"Likes tea"_s));
    assert(messages(server, server.bodies.size() - 1).size() == 1);
}

void testToolChecks()
{
    const auto problem = [](const QString& name, const QJsonObject& arguments, bool mayAct = true) {
        return ToolBox::problem({u"id"_s, name, arguments}, mayAct);
    };
    const auto web = [&](const QString& url) { return problem(u"open_website"_s, {{"url"_L1, url}}); };
    assert(web(u"https://example.com/x?y=1"_s).isEmpty());
    for (const auto& bad : {u"http://example.com"_s, u"file:///C:/Windows"_s, u"https://user:pw@example.com"_s, u"https://localhost"_s,
                            u"javascript:alert(1)"_s, u"ms-settings:"_s, u"example.com"_s, u""_s, u"https://example.com/"_s + QString(600, u'a')})
        assert(!web(bad).isEmpty());
    assert(!problem(u"open_website"_s, {{"url"_L1, u"https://example.com"_s}}, false).isEmpty());
    assert(problem(u"open_app"_s, {{"app"_L1, u"notepad"_s}}).isEmpty());
    assert(!problem(u"open_app"_s, {{"app"_L1, u"cmd"_s}}).isEmpty());
    assert(!problem(u"open_app"_s, {{"app"_L1, u"notepad"_s}, {"args"_L1, u"x"_s}}).isEmpty());
    assert(!problem(u"open_app"_s, {{"app"_L1, 5}}).isEmpty());
    assert(!problem(u"remember"_s, {{"fact"_L1, QString(301, u'a')}}).isEmpty());
    // Look-alike letters show up in the question.
    assert(ToolBox::question({u"id"_s, u"open_website"_s, {{"url"_L1, u"https://ex\u0430mple.com"_s}}}).contains(u"xn--"_s));
}

void testLocal()
{
    FakeServer server;
    Bench bench;
    bench.assistant.use(std::make_unique<LocalProvider>(server.url(), u"small"_s), false);
    server.responses = {
        {200, sse({uR"({"choices":[{"delta":{"role":"assistant","content":""}}]})"_s,
                   uR"({"choices":[{"delta":{"tool_calls":[{"index":0,"id":"c1","function":{"name":"companion_action","arguments":"{\"action\":"}}]}}]})"_s,
                   uR"({"choices":[{"delta":{"tool_calls":[{"index":0,"function":{"arguments":"\"read\"}"}}]}}]})"_s,
                   uR"({"choices":[{"delta":{},"finish_reason":"tool_calls"}]})"_s, u"[DONE]"_s})},
        {200, sse({uR"({"choices":[{"delta":{"content":"Read"}}]})"_s, uR"({"choices":[{"delta":{"content":"ing"}}]})"_s,
                   uR"({"choices":[{"delta":{},"finish_reason":"stop"}]})"_s, uR"({"choices":[],"usage":{}})"_s, u"[DONE]"_s})}};
    bench.ask(u"Read something"_s);
    assert(bench.settled() && bench.answer == u"Reading"_s && bench.done == QStringList{u"read"_s});
    assert(server.headers[0].startsWith("POST /v1/chat/completions "));
    const auto history = messages(server, 1);
    assert(history.size() == 4 && history[0].toObject().value("role"_L1) == "system"_L1);
    assert(history[3].toObject().value("role"_L1) == "tool"_L1 && history[3].toObject().value("tool_call_id"_L1) == "c1"_L1);
    server.responses = {{404, R"({"error":{"message":"model not found"}})"}};
    bench.ask(u"Q"_s);
    assert(bench.settled() && bench.failure.contains(u"small"_s));

    bench.assistant.use(std::make_unique<LocalProvider>(QUrl(u"http://127.0.0.1:1"_s), u"small"_s), false);
    bench.ask(u"Q"_s);
    assert(bench.settled() && bench.failure.contains(u"Ollama"_s));

    for (const auto& good : {u"http://localhost:11434"_s, u"http://127.0.0.1:1234/v1"_s, u"http://[::1]:11434"_s})
        assert(LocalProvider::isAcceptable(QUrl(good)));
    for (const auto& bad : {u"http://192.168.0.5:11434"_s, u"https://example.com"_s, u"http://localhost.example.com"_s, u"file:///x"_s, u""_s})
        assert(!LocalProvider::isAcceptable(QUrl(bad)));
}

void testOpenAiCompatible()
{
    for (const auto& good : {u"https://api.openai.com/v1"_s,
                             u"https://generativelanguage.googleapis.com/v1beta/openai"_s,
                             u"https://integrate.api.nvidia.com/v1"_s,
                             u"https://api.deepseek.com/v1"_s,
                             u"https://openrouter.ai/api/v1"_s})
        assert(OpenAiProvider::isAcceptable(QUrl(good)));
    for (const auto& bad : {u"http://api.openai.com/v1"_s,
                            u"https://user:pass@api.openai.com/v1"_s,
                            u"ftp://api.openai.com/v1"_s,
                            u""_s})
        assert(!OpenAiProvider::isAcceptable(QUrl(bad)));

    FakeServer server;
    Bench bench;
    // Endpoint path handling: /v1, /v1beta/openai/, and already ending in /chat/completions.
    bench.assistant.use(std::make_unique<OpenAiProvider>(
        u"NVIDIA NIM"_s, server.url(u"/v1"_s), u"KEY"_s, u"nvidia/nemotron-3.5-bolt-e4b"_s), false);
    server.responses = {
        {200, sse({uR"({"choices":[{"delta":{"reasoning_content":"hmm"}}]})"_s,
                   uR"({"choices":[{"delta":{"content":"Hel"}}]})"_s,
                   uR"({"choices":[],"usage":{"total_tokens":3}})"_s,
                   uR"({"choices":[{"delta":{"content":"lo"},"finish_reason":"stop"}]})"_s,
                   u"[DONE]"_s})}};
    bench.ask(u"Hi"_s);
    assert(bench.settled() && bench.answer == u"Hello"_s && bench.streamed == u"Hello"_s);
    assert(server.headers[0].startsWith("POST /v1/chat/completions "));
    assert(server.headers[0].toLower().contains("authorization: bearer key"));
    assert(server.headers[0].toLower().contains("accept: text/event-stream"));

    // Gemini-style base path with trailing slash and tool call without `index`.
    bench.assistant.use(std::make_unique<OpenAiProvider>(
        u"Google Gemini"_s, server.url(u"/v1beta/openai/"_s), u"GKEY"_s, u"gemini-3.6-flash"_s), false);
    server.responses = {
        {200, sse({uR"({"choices":[{"delta":{"tool_calls":[{"id":"g1","function":{"name":"companion_action","arguments":"{\"action\":"}}]}}]})"_s,
                   uR"({"choices":[{"delta":{"tool_calls":[{"function":{"arguments":"\"wave\"}"}}]},"finish_reason":"tool_calls"}]})"_s,
                   u"[DONE]"_s})},
        {200, sse({uR"({"choices":[{"delta":{"content":"Waving!"}}]})"_s, u"[DONE]"_s})}};
    bench.ask(u"Wave"_s);
    assert(bench.settled() && bench.answer == u"Waving!"_s && bench.done == QStringList{u"wave"_s});
    assert(server.headers[1].startsWith("POST /v1beta/openai/chat/completions "));
    const auto assistantTurn = messages(server, 2)[2].toObject();
    assert(assistantTurn.value("content"_L1).isNull());
    assert(messages(server, 2)[3].toObject().value("tool_call_id"_L1) == "g1"_L1);

    // Already ends with /chat/completions, refusal via content_filter, and HTTP errors.
    bench.assistant.use(std::make_unique<OpenAiProvider>(
        u"DeepSeek"_s, server.url(u"/custom/chat/completions"_s), u"DKEY"_s, u"deepseek-flash"_s), false);
    server.responses = {{200, sse({uR"({"choices":[{"delta":{},"finish_reason":"content_filter"}]})"_s, u"[DONE]"_s})}};
    bench.ask(u"No"_s);
    assert(bench.settled() && !bench.failure.isEmpty());
    assert(server.headers[3].startsWith("POST /custom/chat/completions "));

    server.responses = {{401, R"({"error":{"message":"bad key"}})"}};
    bench.ask(u"Auth"_s);
    assert(bench.settled() && bench.failure.contains(u"DeepSeek"_s) && bench.failure.contains(u"API key"_s));

    // Gemini array-wrapped error body and NVIDIA detail error body.
    server.responses = {{404, R"([{"error":{"message":"model missing"}}])"}};
    bench.ask(u"Missing"_s);
    assert(bench.settled() && bench.failure.contains(u"deepseek-flash"_s) && bench.failure.contains(u"model missing"_s));

    server.responses = {{429, R"({"detail":"rate limited"})"}};
    bench.ask(u"Limit"_s);
    assert(bench.settled() && bench.failure.contains(u"DeepSeek"_s) && bench.failure.contains(u"rate limited"_s));

    // Connection failure surfaces the real Qt error instead of a generic offline message.
    bench.assistant.use(std::make_unique<OpenAiProvider>(
        u"NVIDIA NIM"_s, QUrl(u"http://127.0.0.1:1/v1"_s), u"KEY"_s, u"nvidia/nemotron-3.5-bolt-e4b"_s), false);
    bench.ask(u"Fail"_s);
    assert(bench.settled() && !bench.failure.isEmpty()
           && bench.failure.contains(u"NVIDIA NIM"_s)
           && !bench.failure.contains(u"internet connection"_s));
}

void testMemory()
{
    QTemporaryDir directory;
    const auto path = directory.filePath(u"deeper/memory.json"_s);
    {
        AssistantMemory memory(path);
        assert(memory.add(u"One"_s) && memory.add(u"Two"_s) && memory.add(u"one"_s));
        assert(!memory.add(u"   "_s) && !memory.add(QString(301, u'x')));
        assert(memory.entries().size() == 2);
    }
    AssistantMemory memory(path);
    assert(memory.entries().size() == 2 && memory.entries()[1].text == u"Two"_s && memory.entries()[0].createdAt.isValid());
    assert(memory.remove(memory.entries()[0].id) && AssistantMemory(path).entries().size() == 1);
    assert(memory.clear() && AssistantMemory(path).entries().isEmpty());
    QFile file(path);
    const bool opened = file.open(QIODevice::WriteOnly);
    assert(opened);
    file.write("not json");
    file.close();
    assert(AssistantMemory(path).entries().isEmpty() && QFile::exists(path + u".unreadable"_s));
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
#ifdef _MSC_VER
    // Report a failed check on the console instead of in a window.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _set_error_mode(_OUT_TO_STDERR);
#endif
    const auto run = [](const char* name, void (*test)()) {
        std::cout << name << std::endl;
        test();
    };
    run("memory", testMemory);
    run("tool checks", testToolChecks);
    run("Claude", testClaude);
    run("problems", testProblems);
    run("takeover", testTakeover);
    run("tools", testTools);
    run("local", testLocal);
    run("OpenAI-compatible", testOpenAiCompatible);
    std::cout << "AssistantTests passed\n";
    return 0;
}
