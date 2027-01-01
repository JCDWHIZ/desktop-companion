#pragma once

#include <QDialog>

class AssistantController;
class CompanionController;
class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;

// Everything the user can choose. Changes apply immediately.
class SettingsDialog final : public QDialog {
public:
    explicit SettingsDialog(CompanionController* controller, AssistantController* assistant, QWidget* parent = nullptr);

    // Starting with Windows can also be changed in the Task Manager.
    void refresh();

private:
    void showPreferences();
    void applyChanges();

    CompanionController* controller_;
    AssistantController* assistant_;
    bool showing_{false};
    QComboBox* size_;
    QComboBox* sleepAfter_;
    QCheckBox* quiet_;
    QCheckBox* autoStart_;
    QCheckBox* typing_;
    QCheckBox* notifications_;
    QCheckBox* power_;
    QCheckBox* appAwareness_;
    QPlainTextEdit* deniedApps_;
    QLabel* privacyLevel_;
};
