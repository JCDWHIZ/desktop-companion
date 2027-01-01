#pragma once

#include <QDialog>

class CompanionController;

// Shown once, at the first start.
class WelcomeDialog final : public QDialog {
public:
    explicit WelcomeDialog(CompanionController* controller, QWidget* parent = nullptr);

    [[nodiscard]] static bool wasShown();
    static void markShown();
};
