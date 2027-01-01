#include "app/AssistantController.h"

#include "app/AssistantSettingsDialog.h"
#include "app/ChatWindow.h"
#include "app/CompanionController.h"
#include "assistant/ClaudeProvider.h"
#include "assistant/LocalProvider.h"
#include "assistant/OpenAiProvider.h"
#include "platform/SecretStore.h"

#include <QDesktopServices>
#include <QGuiApplication>
#include <QHash>
#include <QProcess>
#include <QScreen>

using namespace Qt::StringLiterals;
using Provider = AssistantSettings::Provider;

namespace {
bool openApp(const QString& app)
{
    if (app == "windows_settings"_L1) return QDesktopServices::openUrl(QUrl(u"ms-settings:"_s));
    // Complete paths, so that no other program of that name is started.
    const auto windows = qEnvironmentVariable("SystemRoot", u"C:\\Windows"_s);
    static const QHash<QString, QString> programs{
        {u"notepad"_s, u"\\System32\\notepad.exe"_s}, {u"calculator"_s, u"\\System32\\calc.exe"_s},
        {u"paint"_s, u"\\System32\\mspaint.exe"_s}, {u"file_explorer"_s, u"\\explorer.exe"_s}};
    const auto program = programs.value(app);
    return !program.isEmpty() && QProcess::startDetached(windows + program, {});
}
} // namespace

AssistantController::AssistantController(CompanionController* companion, QObject* parent)
    : QObject(parent), companion_(companion), settings_(AssistantSettings::load()),
      assistant_(memory_, assistant::ToolBox(toolHost()))
{
    connect(&shortcut_, &GlobalShortcut::pressed, this, [this] {
        if (chat_ && chat_->isActiveWindow()) chat_->hide();
        else openChat();
    });
    connect(companion_, &CompanionController::chatRequested, this, [this] {
        if (assistant_.isReady()) openChat();
    });
    connect(&assistant_, &assistant::Assistant::toolHandled, this, &AssistantController::toolHandled);
    apply();
}

AssistantController::~AssistantController() = default;

assistant::ToolBox::Host AssistantController::toolHost()
{
    return {
        [this](const QString& action) {
            using Command = BehaviorEngine::Command;
            static const QHash<QString, Command> commands{
                {u"wave"_s, Command::Wave}, {u"read"_s, Command::Read}, {u"relax"_s, Command::Relax},
                {u"check_time"_s, Command::CheckWatch}, {u"sleep"_s, Command::Sleep}};
            const auto command = commands.constFind(action);
            if (command == commands.cend()) return false;
            companion_->request(*command, action);
            return true;
        },
        [this](const QString& text) { return memory_.add(text); },
        openApp,
        [](const QUrl& url) { return QDesktopServices::openUrl(url); },
    };
}

bool AssistantController::hasKey(AssistantSettings::Provider provider)
{
    const auto name = AssistantSettings::secretName(provider);
    return !name.isEmpty() && !SecretStore::read(name).isEmpty();
}

bool AssistantController::setKey(AssistantSettings::Provider provider, const QString& key)
{
    const auto name = AssistantSettings::secretName(provider);
    if (name.isEmpty() || !SecretStore::write(name, key.trimmed())) return false;
    apply();
    emit settingsChanged();
    return true;
}

void AssistantController::setSettings(const AssistantSettings& settings)
{
    if (settings == settings_) return;
    const auto before = std::exchange(settings_, settings);
    settings_.save();
    // Voice and shortcut can change in the middle of a conversation.
    auto same = before;
    same.shortcut = settings_.shortcut;
    same.readAloud = settings_.readAloud;
    same.detectLanguage = settings_.detectLanguage;
    if (same == settings_) shortcutTaken_ = !shortcut_.setEnabled(assistant_.isReady() && settings_.shortcut);
    else apply();
    if (!settings_.readAloud) speaker_.stop();
    emit settingsChanged();
}

void AssistantController::apply()
{
    std::unique_ptr<assistant::AssistantProvider> provider;
    const auto p = settings_.provider;
    if (AssistantSettings::isCloud(p)) {
        const auto key = SecretStore::read(AssistantSettings::secretName(p));
        const auto model = settings_.activeCloudModel();
        if (!key.isEmpty() && !model.isEmpty()) {
            switch (p) {
            case Provider::Claude:
                provider = std::make_unique<assistant::ClaudeProvider>(key, model);
                break;
            case Provider::OpenAI:
                provider = std::make_unique<assistant::OpenAiProvider>(
                    tr("OpenAI"), QUrl(u"https://api.openai.com/v1"_s), key, model);
                break;
            case Provider::Gemini:
                provider = std::make_unique<assistant::OpenAiProvider>(
                    tr("Google Gemini"), QUrl(u"https://generativelanguage.googleapis.com/v1beta/openai"_s), key, model);
                break;
            case Provider::Nvidia:
                provider = std::make_unique<assistant::OpenAiProvider>(
                    tr("NVIDIA NIM"), QUrl(u"https://integrate.api.nvidia.com/v1"_s), key, model);
                break;
            case Provider::DeepSeek:
                provider = std::make_unique<assistant::OpenAiProvider>(
                    tr("DeepSeek"), QUrl(u"https://api.deepseek.com/v1"_s), key, model);
                break;
            case Provider::Custom:
                if (assistant::OpenAiProvider::isAcceptable(settings_.customAddress))
                    provider = std::make_unique<assistant::OpenAiProvider>(
                        settings_.customAddress.host(), settings_.customAddress, key, model);
                break;
            case Provider::Off:
            case Provider::Local:
                break;
            }
        }
    } else if (p == Provider::Local) {
        if (!settings_.localModel.isEmpty() && assistant::LocalProvider::isAcceptable(settings_.localAddress))
            provider = std::make_unique<assistant::LocalProvider>(settings_.localAddress, settings_.localModel);
    }
    assistant_.use(std::move(provider), settings_.mayAct);
    shortcutTaken_ = !shortcut_.setEnabled(assistant_.isReady() && settings_.shortcut);
    if (!chat_) return;
    chat_->clear();
    chat_->setDestination(assistant_.destination());
    if (!assistant_.isReady()) chat_->hide();
}

void AssistantController::memoryEdited()
{
    assistant_.startOver();
    if (chat_) chat_->clear();
}

int AssistantController::privacyLevel() const
{
    return std::max(settings_.privacyLevel(), companion_->preferences().privacyLevel());
}

void AssistantController::createChat()
{
    chat_ = std::make_unique<ChatWindow>();
    chat_->setDestination(assistant_.destination());
    auto* chat = chat_.get();
    connect(chat, &ChatWindow::asked, this, [this](const QString& text, const QList<assistant::SharedFile>& files) {
        speaker_.stop();
        emit questionAsked(AssistantSettings::logName(settings_.provider));
        assistant_.ask(text, files);
    });
    connect(chat, &ChatWindow::stopRequested, this, [this] {
        assistant_.stop();
        chat_->addNote(tr("(stopped)"));
        chat_->restoreQuestion();
    });
    connect(chat, &ChatWindow::permissionAnswered, &assistant_, &assistant::Assistant::answerPermission);
    connect(chat, &ChatWindow::startOverRequested, this, [this] {
        speaker_.stop();
        voice_.cancel();
        assistant_.startOver();
        chat_->setRecognizing(false);
        chat_->clear();
    });
    connect(chat, &ChatWindow::settingsRequested, this, &AssistantController::openSettings);
    connect(chat, &ChatWindow::hidden, this, [this] {
        // A closed window neither listens nor talks.
        speaker_.stop();
        voice_.cancel();
        chat_->setRecognizing(false);
    });
    connect(chat, &ChatWindow::talkToggled, this, [this] {
        speaker_.stop();
        if (voice_.isListening()) {
            chat_->setRecognizing(true);
            voice_.finish(settings_.detectLanguage);
        } else if (VoiceInput::hasModel()) {
            voice_.listen();
        } else {
            openSettings();
        }
    });

    connect(&assistant_, &assistant::Assistant::busyChanged, chat, &ChatWindow::setBusy);
    connect(&assistant_, &assistant::Assistant::textArrived, chat, &ChatWindow::addAnswerText);
    connect(&assistant_, &assistant::Assistant::permissionNeeded, chat, &ChatWindow::askPermission);
    connect(&assistant_, &assistant::Assistant::answered, chat, [this](const QString& text, const QString& note) {
        chat_->endAnswer();
        if (!note.isEmpty()) chat_->addNote(note);
        if (settings_.readAloud && chat_->isVisible()) speaker_.say(text);
    });
    connect(&assistant_, &assistant::Assistant::failed, chat, [this](const QString& message) {
        chat_->addNote(message);
        chat_->restoreQuestion();
    });

    connect(&voice_, &VoiceInput::listeningChanged, chat, &ChatWindow::setListening);
    connect(&voice_, &VoiceInput::timeIsUp, chat, [this] {
        chat_->setRecognizing(true);
        voice_.finish(settings_.detectLanguage);
    });
    connect(&voice_, &VoiceInput::recognized, chat, [this](const QString& text) {
        chat_->setRecognizing(false);
        chat_->addToInput(text);
    });
    connect(&voice_, &VoiceInput::failed, chat, [this](const QString& message) {
        chat_->setRecognizing(false);
        chat_->addNote(message);
    });
}

void AssistantController::placeChat()
{
    // Above him, so that he looks part of the conversation.
    const auto robot = companion_->windowGeometry();
    const auto* screen = QGuiApplication::screenAt(robot.center());
    if (!screen) screen = QGuiApplication::primaryScreen();
    const auto room = screen->availableGeometry().adjusted(8, 40, -8, -8);
    QRect place(QPoint(), chat_->size());
    // Next to him if there is not enough height for both.
    const int head = robot.bottom() - companion_->preferences().windowHeight() * 3 / 5;
    place.moveBottomRight({robot.right(), head});
    if (place.top() < room.top()) {
        place.moveBottom(room.bottom());
        place.moveRight(robot.left() - 8);
        if (place.left() < room.left()) place.moveLeft(robot.right() + 8);
    }
    place.moveLeft(std::clamp(place.left(), room.left(), std::max(room.left(), room.right() - place.width())));
    place.moveTop(std::clamp(place.top(), room.top(), std::max(room.top(), room.bottom() - place.height())));
    chat_->move(place.topLeft());
}

void AssistantController::openChat()
{
    if (!assistant_.isReady()) {
        openSettings();
        return;
    }
    if (!chat_) createChat();
    if (!chat_->isVisible()) {
        placeChat();
        companion_->request(BehaviorEngine::Command::Wave, u"wave"_s);
    }
    chat_->setVoiceAvailable(VoiceInput::isSupported());
    chat_->present();
}

void AssistantController::openSettings()
{
    if (!dialog_) dialog_ = std::make_unique<AssistantSettingsDialog>(this);
    dialog_->refresh();
    dialog_->show();
    dialog_->raise();
    dialog_->activateWindow();
}
