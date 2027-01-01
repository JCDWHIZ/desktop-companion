#pragma once

#include "app/AssistantSettings.h"

#include <QDialog>

#include <optional>

class AssistantController;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

// Everything about the optional assistant. Changes apply immediately, except
// text fields, which apply when they are left.
class AssistantSettingsDialog final : public QDialog {
public:
    explicit AssistantSettingsDialog(AssistantController* controller, QWidget* parent = nullptr);

    void refresh();

private:
    void applyChanges();
    void saveKey();
    void populateModels(AssistantSettings::Provider provider);
    void requestModels();
    [[nodiscard]] AssistantSettings::Provider selectedProvider() const;

    AssistantController* controller_;
    bool showing_{false};
    std::optional<AssistantSettings::Provider> shownProvider_;
    QComboBox* provider_;
    QLabel* explanation_;
    QFrame* cloud_;
    QLabel* cloudTitle_;
    QLabel* cloudAddressLabel_;
    QLineEdit* cloudAddress_;
    QLineEdit* key_;
    QPushButton* removeKey_;
    QLabel* keyHelp_;
    QComboBox* model_;
    QPushButton* refreshModels_;
    QLabel* modelHint_;
    QFrame* local_;
    QLineEdit* address_;
    QLineEdit* localModel_;
    QPushButton* refreshLocalModels_;
    QLabel* localHint_;
    QFrame* options_;
    QCheckBox* mayAct_;
    QCheckBox* shortcut_;
    QCheckBox* readAloud_;
    QCheckBox* detectLanguage_;
    QLabel* voiceState_;
    QPushButton* voiceButton_;
    QListWidget* memories_;
    QPushButton* forget_;
    QPushButton* forgetAll_;
    QLabel* status_;
};
