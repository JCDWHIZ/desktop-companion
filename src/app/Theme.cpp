#include "app/Theme.h"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRadialGradient>
#include <QStyle>
#include <QStyleFactory>
#include <QVBoxLayout>
#include <QWidget>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <dwmapi.h>
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#endif

namespace {

// Custom-painted rounded visor emblem matching the 3D robot's face.
class VisorBadge final : public QWidget {
public:
    explicit VisorBadge(int size = 36, QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedSize(size, size);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF bounds = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);

        QLinearGradient shell(bounds.topLeft(), bounds.bottomRight());
        shell.setColorAt(0.0, QColor(QStringLiteral("#202B42")));
        shell.setColorAt(1.0, QColor(QStringLiteral("#111726")));
        p.setBrush(shell);
        p.setPen(QPen(QColor(QStringLiteral("#2F4863")), 1.2));
        p.drawRoundedRect(bounds, 10, 10);

        const QRectF glass = bounds.adjusted(4.0, 6.0, -4.0, -6.0);
        p.setBrush(QColor(QStringLiteral("#0B101B")));
        p.setPen(QPen(QColor(QStringLiteral("#245266")), 0.9));
        p.drawRoundedRect(glass, 6.5, 6.5);

        const qreal cy = glass.center().y() + 0.3;
        const qreal dx = glass.width() * 0.22;
        const qreal eyeR = glass.height() * 0.16;
        for (qreal side : {-1.0, 1.0}) {
            const QPointF eye(glass.center().x() + side * dx, cy);
            QRadialGradient glow(eye, eyeR * 2.6);
            glow.setColorAt(0.0, QColor(56, 232, 245, 150));
            glow.setColorAt(1.0, QColor(56, 232, 245, 0));
            p.setBrush(glow);
            p.setPen(Qt::NoPen);
            p.drawEllipse(eye, eyeR * 2.6, eyeR * 2.6);

            p.setBrush(QColor(QStringLiteral("#5FF3FA")));
            p.drawRoundedRect(QRectF(eye.x() - eyeR, eye.y() - eyeR * 1.15, eyeR * 2.0, eyeR * 2.3), eyeR, eyeR);
        }
    }
};

const char* stylesheet()
{
    return R"QSS(
QWidget {
    color: #E7EDF7;
    font-family: "Segoe UI Variable Text", "Segoe UI", sans-serif;
    font-size: 13px;
    selection-background-color: #1F5B70;
    selection-color: #F4FAFC;
}

QDialog, QWidget[surface="window"] {
    background-color: #0F131D;
}

QScrollArea, QScrollArea > QWidget > QWidget {
    background-color: transparent;
    border: none;
}

QFrame[card="true"] {
    background-color: #171D2B;
    border: 1px solid #263046;
    border-radius: 12px;
}

QFrame[card="banner"] {
    background-color: #132433;
    border: 1px solid #266075;
    border-radius: 10px;
}

QFrame[card="pill"] {
    background-color: #142131;
    border: 1px solid #28415A;
    border-radius: 9px;
}

QFrame[card="composer"] {
    background-color: #161C2A;
    border: 1px solid #2A3650;
    border-radius: 12px;
}

QLabel {
    background: transparent;
    border: none;
}

QLabel[role="title"] {
    font-size: 16px;
    font-weight: 600;
    color: #F1F5FD;
}

QLabel[role="subtitle"] {
    font-size: 12px;
    color: #8E9BB7;
}

QLabel[role="section"] {
    font-size: 11px;
    font-weight: 600;
    letter-spacing: 0.7px;
    color: #6EEAF3;
}

QLabel[role="muted"] {
    font-size: 11.5px;
    color: #8997B3;
}

QLabel[role="pill"] {
    background-color: #132635;
    border: 1px solid #235568;
    border-radius: 10px;
    color: #7CEFF7;
    font-size: 11px;
    font-weight: 600;
    padding: 3px 10px;
}

QLabel[role="alert"] {
    background-color: #2A1920;
    border: 1px solid #6E333B;
    border-radius: 8px;
    color: #F6A59D;
    font-size: 12px;
    padding: 8px 10px;
}

QLabel[role="ok"] {
    background-color: #12272F;
    border: 1px solid #21596A;
    border-radius: 8px;
    color: #7BEBF2;
    font-size: 12px;
    padding: 6px 10px;
}

QLineEdit, QComboBox, QPlainTextEdit, QTextEdit, QTextBrowser, QListWidget {
    background-color: #121723;
    border: 1px solid #27324A;
    border-radius: 8px;
    color: #E7EDF7;
    padding: 6px 10px;
}

QLineEdit:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus, QListWidget:focus {
    border-color: #38E8F5;
    background-color: #131927;
}

QLineEdit:disabled, QComboBox:disabled {
    color: #637089;
    background-color: #121620;
    border-color: #1F2739;
}

QPlainTextEdit#composerInput {
    background-color: transparent;
    border: none;
    padding: 8px 10px 4px 10px;
}

QTextEdit#chatTranscript {
    background-color: #131826;
    border: 1px solid #232C40;
    border-radius: 12px;
    padding: 8px;
}

QTextBrowser#privacyBrowser {
    background-color: #131826;
    border: 1px solid #232C40;
    border-radius: 12px;
    padding: 10px;
}

QComboBox {
    padding-right: 28px;
    min-height: 22px;
}

QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: top right;
    width: 24px;
    border: none;
}

QComboBox::down-arrow {
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid #8D9BB8;
    margin-right: 8px;
}

QComboBox::down-arrow:hover {
    border-top-color: #6EEAF3;
}

QComboBox QAbstractItemView {
    background-color: #161C2A;
    border: 1px solid #2D3954;
    border-radius: 8px;
    padding: 4px;
    outline: none;
}

QComboBox QAbstractItemView::item {
    border-radius: 5px;
    padding: 6px 8px;
    min-height: 22px;
    color: #DCE4F2;
}

QComboBox QAbstractItemView::item:hover,
QComboBox QAbstractItemView::item:selected {
    background-color: #1E3247;
    color: #FFFFFF;
}

QPushButton {
    background-color: #1E2638;
    border: 1px solid #2F3B56;
    border-radius: 8px;
    color: #E7EDF7;
    font-weight: 500;
    padding: 6px 14px;
    min-height: 18px;
}

QPushButton:hover {
    background-color: #263148;
    border-color: #3D4D6E;
}

QPushButton:pressed {
    background-color: #1A2232;
}

QPushButton:disabled {
    background-color: #151A26;
    border-color: #20283A;
    color: #5E6A82;
}

QPushButton[accent="primary"] {
    background-color: #15899E;
    border: 1px solid #22A2B9;
    color: #F4FAFC;
    font-weight: 600;
}

QPushButton[accent="primary"]:hover {
    background-color: #1BA2BA;
    border-color: #46C7DC;
}

QPushButton[accent="primary"]:pressed {
    background-color: #107082;
}

QPushButton[accent="primary"]:disabled {
    background-color: #16313D;
    border-color: #1E4251;
    color: #5E7B88;
}

QPushButton[accent="danger"] {
    background-color: #3A1E24;
    border: 1px solid #7A343D;
    color: #F79B92;
    font-weight: 600;
}

QPushButton[accent="danger"]:hover {
    background-color: #4F252D;
    border-color: #A24751;
}

QPushButton[accent="danger"]:disabled {
    background-color: #1E171D;
    border-color: #312329;
    color: #6E585D;
}

QPushButton[accent="ghost"] {
    background-color: transparent;
    border: 1px solid transparent;
    color: #95A2BC;
    padding: 5px 10px;
}

QPushButton[accent="ghost"]:hover {
    background-color: #1F2739;
    color: #EEF3FC;
}

QPushButton[accent="ghost"]:pressed {
    background-color: #182030;
}

QPushButton[accent="ghost"]:disabled {
    color: #525E75;
}

QCheckBox {
    spacing: 9px;
    color: #DCE4F2;
    background: transparent;
}

QCheckBox:disabled {
    color: #637089;
}

QCheckBox::indicator {
    width: 17px;
    height: 17px;
    border-radius: 5px;
    background-color: #121723;
    border: 1px solid #35435F;
}

QCheckBox::indicator:hover {
    border-color: #5EEFF8;
}

QCheckBox::indicator:checked {
    background-color: #1899B0;
    border-color: #4BD6EA;
}

QCheckBox::indicator:disabled {
    background-color: #121620;
    border-color: #20283A;
}

QListWidget {
    padding: 4px;
    outline: none;
}

QListWidget::item {
    border-radius: 6px;
    padding: 6px 8px;
    color: #DCE4F2;
}

QListWidget::item:hover {
    background-color: #1B2335;
}

QListWidget::item:selected {
    background-color: #1B3B4D;
    color: #FFFFFF;
}

QScrollBar:vertical {
    background: transparent;
    width: 7px;
    margin: 2px;
}

QScrollBar::handle:vertical {
    background: rgba(145, 165, 200, 0.28);
    border-radius: 3px;
    min-height: 24px;
}

QScrollBar::handle:vertical:hover {
    background: rgba(110, 234, 243, 0.45);
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
    height: 0px;
}

QScrollBar:horizontal {
    height: 7px;
    background: transparent;
    margin: 2px;
}

QScrollBar::handle:horizontal {
    background: rgba(145, 165, 200, 0.28);
    border-radius: 3px;
    min-width: 24px;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: transparent;
    width: 0px;
}

QMenu {
    background-color: #161C2A;
    border: 1px solid #2A3650;
    border-radius: 10px;
    padding: 6px;
    color: #E7EDF7;
}

QMenu::item {
    padding: 7px 26px 7px 14px;
    border-radius: 6px;
}

QMenu::item:selected {
    background-color: #1C354A;
    color: #F4FAFC;
}

QMenu::separator {
    height: 1px;
    background: #253048;
    margin: 5px 8px;
}

QToolTip {
    background-color: #1A2233;
    border: 1px solid #304060;
    color: #E7EDF7;
    padding: 4px 8px;
    border-radius: 6px;
}
)QSS";
}

} // namespace

void Theme::install(QApplication& app)
{
    if (auto* style = QStyleFactory::create(QStringLiteral("Fusion")))
        app.setStyle(style);

    QFont font(QStringLiteral("Segoe UI Variable Text"), 10);
    font.setFamilies({QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI"), QStringLiteral("sans-serif")});
    app.setFont(font);

    QPalette palette;
    const QColor canvas(QStringLiteral("#0F131D"));
    const QColor surface(QStringLiteral("#171D2B"));
    const QColor field(QStringLiteral("#121723"));
    const QColor text(QStringLiteral("#E7EDF7"));
    const QColor muted(QStringLiteral("#8997B3"));
    const QColor accent(QStringLiteral("#5EEFF8"));
    const QColor selection(QStringLiteral("#1F5B70"));

    palette.setColor(QPalette::Window, canvas);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, field);
    palette.setColor(QPalette::AlternateBase, surface);
    palette.setColor(QPalette::ToolTipBase, surface);
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, surface);
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::BrightText, Qt::white);
    palette.setColor(QPalette::Link, accent);
    palette.setColor(QPalette::LinkVisited, accent);
    palette.setColor(QPalette::Highlight, selection);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#64728D")));
    palette.setColor(QPalette::Mid, QColor(QStringLiteral("#2A3650")));
    palette.setColor(QPalette::Dark, muted);
    app.setPalette(palette);

    app.setStyleSheet(QString::fromLatin1(stylesheet()));
}

void Theme::styleWindow(QWidget* window)
{
    if (!window) return;
    window->setProperty("surface", QStringLiteral("window"));
#ifdef _WIN32
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return;
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    const DWORD corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    const COLORREF caption = RGB(0x0F, 0x13, 0x1D);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    const COLORREF border = RGB(0x2A, 0x35, 0x4E);
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
#endif
}

QWidget* Theme::makeHeader(const QString& title, const QString& subtitle, QWidget* trailing)
{
    auto* container = new QWidget;
    auto* row = new QHBoxLayout(container);
    row->setContentsMargins(0, 0, 0, 2);
    row->setSpacing(12);

    row->addWidget(new VisorBadge(36), 0, Qt::AlignVCenter);

    auto* texts = new QVBoxLayout;
    texts->setContentsMargins(0, 0, 0, 0);
    texts->setSpacing(1);
    auto* titleLabel = new QLabel(title);
    setRole(titleLabel, "title");
    texts->addWidget(titleLabel);
    if (!subtitle.isEmpty()) {
        auto* subtitleLabel = new QLabel(subtitle);
        setRole(subtitleLabel, "subtitle");
        subtitleLabel->setWordWrap(true);
        texts->addWidget(subtitleLabel);
    }
    row->addLayout(texts, 1);

    if (trailing) row->addWidget(trailing, 0, Qt::AlignVCenter);
    return container;
}

QFrame* Theme::makeCard(const QString& sectionTitle, QVBoxLayout** outLayout, QLabel** outTitle)
{
    auto* card = new QFrame;
    card->setProperty("card", QStringLiteral("true"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 14);
    layout->setSpacing(10);

    if (!sectionTitle.isEmpty() || outTitle) {
        auto* label = new QLabel(sectionTitle.toUpper());
        setRole(label, "section");
        layout->addWidget(label);
        if (outTitle) *outTitle = label;
    }
    if (outLayout) *outLayout = layout;
    return card;
}

void Theme::setRole(QWidget* widget, const char* role)
{
    widget->setProperty("role", QString::fromLatin1(role));
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

void Theme::setAccent(QWidget* widget, const char* accent)
{
    widget->setProperty("accent", QString::fromLatin1(accent));
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}
