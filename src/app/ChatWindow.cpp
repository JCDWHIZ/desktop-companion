#include "app/ChatWindow.h"

#include "app/Theme.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStringDecoder>
#include <QTextBlockFormat>
#include <QTextEdit>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

ChatWindow::ChatWindow(QWidget* parent) : QWidget(parent, Qt::Window | Qt::WindowStaysOnTopHint)
{
    setWindowTitle(tr("Talk to your companion"));
    setAttribute(Qt::WA_QuitOnClose, false);
    Theme::styleWindow(this);

    auto* page = new QVBoxLayout(this);
    page->setContentsMargins(14, 14, 14, 14);
    page->setSpacing(10);

    // Header bar with visor emblem, live provider pill, and subtle toolbar actions.
    auto* top = new QHBoxLayout;
    top->setSpacing(8);
    auto* fresh = new QPushButton(tr("&New"));
    fresh->setToolTip(tr("Forget this conversation and start a new one"));
    Theme::setAccent(fresh, "ghost");
    connect(fresh, &QPushButton::clicked, this, &ChatWindow::startOverRequested);
    auto* settings = new QPushButton(tr("S&ettings"));
    Theme::setAccent(settings, "ghost");
    connect(settings, &QPushButton::clicked, this, &ChatWindow::settingsRequested);
    auto* actions = new QWidget;
    auto* actionsRow = new QHBoxLayout(actions);
    actionsRow->setContentsMargins(0, 0, 0, 0);
    actionsRow->setSpacing(2);
    actionsRow->addWidget(fresh);
    actionsRow->addWidget(settings);
    page->addWidget(Theme::makeHeader(tr("Companion"), {}, actions));

    destination_ = new QLabel;
    destination_->setWordWrap(true);
    destination_->setTextFormat(Qt::PlainText);
    Theme::setRole(destination_, "pill");
    top->addWidget(destination_, 0, Qt::AlignLeft);
    top->addStretch();
    page->addLayout(top);

    transcript_ = new QTextEdit;
    transcript_->setObjectName(u"chatTranscript"_s);
    transcript_->setReadOnly(true);
    transcript_->setPlaceholderText(tr("Ask him something. He sees only what you write, say or share here."));
    transcript_->document()->setDocumentMargin(12);
    page->addWidget(transcript_, 1);

    permission_ = new QFrame;
    permission_->setProperty("card", u"banner"_s);
    auto* permissionPage = new QVBoxLayout(permission_);
    permissionPage->setContentsMargins(12, 10, 12, 10);
    permissionPage->setSpacing(8);
    permissionText_ = new QLabel;
    permissionText_->setTextFormat(Qt::PlainText);
    permissionText_->setWordWrap(true);
    permissionPage->addWidget(permissionText_);
    auto* choices = new QHBoxLayout;
    choices->addStretch();
    const auto choice = [this, choices](const QString& text, bool allowed, const char* accent) {
        auto* button = new QPushButton(text);
        button->setAutoDefault(false);
        Theme::setAccent(button, accent);
        connect(button, &QPushButton::clicked, this, [this, allowed] {
            permission_->hide();
            input_->setFocus();
            emit permissionAnswered(allowed);
        });
        choices->addWidget(button);
    };
    choice(tr("N&o"), false, "ghost");
    choice(tr("&Yes, once"), true, "primary");
    permissionPage->addLayout(choices);
    permission_->hide();
    page->addWidget(permission_);

    files_ = new QFrame;
    files_->setProperty("card", u"pill"_s);
    auto* filesRow = new QHBoxLayout(files_);
    filesRow->setContentsMargins(10, 6, 6, 6);
    filesText_ = new QLabel;
    filesText_->setTextFormat(Qt::PlainText);
    filesText_->setWordWrap(true);
    Theme::setRole(filesText_, "muted");
    filesRow->addWidget(filesText_, 1);
    auto* unshare = new QPushButton(tr("&Remove"));
    Theme::setAccent(unshare, "ghost");
    connect(unshare, &QPushButton::clicked, this, [this] { shared_.clear(); showFiles(); });
    filesRow->addWidget(unshare);
    files_->hide();
    page->addWidget(files_);

    // Unified composer card holding the input field and its action bar.
    auto* composer = new QFrame;
    composer->setProperty("card", u"composer"_s);
    auto* composerLayout = new QVBoxLayout(composer);
    composerLayout->setContentsMargins(6, 4, 8, 8);
    composerLayout->setSpacing(4);

    input_ = new QPlainTextEdit;
    input_->setObjectName(u"composerInput"_s);
    input_->setPlaceholderText(tr("Message your companion...  (Enter sends, Shift+Enter newline)"));
    input_->setTabChangesFocus(true);
    input_->setFixedHeight(68);
    input_->installEventFilter(this);
    connect(input_, &QPlainTextEdit::textChanged, this, &ChatWindow::refresh);
    composerLayout->addWidget(input_);

    auto* row = new QHBoxLayout;
    row->setContentsMargins(4, 0, 0, 0);
    row->setSpacing(4);
    share_ = new QPushButton(tr("Share &file..."));
    share_->setToolTip(tr("Pick a text file to send along with your next message"));
    Theme::setAccent(share_, "ghost");
    connect(share_, &QPushButton::clicked, this, &ChatWindow::shareFile);
    row->addWidget(share_);
    talk_ = new QPushButton;
    Theme::setAccent(talk_, "ghost");
    connect(talk_, &QPushButton::clicked, this, &ChatWindow::talkToggled);
    row->addWidget(talk_);
    row->addStretch();
    send_ = new QPushButton;
    connect(send_, &QPushButton::clicked, this, [this] {
        if (busy_) emit stopRequested();
        else send();
    });
    row->addWidget(send_);
    composerLayout->addLayout(row);
    page->addWidget(composer);

    setMinimumSize(360, 400);
    resize(430, 520);
    refresh();
}

void ChatWindow::setDestination(const QString& destination)
{
    destination_->setText(destination);
}

void ChatWindow::setBusy(bool busy)
{
    busy_ = busy;
    if (!busy) permission_->hide();
    refresh();
}

void ChatWindow::setVoiceAvailable(bool available) { talk_->setVisible(available); }
void ChatWindow::setListening(bool listening) { listening_ = listening; refresh(); }
void ChatWindow::setRecognizing(bool recognizing) { recognizing_ = recognizing; refresh(); }

void ChatWindow::refresh()
{
    send_->setText(busy_ ? tr("S&top") : tr("&Send"));
    Theme::setAccent(send_, busy_ ? "danger" : "primary");
    send_->setEnabled(busy_ || (!listening_ && !input_->toPlainText().trimmed().isEmpty()));
    talk_->setText(listening_ ? tr("Listening - &done") : recognizing_ ? tr("Thinking...") : tr("S&peak"));
    talk_->setEnabled(listening_ || (!busy_ && !recognizing_));
    share_->setEnabled(!busy_);
}

void ChatWindow::append(const QString& text, const QTextCharFormat& format)
{
    auto* bar = transcript_->verticalScrollBar();
    const bool atEnd = bar->value() >= bar->maximum() - 4;
    QTextCursor cursor(transcript_->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text, format);
    if (atEnd) bar->setValue(bar->maximum());
}

void ChatWindow::send()
{
    const auto text = input_->toPlainText().trimmed();
    if (text.isEmpty() || busy_ || listening_) return;
    lastQuestion_ = text;
    lastShared_ = shared_;

    QTextCharFormat speaker;
    speaker.setForeground(QColor(u"#6EEAF3"_s));
    speaker.setFontPointSize(9);
    speaker.setFontWeight(QFont::DemiBold);

    QTextCharFormat mine;
    mine.setForeground(QColor(u"#F0F5FC"_s));

    if (!transcript_->document()->isEmpty()) append(u"\n\n"_s, {});
    append(tr("You\n"), speaker);
    append(text, mine);
    for (const auto& file : shared_) {
        QTextCharFormat tag;
        tag.setForeground(QColor(u"#7FA0B8"_s));
        tag.setFontItalic(true);
        append(u"\n"_s + tr("(shared: %1)").arg(file.name), tag);
    }
    transcript_->verticalScrollBar()->setValue(transcript_->verticalScrollBar()->maximum());
    const auto files = shared_;
    shared_.clear();
    showFiles();
    input_->clear();
    answering_ = false;
    emit asked(text, files);
}

void ChatWindow::addAnswerText(const QString& text)
{
    if (!answering_) {
        QTextCharFormat speaker;
        speaker.setForeground(QColor(u"#8E9BB7"_s));
        speaker.setFontPointSize(9);
        speaker.setFontWeight(QFont::DemiBold);
        append(u"\n\n"_s, {});
        append(tr("Companion\n"), speaker);
    }
    answering_ = true;
    QTextCharFormat body;
    body.setForeground(QColor(u"#DCE4F2"_s));
    append(text, body);
}

void ChatWindow::endAnswer() { answering_ = false; }

void ChatWindow::addNote(const QString& note)
{
    QTextCharFormat format;
    format.setFontItalic(true);
    format.setForeground(QColor(u"#8C9AB8"_s));
    if (!transcript_->document()->isEmpty()) append(u"\n\n"_s, {});
    append(note, format);
    answering_ = false;
}

void ChatWindow::askPermission(const QString& question)
{
    permissionText_->setText(question);
    permission_->show();
    present();
}

void ChatWindow::clear()
{
    transcript_->clear();
    shared_.clear();
    showFiles();
    permission_->hide();
    answering_ = false;
}

void ChatWindow::restoreQuestion()
{
    if (!input_->toPlainText().isEmpty()) return;
    input_->setPlainText(lastQuestion_);
    input_->moveCursor(QTextCursor::End);
    shared_ = lastShared_;
    showFiles();
}

void ChatWindow::addToInput(const QString& text)
{
    auto cursor = input_->textCursor();
    const auto before = input_->toPlainText().left(cursor.selectionStart());
    cursor.insertText((before.isEmpty() || before.back().isSpace() ? QString() : u" "_s) + text);
    input_->setFocus();
}

void ChatWindow::present()
{
    show();
    if (isMinimized()) showNormal();
    raise();
    activateWindow();
    if (!permission_->isVisible()) input_->setFocus();
}

void ChatWindow::shareFile()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("Share a text file"));
    if (path.isEmpty()) return;
    QFile file(path);
    const auto name = QFileInfo(path).fileName();
    if (file.size() > maxFileBytes) {
        addNote(tr("%1 is too big to share. The limit is %2.").arg(name, QLocale().formattedDataSize(maxFileBytes)));
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        addNote(tr("%1 could not be read.").arg(name));
        return;
    }
    const auto bytes = file.readAll();
    QStringDecoder decoder(QStringConverter::encodingForData(bytes).value_or(QStringConverter::Utf8));
    const QString text = decoder(bytes);
    if (decoder.hasError() || text.contains(QChar(0))) {
        addNote(tr("%1 is not a plain text file. Only those can be shared for now.").arg(name));
        return;
    }
    shared_ << assistant::SharedFile{name, text};
    showFiles();
    input_->setFocus();
}

void ChatWindow::showFiles()
{
    QStringList names;
    for (const auto& file : shared_) names << file.name;
    filesText_->setText(tr("Attached: %1").arg(names.join(u", "_s)));
    files_->setVisible(!shared_.isEmpty());
}

bool ChatWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == input_ && event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && !(key->modifiers() & Qt::ShiftModifier)) {
            send();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ChatWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) hide();
    else QWidget::keyPressEvent(event);
}

void ChatWindow::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    if (!event->spontaneous()) emit hidden();
}
