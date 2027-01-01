#pragma once

#include <QDialog>

// Version, licence and the complete privacy explanation, readable offline.
class AboutDialog final : public QDialog {
public:
    explicit AboutDialog(QWidget* parent = nullptr);
};

// Opens the releases page in the browser. Nothing is checked automatically.
void openReleasesPage();
