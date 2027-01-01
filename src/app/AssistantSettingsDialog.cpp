#include "app/AssistantSettingsDialog.h"

#include "app/AssistantController.h"
#include "app/Theme.h"
#include "assistant/LocalProvider.h"
#include "assistant/OpenAiProvider.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using Provider = AssistantSettings::Provider;

AssistantSettingsDialog::AssistantSettingsDialog(AssistantController* controller, QWidget* parent)
    : QDialog(parent), controller_(controller)
{
    setWindowTitle(tr("Assistant settings"));
    Theme::styleWindow(this);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 14);
    root->setSpacing(12);

    root->addWidget(Theme::makeHeader(tr("Assistant"), tr("Optional AI chat, voice, and permissions")));

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QWidget;
    auto* page = new QVBoxLayout(content);
    page->setContentsMargins(0, 0, 4, 0);
    page->setSpacing(12);

    // Provider selection card.
    QVBoxLayout* providerLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("Provider"), &providerLayout));
    auto* choice = new QFormLayout;
    choice->setSpacing(10);
    provider_ = new QComboBox;
    provider_->addItem(tr("Nobody (assistant is off)"), static_cast<int>(Provider::Off));
    provider_->addItem(tr("OpenAI (ChatGPT), over the internet"), static_cast<int>(Provider::OpenAI));
    provider_->addItem(tr("Google Gemini, over the internet"), static_cast<int>(Provider::Gemini));
    provider_->addItem(tr("NVIDIA NIM (Nemotron & more), over the internet"), static_cast<int>(Provider::Nvidia));
    provider_->addItem(tr("DeepSeek, over the internet"), static_cast<int>(Provider::DeepSeek));
    provider_->addItem(tr("Claude (Anthropic), over the internet"), static_cast<int>(Provider::Claude));
    provider_->addItem(tr("Other online service (OpenAI-compatible)"), static_cast<int>(Provider::Custom));
    provider_->addItem(tr("A model on this computer (Ollama / LM Studio)"), static_cast<int>(Provider::Local));
    choice->addRow(tr("&Answers come from"), provider_);
    providerLayout->addLayout(choice);
    explanation_ = new QLabel;
    explanation_->setWordWrap(true);
    Theme::setRole(explanation_, "muted");
    providerLayout->addWidget(explanation_);

    // Cloud connection card.
    QVBoxLayout* cloudLayout = nullptr;
    cloud_ = Theme::makeCard(tr("Connection"), &cloudLayout, &cloudTitle_);
    auto* cloudForm = new QFormLayout;
    cloudForm->setSpacing(10);
    cloudAddressLabel_ = new QLabel(tr("Base &URL"));
    cloudAddress_ = new QLineEdit;
    cloudAddress_->setPlaceholderText(u"https://openrouter.ai/api/v1"_s);
    cloudAddressLabel_->setBuddy(cloudAddress_);
    cloudForm->addRow(cloudAddressLabel_, cloudAddress_);

    auto* keyRow = new QHBoxLayout;
    keyRow->setSpacing(6);
    key_ = new QLineEdit;
    key_->setEchoMode(QLineEdit::Password);
    keyRow->addWidget(key_, 1);
    removeKey_ = new QPushButton(tr("Remove"));
    removeKey_->setAutoDefault(false);
    Theme::setAccent(removeKey_, "ghost");
    keyRow->addWidget(removeKey_);
    auto* keyLabel = new QLabel(tr("API &key"));
    keyLabel->setBuddy(key_);
    cloudForm->addRow(keyLabel, keyRow);

    keyHelp_ = new QLabel;
    keyHelp_->setWordWrap(true);
    keyHelp_->setOpenExternalLinks(true);
    Theme::setRole(keyHelp_, "muted");
    cloudForm->addRow(keyHelp_);

    auto* modelRow = new QHBoxLayout;
    modelRow->setSpacing(6);
    model_ = new QComboBox;
    model_->setEditable(true);
    model_->setInsertPolicy(QComboBox::NoInsert);
    modelRow->addWidget(model_, 1);
    refreshModels_ = new QPushButton(tr("Refresh"));
    refreshModels_->setToolTip(tr("Fetch the live list of available model IDs from this provider"));
    refreshModels_->setAutoDefault(false);
    modelRow->addWidget(refreshModels_);
    cloudForm->addRow(tr("&Model"), modelRow);

    modelHint_ = new QLabel(tr("Pick a preset, type any model ID, or click Refresh to load the live catalog."));
    modelHint_->setWordWrap(true);
    Theme::setRole(modelHint_, "muted");
    cloudForm->addRow(modelHint_);
    cloudLayout->addLayout(cloudForm);
    page->addWidget(cloud_);

    // Local model card.
    QVBoxLayout* localLayout = nullptr;
    local_ = Theme::makeCard(tr("Model on this computer"), &localLayout);
    auto* localForm = new QFormLayout;
    localForm->setSpacing(10);
    address_ = new QLineEdit;
    localForm->addRow(tr("A&ddress"), address_);
    auto* localModelRow = new QHBoxLayout;
    localModelRow->setSpacing(6);
    localModel_ = new QLineEdit;
    localModel_->setPlaceholderText(tr("the name shown by \"ollama list\""));
    localModelRow->addWidget(localModel_, 1);
    refreshLocalModels_ = new QPushButton(tr("Refresh"));
    refreshLocalModels_->setToolTip(tr("Fetch models from Ollama or LM Studio on this computer"));
    refreshLocalModels_->setAutoDefault(false);
    localModelRow->addWidget(refreshLocalModels_);
    localForm->addRow(tr("Model &name"), localModelRow);
    localHint_ = new QLabel;
    localHint_->setWordWrap(true);
    Theme::setRole(localHint_, "muted");
    localHint_->hide();
    localForm->addRow(localHint_);
    localLayout->addLayout(localForm);
    page->addWidget(local_);

    // Voice & permissions card.
    QVBoxLayout* optionsLayout = nullptr;
    options_ = Theme::makeCard(tr("Voice & permissions"), &optionsLayout);
    shortcut_ = new QCheckBox;
    optionsLayout->addWidget(shortcut_);
    readAloud_ = new QCheckBox(tr("&Read answers aloud"));
    optionsLayout->addWidget(readAloud_);
    auto* voiceRow = new QHBoxLayout;
    voiceRow->setSpacing(8);
    voiceState_ = new QLabel;
    voiceState_->setWordWrap(true);
    Theme::setRole(voiceState_, "muted");
    voiceRow->addWidget(voiceState_, 1);
    voiceButton_ = new QPushButton;
    voiceButton_->setAutoDefault(false);
    voiceRow->addWidget(voiceButton_);
    optionsLayout->addLayout(voiceRow);
    detectLanguage_ = new QCheckBox(tr("I speak several &languages (slower; otherwise the language of Windows)"));
    optionsLayout->addWidget(detectLanguage_);
    mayAct_ = new QCheckBox(tr("He may &open apps and web pages. He asks every time"));
    optionsLayout->addWidget(mayAct_);
    page->addWidget(options_);

    // Memory card.
    QVBoxLayout* memoryLayout = nullptr;
    page->addWidget(Theme::makeCard(tr("What he remembers about you"), &memoryLayout));
    memories_ = new QListWidget;
    memories_->setWordWrap(true);
    memories_->setMaximumHeight(96);
    memoryLayout->addWidget(memories_);
    auto* memoryRow = new QHBoxLayout;
    memoryRow->addStretch();
    forget_ = new QPushButton(tr("&Forget selected"));
    forget_->setAutoDefault(false);
    Theme::setAccent(forget_, "ghost");
    forgetAll_ = new QPushButton(tr("Forget &everything"));
    forgetAll_->setAutoDefault(false);
    Theme::setAccent(forgetAll_, "danger");
    memoryRow->addWidget(forget_);
    memoryRow->addWidget(forgetAll_);
    memoryLayout->addLayout(memoryRow);
    page->addStretch();

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // Fixed footer.
    status_ = new QLabel;
    status_->setWordWrap(true);
    Theme::setRole(status_, "alert");
    root->addWidget(status_);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    footer->addStretch();
    auto* closeButton = new QPushButton(tr("Close"));
    Theme::setAccent(closeButton, "ghost");
    auto* talk = new QPushButton(tr("&Talk to him"));
    talk->setAutoDefault(false);
    Theme::setAccent(talk, "primary");
    footer->addWidget(closeButton);
    footer->addWidget(talk);
    root->addLayout(footer);

    setMinimumSize(460, 480);
    resize(520, 650);

    connect(talk, &QPushButton::clicked, this, [this] { saveKey(); applyChanges(); controller_->openChat(); });
    connect(closeButton, &QPushButton::clicked, this, [this] { saveKey(); applyChanges(); reject(); });

    connect(provider_, &QComboBox::currentIndexChanged, this, [this] {
        // Never save an unsaved key typed for one provider under another.
        key_->clear();
        applyChanges();
    });
    connect(model_, &QComboBox::currentIndexChanged, this, [this] { applyChanges(); });
    connect(model_->lineEdit(), &QLineEdit::editingFinished, this, [this] { applyChanges(); });
    for (auto* box : {mayAct_, shortcut_, readAloud_, detectLanguage_})
        connect(box, &QCheckBox::toggled, this, [this] { applyChanges(); });
    for (auto* field : {cloudAddress_, address_, localModel_})
        connect(field, &QLineEdit::editingFinished, this, [this] { applyChanges(); });
    connect(key_, &QLineEdit::editingFinished, this, [this] { saveKey(); });
    connect(removeKey_, &QPushButton::clicked, this, [this] {
        if (!controller_->setKey(controller_->settings().provider, {}))
            status_->setText(tr("Windows did not remove the key."));
    });
    connect(refreshModels_, &QPushButton::clicked, this, [this] { requestModels(); });
    connect(refreshLocalModels_, &QPushButton::clicked, this, [this] { requestModels(); });
    connect(controller_, &AssistantController::modelsFetched, this,
            [this](Provider provider, const QStringList& models, const QString& error) {
                refreshModels_->setEnabled(true);
                refreshModels_->setText(tr("Refresh"));
                refreshLocalModels_->setEnabled(true);
                refreshLocalModels_->setText(tr("Refresh"));
                if (provider != selectedProvider()) return;
                if (provider == Provider::Local) {
                    localHint_->show();
                    if (!error.isEmpty()) {
                        localHint_->setText(error);
                        return;
                    }
                    localHint_->setText(tr("Available: %1").arg(models.join(u", "_s)));
                    if (localModel_->text().trimmed().isEmpty() && !models.isEmpty()) {
                        localModel_->setText(models.first());
                        applyChanges();
                    }
                    return;
                }
                if (!error.isEmpty()) {
                    modelHint_->setText(error);
                    return;
                }
                const auto current = model_->currentText().trimmed();
                showing_ = true;
                model_->clear();
                model_->addItems(models);
                model_->setCurrentText(current.isEmpty() && !models.isEmpty() ? models.first() : current);
                showing_ = false;
                modelHint_->setText(tr("Loaded %1 models from the provider.").arg(models.size()));
            });

    auto& voice = controller_->voice();
    connect(voiceButton_, &QPushButton::clicked, this, [this, &voice] {
        if (voice.isDownloading()) {
            voice.cancelDownload();     // ends in downloadFinished
            return;
        }
        if (VoiceInput::hasModel()) static_cast<void>(VoiceInput::removeModel());
        else voice.downloadModel();
        refresh();
        if (voice.isDownloading()) voiceState_->setText(tr("Connecting to huggingface.co..."));
    });
    connect(&voice, &VoiceInput::downloadProgress, this, [this](int percent) {
        voiceState_->setText(tr("Downloading speech recognition: %1%").arg(percent));
    });
    connect(&voice, &VoiceInput::downloadFinished, this, [this](const QString& problem) {
        refresh();
        if (!problem.isEmpty()) voiceState_->setText(problem);
    });

    connect(memories_, &QListWidget::itemSelectionChanged, this, [this] { forget_->setEnabled(memories_->currentItem() != nullptr); });
    connect(forget_, &QPushButton::clicked, this, [this] {
        if (const auto* item = memories_->currentItem(); item && controller_->memory().remove(item->data(Qt::UserRole).toString()))
            controller_->memoryEdited();
        refresh();
    });
    connect(forgetAll_, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, windowTitle(), tr("Forget everything he remembers about you?")) != QMessageBox::Yes) return;
        if (controller_->memory().clear()) controller_->memoryEdited();
        refresh();
    });
    connect(controller_, &AssistantController::settingsChanged, this, [this] { refresh(); });
    refresh();
}

Provider AssistantSettingsDialog::selectedProvider() const
{
    return static_cast<Provider>(provider_->currentData().toInt());
}

void AssistantSettingsDialog::requestModels()
{
    saveKey();
    applyChanges();
    const auto provider = selectedProvider();
    if (provider == Provider::Local) {
        refreshLocalModels_->setEnabled(false);
        refreshLocalModels_->setText(tr("Loading..."));
        localHint_->setText(tr("Checking local server..."));
        localHint_->show();
        controller_->fetchModels(provider, QUrl(address_->text().trimmed()));
    } else {
        refreshModels_->setEnabled(false);
        refreshModels_->setText(tr("Loading..."));
        modelHint_->setText(tr("Fetching live model list..."));
        controller_->fetchModels(provider, QUrl(cloudAddress_->text().trimmed()));
    }
}

void AssistantSettingsDialog::populateModels(Provider provider)
{
    model_->clear();
    switch (provider) {
    case Provider::OpenAI:
        model_->addItems({u"gpt-6-luna"_s, u"gpt-6.2-sol"_s, u"gpt-6.3-astra"_s, u"gpt-6.2-astra"_s});
        model_->lineEdit()->setPlaceholderText(u"gpt-6-luna"_s);
        break;
    case Provider::Gemini:
        model_->addItems({
            u"gemini-3.6-flash"_s,
            u"gemini-3.5-flash-lite"_s,
            u"gemini-4-hydrogen"_s,
            u"gemini-4-neon"_s,
            u"gemini-4-carbon"_s,
        });
        model_->lineEdit()->setPlaceholderText(u"gemini-3.6-flash"_s);
        break;
    case Provider::Nvidia:
        model_->addItems({
            u"nvidia/nemotron-3.5-bolt-e4b"_s,
            u"nvidia/nemotron-3.5-lightning-30b-a3b"_s,
            u"nvidia/nemotron-3.5-super-vl-120b-a12b"_s,
            u"nvidia/nemotron-3-ultra-550b-a55b"_s,
            u"nvidia/nemotron-3-nano-omni-30b-a3b-reasoning"_s,
        });
        model_->lineEdit()->setPlaceholderText(u"nvidia/nemotron-3.5-bolt-e4b"_s);
        break;
    case Provider::DeepSeek:
        model_->addItems({u"deepseek-flash"_s, u"deepseek-v4-pro"_s});
        model_->lineEdit()->setPlaceholderText(u"deepseek-flash"_s);
        break;
    case Provider::Claude:
        model_->addItems({u"claude-opus-5-6"_s, u"claude-sonnet-5-6"_s, u"claude-fable-5-2"_s, u"claude-haiku-5-5"_s});
        model_->lineEdit()->setPlaceholderText(u"claude-opus-5-6"_s);
        break;
    case Provider::Custom:
        model_->lineEdit()->setPlaceholderText(u"e.g. openai/gpt-6-luna or a model from Refresh"_s);
        break;
    case Provider::Off:
    case Provider::Local:
        break;
    }
}

void AssistantSettingsDialog::refresh()
{
    const auto& s = controller_->settings();
    const bool isCloud = AssistantSettings::isCloud(s.provider);
    showing_ = true;
    provider_->setCurrentIndex(std::max(0, provider_->findData(static_cast<int>(s.provider))));
    cloud_->setVisible(isCloud);
    const bool isCustom = s.provider == Provider::Custom;
    cloudAddressLabel_->setVisible(isCustom);
    cloudAddress_->setVisible(isCustom);
    local_->setVisible(s.provider == Provider::Local);
    options_->setVisible(s.provider != Provider::Off);

    if (shownProvider_ != s.provider) {
        shownProvider_ = s.provider;
        populateModels(s.provider);
        modelHint_->setText(tr("Pick a preset, type any model ID, or click Refresh to load the live catalog."));
        localHint_->hide();
    }

    switch (s.provider) {
    case Provider::Off:
        explanation_->setText(tr("He keeps you company without any AI. Nothing connects to the internet."));
        break;
    case Provider::OpenAI:
        cloudTitle_->setText(tr("OPENAI (CHATGPT)"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.openai.com/api-keys\">platform.openai.com/api-keys</a>. "
                             "OpenAI bills your API account by use. A ChatGPT subscription does not include it."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to OpenAI "
                                 "to be answered. See OpenAI's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Gemini:
        cloudTitle_->setText(tr("GOOGLE GEMINI"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://aistudio.google.com/apikey\">aistudio.google.com/apikey</a>. "
                             "Google AI Studio offers a free tier with rate limits; paid tiers bill by use."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to Google "
                                 "to be answered. See Google's Gemini API privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Nvidia:
        cloudTitle_->setText(tr("NVIDIA NIM"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://build.nvidia.com/\">build.nvidia.com</a> (click any model, "
                             "then <b>Get API Key</b>). Gives access to Nemotron 3.5, Nemotron 3 Ultra, and more."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to NVIDIA "
                                 "to be answered. See NVIDIA's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::DeepSeek:
        cloudTitle_->setText(tr("DEEPSEEK"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.deepseek.com/api_keys\">platform.deepseek.com/api_keys</a>. "
                             "DeepSeek bills your API balance by use."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to DeepSeek "
                                 "to be answered. See DeepSeek's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Claude:
        cloudTitle_->setText(tr("CLAUDE (ANTHROPIC)"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.claude.com/\">platform.claude.com</a>. "
                             "Anthropic charges your account for what you use. A claude.ai subscription does not include it."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to Anthropic "
                                 "to be answered. They may keep it for 30 days or longer; see their privacy policy. "
                                 "Nothing is sent unless you send a message."));
        break;
    case Provider::Custom:
        cloudTitle_->setText(tr("OPENAI-COMPATIBLE SERVICE"));
        keyHelp_->setText(tr("Works with OpenRouter (<code>https://openrouter.ai/api/v1</code>), "
                             "Groq (<code>https://api.groq.com/openai/v1</code>), "
                             "xAI (<code>https://api.x.ai/v1</code>), Mistral, Together AI and others. HTTPS is required."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to the "
                                 "HTTPS address above to be answered. Nothing is sent unless you send a message."));
        break;
    case Provider::Local:
        explanation_->setText(tr("Everything stays on this computer. You need Ollama, LM Studio or a similar program, "
                                 "and a computer that is fast enough for it."));
        break;
    }

    const bool hasKey = AssistantController::hasKey(s.provider);
    key_->setPlaceholderText(hasKey ? tr("Saved in Windows Credential Manager") : tr("Paste API key here"));
    removeKey_->setEnabled(hasKey);
    if (!cloudAddress_->hasFocus()) cloudAddress_->setText(s.customAddress.toString());
    if (isCloud && !model_->lineEdit()->hasFocus()) model_->setCurrentText(s.activeCloudModel());
    if (!address_->hasFocus()) address_->setText(s.localAddress.toString());
    if (!localModel_->hasFocus()) localModel_->setText(s.localModel);
    mayAct_->setChecked(s.mayAct);
    shortcut_->setChecked(s.shortcut);
    shortcut_->setText(controller_->isShortcutTaken()
        ? tr("Open with Ctrl+Alt+&Space (another program already uses it)") : tr("Open with Ctrl+Alt+&Space"));
    readAloud_->setChecked(s.readAloud);
    detectLanguage_->setChecked(s.detectLanguage);

    const bool supported = VoiceInput::isSupported(), hasModel = VoiceInput::hasModel(), downloading = controller_->voice().isDownloading();
    voiceButton_->setVisible(supported);
    voiceButton_->setText(downloading ? tr("Cancel") : hasModel ? tr("Remove") : tr("Download"));
    Theme::setAccent(voiceButton_, (downloading || hasModel) ? "ghost" : "primary");
    detectLanguage_->setEnabled(supported && hasModel);
    if (!supported) voiceState_->setText(tr("Speaking to him is not included in this copy."));
    else if (hasModel) voiceState_->setText(tr("Speaking to him is ready. Speech is turned into text on this computer."));
    else if (!downloading)
        voiceState_->setText(tr("To speak to him, download speech recognition once: %1 MB from huggingface.co. "
                                "After that it works without internet.").arg(VoiceInput::modelMegabytes));

    memories_->clear();
    for (const auto& entry : controller_->memory().entries()) {
        auto* item = new QListWidgetItem(entry.text, memories_);
        item->setData(Qt::UserRole, entry.id);
    }
    forget_->setEnabled(false);
    forgetAll_->setEnabled(memories_->count() > 0);

    QString missing;
    if (isCustom && !assistant::OpenAiProvider::isAcceptable(s.customAddress))
        missing = tr("Enter an https:// base URL for the service, such as https://openrouter.ai/api/v1.");
    else if (isCloud && !hasKey)
        missing = tr("Enter an API key to start.");
    else if (isCloud && s.activeCloudModel().trimmed().isEmpty())
        missing = tr("Pick or enter a model ID to start.");
    else if (s.provider == Provider::Local && !assistant::LocalProvider::isAcceptable(s.localAddress))
        missing = tr("The address must be on this computer, such as http://localhost:11434.");
    else if (s.provider == Provider::Local && s.localModel.isEmpty())
        missing = tr("Enter the name of a model to start.");
    status_->setText(missing);
    status_->setVisible(!missing.isEmpty());
    showing_ = false;
}

void AssistantSettingsDialog::saveKey()
{
    const auto provider = selectedProvider();
    if (!AssistantSettings::isCloud(provider)) return;
    const auto key = key_->text().trimmed();
    if (key.isEmpty()) return;
    key_->clear();
    if (!controller_->setKey(provider, key)) {
        status_->setText(tr("Windows did not save the key."));
        status_->show();
    }
}

void AssistantSettingsDialog::applyChanges()
{
    if (showing_) return;
    auto s = controller_->settings();
    const auto previous = s.provider;
    s.provider = selectedProvider();
    // Only write the model field when staying on the same provider; switching
    // providers must not overwrite the new provider's saved model with the old text.
    if (s.provider == previous && AssistantSettings::isCloud(s.provider))
        s.setActiveCloudModel(model_->currentText().trimmed());
    s.customAddress = QUrl(cloudAddress_->text().trimmed());
    s.localAddress = QUrl(address_->text().trimmed());
    s.localModel = localModel_->text().trimmed();
    s.mayAct = mayAct_->isChecked();
    s.shortcut = shortcut_->isChecked();
    s.readAloud = readAloud_->isChecked();
    s.detectLanguage = detectLanguage_->isChecked();
    controller_->setSettings(s);
}
