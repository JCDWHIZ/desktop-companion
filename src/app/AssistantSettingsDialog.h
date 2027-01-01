#pragma once

#include "app/AssistantSettings.h"

#include <QDialog>

#include <optional>

class AssistantController;
class QCheckBox;
class QComboBox;
class QGroupBox;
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
    [[nodiscard]] AssistantSettings::Provider selectedProvider() const;

    AssistantController* controller_;
    bool showing_{false};
    std::optional<AssistantSettings::Provider> shownProvider_;
    QComboBox* provider_;
    QLabel* explanation_;
    QGroupBox* cloud_;
    QLabel* cloudAddressLabel_;
    QLineEdit* cloudAddress_;
    QLineEdit* key_;
    QPushButton* removeKey_;
    QLabel* keyHelp_;
    QComboBox* model_;
    QLabel* modelHint_;
    QGroupBox* local_;
    QLineEdit* address_;
    QLineEdit* localModel_;
    QGroupBox* options_;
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
