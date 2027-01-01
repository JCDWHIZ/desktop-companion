#pragma once

#include "platform/Microphone.h"

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>

class QNetworkReply;

// Turns speech into text on this computer with whisper.cpp. It runs as a program
// of its own for a second or two, so its memory is free again afterwards. The
// recording is handed over directly and never written to disk.
class VoiceInput final : public QObject {
    Q_OBJECT

public:
    explicit VoiceInput(QObject* parent = nullptr);
    ~VoiceInput() override;

    static constexpr int modelMegabytes = 60;

    [[nodiscard]] static bool isSupported();        // the recogniser came with this copy
    [[nodiscard]] static bool hasModel();
    [[nodiscard]] static bool removeModel();
    // The only download the companion ever makes, and only when asked to.
    void downloadModel();
    void cancelDownload();
    [[nodiscard]] bool isDownloading() const { return !download_.isNull(); }

    [[nodiscard]] bool isListening() const { return microphone_.isRecording(); }
    void listen();
    void finish(bool detectLanguage);
    void cancel();
    // 16 kHz, 16-bit mono.
    void recognize(const QByteArray& samples, bool detectLanguage);

signals:
    void listeningChanged(bool listening);
    void recognized(const QString& text);
    void failed(const QString& message);
    void timeIsUp();
    void downloadProgress(int percent);
    void downloadFinished(const QString& problem);  // empty if it worked

private:
    void endDownload(const QString& problem);

    Microphone microphone_;
    QTimer limit_;
    QPointer<QProcess> process_;
    QNetworkAccessManager network_;
    QPointer<QNetworkReply> download_;
    QFile partial_;
    QCryptographicHash hash_{QCryptographicHash::Sha256};
};
