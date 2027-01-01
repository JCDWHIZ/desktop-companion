#include "app/AssistantSettings.h"

#include <QSettings>

#include <algorithm>

using namespace Qt::StringLiterals;

AssistantSettings AssistantSettings::load()
{
    const QSettings settings;
    AssistantSettings s;
    s.provider = static_cast<Provider>(std::clamp(settings.value("assistant/provider"_L1, 0).toInt(), 0, 7));
    s.claudeModel = settings.value("assistant/claudeModel"_L1, s.claudeModel).toString();
    s.openaiModel = settings.value("assistant/openaiModel"_L1, s.openaiModel).toString();
    s.geminiModel = settings.value("assistant/geminiModel"_L1, s.geminiModel).toString();
    s.nvidiaModel = settings.value("assistant/nvidiaModel"_L1, s.nvidiaModel).toString();
    s.deepseekModel = settings.value("assistant/deepseekModel"_L1, s.deepseekModel).toString();
    s.customAddress = settings.value("assistant/customAddress"_L1, s.customAddress).toUrl();
    s.customModel = settings.value("assistant/customModel"_L1).toString();
    s.localAddress = settings.value("assistant/localAddress"_L1, s.localAddress).toUrl();
    s.localModel = settings.value("assistant/localModel"_L1).toString();
    s.mayAct = settings.value("assistant/mayAct"_L1, s.mayAct).toBool();
    s.shortcut = settings.value("assistant/shortcut"_L1, s.shortcut).toBool();
    s.readAloud = settings.value("assistant/readAloud"_L1, s.readAloud).toBool();
    s.detectLanguage = settings.value("assistant/detectLanguage"_L1, s.detectLanguage).toBool();
    return s;
}

void AssistantSettings::save() const
{
    QSettings settings;
    settings.setValue("assistant/provider"_L1, static_cast<int>(provider));
    settings.setValue("assistant/claudeModel"_L1, claudeModel);
    settings.setValue("assistant/openaiModel"_L1, openaiModel);
    settings.setValue("assistant/geminiModel"_L1, geminiModel);
    settings.setValue("assistant/nvidiaModel"_L1, nvidiaModel);
    settings.setValue("assistant/deepseekModel"_L1, deepseekModel);
    settings.setValue("assistant/customAddress"_L1, customAddress);
    settings.setValue("assistant/customModel"_L1, customModel);
    settings.setValue("assistant/localAddress"_L1, localAddress);
    settings.setValue("assistant/localModel"_L1, localModel);
    settings.setValue("assistant/mayAct"_L1, mayAct);
    settings.setValue("assistant/shortcut"_L1, shortcut);
    settings.setValue("assistant/readAloud"_L1, readAloud);
    settings.setValue("assistant/detectLanguage"_L1, detectLanguage);
}

bool AssistantSettings::isCloud(Provider p) noexcept
{
    return p != Provider::Off && p != Provider::Local;
}

QString AssistantSettings::secretName(Provider p)
{
    switch (p) {
    case Provider::Claude: return u"anthropic"_s;
    case Provider::OpenAI: return u"openai"_s;
    case Provider::Gemini: return u"gemini"_s;
    case Provider::Nvidia: return u"nvidia"_s;
    case Provider::DeepSeek: return u"deepseek"_s;
    case Provider::Custom: return u"custom"_s;
    case Provider::Off:
    case Provider::Local: break;
    }
    return {};
}

QString AssistantSettings::logName(Provider p)
{
    switch (p) {
    case Provider::Off: return u"off"_s;
    case Provider::Claude: return u"claude"_s;
    case Provider::Local: return u"local"_s;
    case Provider::OpenAI: return u"openai"_s;
    case Provider::Gemini: return u"gemini"_s;
    case Provider::Nvidia: return u"nvidia"_s;
    case Provider::DeepSeek: return u"deepseek"_s;
    case Provider::Custom: return u"custom"_s;
    }
    return u"off"_s;
}

QString AssistantSettings::activeCloudModel() const
{
    switch (provider) {
    case Provider::Claude: return claudeModel;
    case Provider::OpenAI: return openaiModel;
    case Provider::Gemini: return geminiModel;
    case Provider::Nvidia: return nvidiaModel;
    case Provider::DeepSeek: return deepseekModel;
    case Provider::Custom: return customModel;
    case Provider::Off:
    case Provider::Local: break;
    }
    return {};
}

void AssistantSettings::setActiveCloudModel(const QString& model)
{
    switch (provider) {
    case Provider::Claude: claudeModel = model; break;
    case Provider::OpenAI: openaiModel = model; break;
    case Provider::Gemini: geminiModel = model; break;
    case Provider::Nvidia: nvidiaModel = model; break;
    case Provider::DeepSeek: deepseekModel = model; break;
    case Provider::Custom: customModel = model; break;
    case Provider::Off:
    case Provider::Local: break;
    }
}
