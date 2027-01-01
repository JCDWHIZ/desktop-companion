#include "app/AssistantSettingsDialog.h"

#include "app/AssistantController.h"
#include "assistant/LocalProvider.h"
#include "assistant/OpenAiProvider.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using Provider = AssistantSettings::Provider;

AssistantSettingsDialog::AssistantSettingsDialog(AssistantController* controller, QWidget* parent)
    : QDialog(parent), controller_(controller)
{
    setWindowTitle(tr("Assistant settings"));
    auto* page = new QVBoxLayout(this);

    auto* choice = new QFormLayout;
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
    page->addLayout(choice);
    explanation_ = new QLabel;
    explanation_->setWordWrap(true);
    page->addWidget(explanation_);

    cloud_ = new QGroupBox;
    auto* cloudForm = new QFormLayout(cloud_);
    cloudAddressLabel_ = new QLabel(tr("Base &URL"));
    cloudAddress_ = new QLineEdit;
    cloudAddress_->setPlaceholderText(u"https://openrouter.ai/api/v1"_s);
    cloudAddressLabel_->setBuddy(cloudAddress_);
    cloudForm->addRow(cloudAddressLabel_, cloudAddress_);

    auto* keyRow = new QHBoxLayout;
    key_ = new QLineEdit;
    key_->setEchoMode(QLineEdit::Password);
    keyRow->addWidget(key_, 1);
    removeKey_ = new QPushButton(tr("Remove"));
    removeKey_->setAutoDefault(false);
    keyRow->addWidget(removeKey_);
    auto* keyLabel = new QLabel(tr("API &key"));
    keyLabel->setBuddy(key_);
    cloudForm->addRow(keyLabel, keyRow);

    keyHelp_ = new QLabel;
    keyHelp_->setWordWrap(true);
    keyHelp_->setOpenExternalLinks(true);
    cloudForm->addRow(keyHelp_);

    model_ = new QComboBox;
    model_->setEditable(true);
    model_->setInsertPolicy(QComboBox::NoInsert);
    cloudForm->addRow(tr("&Model"), model_);
    modelHint_ = new QLabel(tr("Pick a preset or type any model ID supported by this provider."));
    modelHint_->setWordWrap(true);
    cloudForm->addRow(modelHint_);
    page->addWidget(cloud_);

    local_ = new QGroupBox(tr("Model on this computer"));
    auto* localForm = new QFormLayout(local_);
    address_ = new QLineEdit;
    localForm->addRow(tr("A&ddress"), address_);
    localModel_ = new QLineEdit;
    localModel_->setPlaceholderText(tr("the name shown by \"ollama list\""));
    localForm->addRow(tr("Model &name"), localModel_);
    page->addWidget(local_);

    options_ = new QGroupBox(tr("Talking"));
    auto* list = new QVBoxLayout(options_);
    shortcut_ = new QCheckBox;
    list->addWidget(shortcut_);
    readAloud_ = new QCheckBox(tr("&Read answers aloud"));
    list->addWidget(readAloud_);
    auto* voiceRow = new QHBoxLayout;
    voiceState_ = new QLabel;
    voiceState_->setWordWrap(true);
    voiceRow->addWidget(voiceState_, 1);
    voiceButton_ = new QPushButton;
    voiceButton_->setAutoDefault(false);
    voiceRow->addWidget(voiceButton_);
    list->addLayout(voiceRow);
    detectLanguage_ = new QCheckBox(tr("I speak several &languages (slower; otherwise the language of Windows)"));
    list->addWidget(detectLanguage_);
    mayAct_ = new QCheckBox(tr("He may &open apps and web pages. He asks every time"));
    list->addWidget(mayAct_);
    page->addWidget(options_);

    auto* memory = new QGroupBox(tr("What he remembers about you"));
    auto* memoryPage = new QVBoxLayout(memory);
    memories_ = new QListWidget;
    memories_->setWordWrap(true);
    memories_->setMaximumHeight(90);
    memoryPage->addWidget(memories_);
    auto* memoryRow = new QHBoxLayout;
    memoryRow->addStretch();
    forget_ = new QPushButton(tr("&Forget selected"));
    forgetAll_ = new QPushButton(tr("Forget &everything"));
    for (auto* button : {forget_, forgetAll_}) {
        button->setAutoDefault(false);
        memoryRow->addWidget(button);
    }
    memoryPage->addLayout(memoryRow);
    page->addWidget(memory);

    status_ = new QLabel;
    status_->setWordWrap(true);
    page->addWidget(status_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* talk = buttons->addButton(tr("&Talk to him"), QDialogButtonBox::ActionRole);
    talk->setAutoDefault(false);
    connect(talk, &QPushButton::clicked, this, [this] { saveKey(); applyChanges(); controller_->openChat(); });
    connect(buttons, &QDialogButtonBox::rejected, this, [this] { saveKey(); applyChanges(); reject(); });
    page->addWidget(buttons);
    setMinimumWidth(460);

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

void AssistantSettingsDialog::populateModels(Provider provider)
{
    model_->clear();
    switch (provider) {
    case Provider::OpenAI:
        model_->addItems({u"gpt-4.1-mini"_s, u"gpt-4.1"_s, u"gpt-4o"_s, u"gpt-4o-mini"_s, u"o4-mini"_s});
        model_->lineEdit()->setPlaceholderText(u"gpt-4.1-mini"_s);
        break;
    case Provider::Gemini:
        model_->addItems({u"gemini-2.5-flash"_s, u"gemini-2.5-pro"_s, u"gemini-2.0-flash"_s});
        model_->lineEdit()->setPlaceholderText(u"gemini-2.5-flash"_s);
        break;
    case Provider::Nvidia:
        model_->addItems({
            u"nvidia/llama-3.3-nemotron-super-49b-v1"_s,
            u"nvidia/llama-3.1-nemotron-70b-instruct"_s,
            u"nvidia/nemotron-mini-4b-instruct"_s,
            u"meta/llama-3.3-70b-instruct"_s,
            u"deepseek-ai/deepseek-r1"_s,
        });
        model_->lineEdit()->setPlaceholderText(u"nvidia/llama-3.3-nemotron-super-49b-v1"_s);
        break;
    case Provider::DeepSeek:
        model_->addItems({u"deepseek-chat"_s, u"deepseek-reasoner"_s});
        model_->lineEdit()->setPlaceholderText(u"deepseek-chat"_s);
        break;
    case Provider::Claude:
        model_->addItems({u"claude-opus-5-6"_s, u"claude-sonnet-5-6"_s, u"claude-haiku-5-5"_s});
        model_->lineEdit()->setPlaceholderText(u"claude-opus-5-6"_s);
        break;
    case Provider::Custom:
        model_->lineEdit()->setPlaceholderText(u"e.g. openai/gpt-4o-mini or llama-3.3-70b-versatile"_s);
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
    }

    switch (s.provider) {
    case Provider::Off:
        explanation_->setText(tr("He keeps you company without any AI. Nothing connects to the internet."));
        break;
    case Provider::OpenAI:
        cloud_->setTitle(tr("OpenAI (ChatGPT)"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.openai.com/api-keys\">platform.openai.com/api-keys</a>. "
                             "OpenAI bills your API account by use. A ChatGPT subscription does not include it."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to OpenAI "
                                 "to be answered. See OpenAI's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Gemini:
        cloud_->setTitle(tr("Google Gemini"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://aistudio.google.com/apikey\">aistudio.google.com/apikey</a>. "
                             "Google AI Studio offers a free tier with rate limits; paid tiers bill by use."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to Google "
                                 "to be answered. See Google's Gemini API privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Nvidia:
        cloud_->setTitle(tr("NVIDIA NIM"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://build.nvidia.com/\">build.nvidia.com</a> (click any model, "
                             "then <b>Get API Key</b>). Gives access to Nemotron, Llama, DeepSeek and more."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to NVIDIA "
                                 "to be answered. See NVIDIA's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::DeepSeek:
        cloud_->setTitle(tr("DeepSeek"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.deepseek.com/api_keys\">platform.deepseek.com/api_keys</a>. "
                             "DeepSeek bills your API balance by use."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to DeepSeek "
                                 "to be answered. See DeepSeek's privacy policy. Nothing is sent unless you send a message."));
        break;
    case Provider::Claude:
        cloud_->setTitle(tr("Claude (Anthropic)"));
        keyHelp_->setText(tr("Create a key at <a href=\"https://platform.claude.com/\">platform.claude.com</a>. "
                             "Anthropic charges your account for what you use. A claude.ai subscription does not include it."));
        explanation_->setText(tr("What you write, say or share in the chat, and what he remembers about you, is sent to Anthropic "
                                 "to be answered. They may keep it for 30 days or longer; see their privacy policy. "
                                 "Nothing is sent unless you send a message."));
        break;
    case Provider::Custom:
        cloud_->setTitle(tr("OpenAI-compatible service"));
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
    key_->setPlaceholderText(hasKey ? tr("saved in the Windows Credential Manager") : tr("paste it here"));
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
    adjustSize();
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
