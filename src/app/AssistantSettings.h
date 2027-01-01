#pragma once

#include <QString>
#include <QUrl>

// Choices about the optional assistant. API keys are not among them; they live
// in the Windows Credential Manager.
struct AssistantSettings {
    enum class Provider { Off = 0, Claude = 1, Local = 2, OpenAI = 3, Gemini = 4, Nvidia = 5, DeepSeek = 6, Custom = 7 };

    Provider provider{Provider::Off};
    QString claudeModel{QStringLiteral("claude-opus-5-6")};
    QString openaiModel{QStringLiteral("gpt-4.1-mini")};
    QString geminiModel{QStringLiteral("gemini-2.5-flash")};
    QString nvidiaModel{QStringLiteral("nvidia/llama-3.3-nemotron-super-49b-v1")};
    QString deepseekModel{QStringLiteral("deepseek-chat")};
    QUrl customAddress{QStringLiteral("https://openrouter.ai/api/v1")};
    QString customModel;
    QUrl localAddress{QStringLiteral("http://localhost:11434")};
    QString localModel;
    bool mayAct{false};             // privacy level 3
    bool shortcut{true};
    bool readAloud{false};
    bool detectLanguage{false};     // of speech; otherwise the language of Windows

    [[nodiscard]] static AssistantSettings load();
    void save() const;

    [[nodiscard]] static bool isCloud(Provider p) noexcept;
    [[nodiscard]] static QString secretName(Provider p);
    [[nodiscard]] static QString logName(Provider p);

    [[nodiscard]] QString activeCloudModel() const;
    void setActiveCloudModel(const QString& model);

    [[nodiscard]] int privacyLevel() const noexcept { return provider == Provider::Off ? 0 : mayAct ? 3 : 2; }

    friend bool operator==(const AssistantSettings&, const AssistantSettings&) = default;
};
