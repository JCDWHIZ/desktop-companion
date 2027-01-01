// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "app/VoiceInput.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTimer>

#include <cassert>
#include <iostream>

// Without arguments only what needs no model. To try real speech, download the
// model in the assistant settings once and give a 16 kHz mono WAV file and a
// word that must be recognised:
//
//   VoiceInputTests speech.wav water
//
// "VoiceInputTests --download" tries the real 60 MB download in a folder of its own.
int main(int argc, char* argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("JCDWHIZ"));
    QCoreApplication::setApplicationName(QStringLiteral("DesktopCompanion"));
    QCoreApplication application(argc, argv);

    if (argc == 2 && qstrcmp(argv[1], "--download") == 0) {
        QCoreApplication::setApplicationName(QStringLiteral("DesktopCompanionDownloadTest"));
        assert(!VoiceInput::hasModel());
        VoiceInput voice;
        QString result = QStringLiteral("nothing");
        QObject::connect(&voice, &VoiceInput::downloadFinished, &application, [&](const QString& problem) {
            result = problem;
            application.quit();
        });
        voice.downloadModel();
        application.exec();
        std::cout << "download: " << (result.isEmpty() ? "complete and correct" : result.toStdString()) << '\n';
        assert(result.isEmpty() && VoiceInput::hasModel());
        const bool removed = VoiceInput::removeModel();
        assert(removed);
        return 0;
    }

    VoiceInput voice;
    QString text, problem;
    QObject::connect(&voice, &VoiceInput::recognized, [&text](const QString& t) { text = t; });
    QObject::connect(&voice, &VoiceInput::failed, [&problem](const QString& p) { problem = p; });

    // Silence never reaches the recogniser, which would invent words.
    voice.recognize(QByteArray(Microphone::sampleRate * 4, '\0'), false);
    assert(!problem.isEmpty() && text.isEmpty());
    voice.recognize({}, false);
    assert(text.isEmpty());

    if (argc == 3) {
        assert(VoiceInput::isSupported() && VoiceInput::hasModel());
        QFile file(QString::fromLocal8Bit(argv[1]));
        const bool opened = file.open(QIODevice::ReadOnly);
        assert(opened);
        const auto wav = file.readAll();
        problem.clear();
        QElapsedTimer timer;
        timer.start();
        voice.recognize(wav.mid(wav.indexOf("data") + 8), false);
        // Really wait: a busy loop would take a processor away from the recogniser.
        QEventLoop loop;
        QObject::connect(&voice, &VoiceInput::recognized, &loop, &QEventLoop::quit);
        QObject::connect(&voice, &VoiceInput::failed, &loop, &QEventLoop::quit);
        QTimer::singleShot(60000, &loop, &QEventLoop::quit);
        loop.exec();
        std::cout << timer.elapsed() << " ms: " << text.toStdString() << problem.toStdString() << '\n';
        assert(text.contains(QString::fromLocal8Bit(argv[2]), Qt::CaseInsensitive));
    }
    std::cout << "VoiceInputTests passed\n";
    return 0;
}
