#pragma once

#include "assistant/Assistant.h"

#include <QTextCharFormat>
#include <QWidget>

class QFrame;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTextEdit;

// The small window for talking to him. Shows text exactly as it is: nothing in
// an answer is ever turned into a link, a picture or formatting.
class ChatWindow final : public QWidget {
    Q_OBJECT

public:
    explicit ChatWindow(QWidget* parent = nullptr);

    void setDestination(const QString& destination);
    void setBusy(bool busy);
    void setVoiceAvailable(bool available);
    void setListening(bool listening);
    void setRecognizing(bool recognizing);

    void addAnswerText(const QString& text);
    void endAnswer();
    void addNote(const QString& note);
    void askPermission(const QString& question);
    void clear();
    // For a question that failed, so that nothing has to be typed again.
    void restoreQuestion();
    void addToInput(const QString& text);
    void present();

signals:
    void asked(const QString& text, const QList<assistant::SharedFile>& files);
    void stopRequested();
    void permissionAnswered(bool allowed);
    void talkToggled();
    void startOverRequested();
    void settingsRequested();
    void hidden();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    static constexpr qint64 maxFileBytes = 200 * 1024;

    void send();
    void shareFile();
    void showFiles();
    void refresh();
    void append(const QString& text, const QTextCharFormat& format);

    QLabel* destination_;
    QTextEdit* transcript_;
    QFrame* permission_;
    QLabel* permissionText_;
    QFrame* files_;
    QLabel* filesText_;
    QPlainTextEdit* input_;
    QPushButton* share_;
    QPushButton* talk_;
    QPushButton* send_;
    QList<assistant::SharedFile> shared_;
    QString lastQuestion_;
    QList<assistant::SharedFile> lastShared_;
    bool busy_{false};
    bool listening_{false};
    bool recognizing_{false};
    bool answering_{false};
};
