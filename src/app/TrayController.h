#pragma once

#include <QObject>
#include <QMenu>
#include <QSystemTrayIcon>

#include <memory>

class CompanionController;
class AboutDialog;
class AssistantController;
class SettingsDialog;
class WelcomeDialog;

class TrayController final : public QObject {
public:
    explicit TrayController(CompanionController* companionController,
                            AssistantController* assistantController,
                            QObject* parent = nullptr);

    ~TrayController() override;

    void show();

    void openSettings();
    void openWelcome();
    void openAbout();

private:
    CompanionController* companion_;
    AssistantController* assistant_;
    std::unique_ptr<SettingsDialog> settings_;
    std::unique_ptr<WelcomeDialog> welcome_;
    std::unique_ptr<AboutDialog> about_;
    QMenu menu_;
    QSystemTrayIcon trayIcon_;
};
