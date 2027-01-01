#pragma once

#include "app/AssistantSettings.h"
#include "app/VoiceInput.h"
#include "assistant/Assistant.h"
#include "platform/GlobalShortcut.h"
#include "platform/Speaker.h"

#include <QNetworkAccessManager>
#include <QPointer>

#include <memory>

class AssistantSettingsDialog;
class ChatWindow;
class CompanionController;
class QNetworkReply;

// Connects the optional assistant with the robot, the chat window and Windows.
// While it is switched off nothing here runs, listens or connects.
class AssistantController final : public QObject {
    Q_OBJECT

public:
    explicit AssistantController(CompanionController* companion, QObject* parent = nullptr);
    ~AssistantController() override;

    [[nodiscard]] const AssistantSettings& settings() const noexcept { return settings_; }
    void setSettings(const AssistantSettings& settings);
    [[nodiscard]] static bool hasKey(AssistantSettings::Provider provider);
    // Empty removes the key.
    [[nodiscard]] bool setKey(AssistantSettings::Provider provider, const QString& key);
    [[nodiscard]] bool isShortcutTaken() const noexcept { return shortcutTaken_; }
    [[nodiscard]] assistant::AssistantMemory& memory() noexcept { return memory_; }
    // Forgetting also ends a conversation that still contains it.
    void memoryEdited();
    [[nodiscard]] VoiceInput& voice() noexcept { return voice_; }
    [[nodiscard]] int privacyLevel() const;

    // Opens the chat, or the settings while there is nobody to talk to.
    void openChat();
    void openSettings();

    // Fetches available model IDs on demand from the provider's /models endpoint.
    void fetchModels(AssistantSettings::Provider provider, const QUrl& address);

signals:
    void settingsChanged();
    void modelsFetched(AssistantSettings::Provider provider, const QStringList& models, const QString& error);
    // For the local log. Never contains what was said.
    void toolHandled(const QString& tool, const QString& outcome);
    void questionAsked(const QString& provider);

private:
    void apply();
    void createChat();
    void placeChat();
    [[nodiscard]] assistant::ToolBox::Host toolHost();

    CompanionController* companion_;
    AssistantSettings settings_;
    assistant::AssistantMemory memory_;
    assistant::Assistant assistant_;
    VoiceInput voice_;
    Speaker speaker_;
    GlobalShortcut shortcut_;
    bool shortcutTaken_{false};
    std::unique_ptr<ChatWindow> chat_;
    std::unique_ptr<AssistantSettingsDialog> dialog_;
    QNetworkAccessManager modelNetwork_;
    QPointer<QNetworkReply> modelReply_;
};
