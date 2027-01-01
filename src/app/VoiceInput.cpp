#include "app/VoiceInput.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QtEndian>

#include <algorithm>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {
// Whisper "base", compressed, all languages. Fixed by its checksum.
const auto modelAddress = u"https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base-q5_1.bin"_s;
constexpr auto modelChecksum = "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898";
constexpr qint64 modelBytes = 59707625;

QString modelPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(u"models/ggml-base-q5_1.bin"_s);
}

QString recognizerPath()
{
    const auto here = QCoreApplication::applicationDirPath();
    // Next to an installed copy; shared by the builds in a source folder.
    for (const auto& path : {here + u"/whisper/whisper-cli.exe"_s, here + u"/../whisper/whisper-cli.exe"_s})
        if (QFileInfo::exists(path)) return QDir::cleanPath(path);
    return {};
}

QByteArray wavFile(const QByteArray& samples)
{
    QByteArray header(44, '\0');
    auto* h = header.data();
    const auto size = static_cast<quint32>(samples.size());
    const auto text = [h](int at, const char* what) { std::copy_n(what, 4, h + at); };
    text(0, "RIFF"); qToLittleEndian<quint32>(36 + size, h + 4);
    text(8, "WAVE"); text(12, "fmt ");
    qToLittleEndian<quint32>(16, h + 16);
    qToLittleEndian<quint16>(1, h + 20);
    qToLittleEndian<quint16>(1, h + 22);
    qToLittleEndian<quint32>(Microphone::sampleRate, h + 24);
    qToLittleEndian<quint32>(Microphone::sampleRate * 2, h + 28);
    qToLittleEndian<quint16>(2, h + 32);
    qToLittleEndian<quint16>(16, h + 34);
    text(36, "data"); qToLittleEndian<quint32>(size, h + 40);
    return header + samples;
}

// Whisper invents words when it is given silence.
bool isSilent(const QByteArray& samples)
{
    int loud = 0;
    for (qsizetype i = 0; i + 1 < samples.size(); i += 2)
        if (std::abs(int{qFromLittleEndian<qint16>(samples.constData() + i)}) > 500) ++loud;
    return loud < Microphone::sampleRate / 50;
}
} // namespace

VoiceInput::VoiceInput(QObject* parent) : QObject(parent)
{
    limit_.setSingleShot(true);
    limit_.setInterval(Microphone::maxSeconds * 1000);
    connect(&limit_, &QTimer::timeout, this, &VoiceInput::timeIsUp);
}

VoiceInput::~VoiceInput()
{
    cancelDownload();
    if (process_) {
        process_->disconnect(this);
        process_->kill();
        process_->waitForFinished(1000);
    }
}

bool VoiceInput::isSupported() { return !recognizerPath().isEmpty(); }
bool VoiceInput::hasModel() { return QFileInfo(modelPath()).size() == modelBytes; }
bool VoiceInput::removeModel() { return QFile::remove(modelPath()); }

void VoiceInput::listen()
{
    if (process_ || isListening()) return;
    if (!microphone_.start()) {
        emit failed(tr("I can't use the microphone. Is one connected, and are desktop apps allowed to use it in the Windows privacy settings?"));
        return;
    }
    limit_.start();
    emit listeningChanged(true);
}

void VoiceInput::finish(bool detectLanguage)
{
    if (!isListening()) return;
    limit_.stop();
    const auto samples = microphone_.stop();
    emit listeningChanged(false);
    recognize(samples, detectLanguage);
}

void VoiceInput::cancel()
{
    limit_.stop();
    if (isListening()) {
        static_cast<void>(microphone_.stop());
        emit listeningChanged(false);
    }
    if (process_) {
        process_->disconnect(this);
        connect(process_, &QProcess::finished, process_, &QObject::deleteLater);
        process_->kill();
        process_.clear();
    }
}

void VoiceInput::recognize(const QByteArray& samples, bool detectLanguage)
{
    if (process_) return;
    if (isSilent(samples)) {
        emit failed(tr("I didn't hear anything."));
        return;
    }
    const double seconds = samples.size() / 2.0 / Microphone::sampleRate;
    QStringList arguments{
        u"-m"_s, QDir::toNativeSeparators(modelPath()), u"-f"_s, u"-"_s, u"-otxt"_s, u"-nt"_s, u"-np"_s,
        u"-bs"_s, u"1"_s, u"-bo"_s, u"1"_s,
        u"-t"_s, QString::number(std::clamp(QThread::idealThreadCount(), 1, 4)),
        u"-l"_s, detectLanguage ? u"auto"_s : QLocale::languageToCode(QLocale::system().language(), QLocale::ISO639Part1),
    };
    // Whisper always works on 30 seconds. Shorter speech needs only part of that.
    if (seconds < 18) arguments << u"-ac"_s << QString::number(seconds < 8 ? 512 : 1024);

    process_ = new QProcess(this);
    connect(process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const auto text = QString::fromUtf8(process_->readAllStandardOutput()).simplified();
        process_->deleteLater();
        process_.clear();
        static const QRegularExpression onlySounds(u"^(\\s*[\\[(][^\\])]*[\\])])*\\s*$"_s);    // "[BLANK_AUDIO]", "(music)"
        if (status != QProcess::NormalExit || code != 0) emit failed(tr("Speech recognition did not work."));
        else if (onlySounds.match(text).hasMatch()) emit failed(tr("I didn't catch that."));
        else emit recognized(text);
    });
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;       // the others end in finished()
        process_->deleteLater();
        process_.clear();
        emit failed(tr("Speech recognition could not be started."));
    });
    auto* process = process_.data();
    QTimer::singleShot(90'000, process, [process] { process->kill(); });
    process->start(recognizerPath(), arguments);
    process->write(wavFile(samples));
    process->closeWriteChannel();
}

void VoiceInput::downloadModel()
{
    if (download_) return;
    QDir().mkpath(QFileInfo(modelPath()).path());
    partial_.setFileName(modelPath() + ".part"_L1);
    if (!partial_.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit downloadFinished(tr("The file could not be written."));
        return;
    }
    hash_.reset();
    QNetworkRequest request{QUrl(modelAddress)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(60'000);
    download_ = network_.get(request);
    connect(download_, &QNetworkReply::readyRead, this, [this] {
        const auto bytes = download_->readAll();
        hash_.addData(bytes);
        if (partial_.write(bytes) != bytes.size()) endDownload(tr("The file could not be written. Is the disk full?"));
        else if (partial_.size() > modelBytes) endDownload(tr("The download is not the expected file."));
        else emit downloadProgress(static_cast<int>(partial_.size() * 100 / modelBytes));
    });
    connect(download_, &QNetworkReply::finished, this, [this] {
        if (download_->error() != QNetworkReply::NoError) endDownload(tr("The download failed. Please check the internet connection and try again."));
        else if (hash_.result().toHex() != modelChecksum) endDownload(tr("The download is damaged. Please try again."));
        else endDownload({});
    });
}

void VoiceInput::cancelDownload()
{
    if (download_) endDownload(tr("Cancelled."));
}

void VoiceInput::endDownload(const QString& problem)
{
    auto* download = download_.data();
    download_.clear();
    download->disconnect(this);
    download->abort();
    download->deleteLater();
    partial_.close();
    auto result = problem;
    if (result.isEmpty()) {
        QFile::remove(modelPath());
        if (!partial_.rename(modelPath())) result = tr("The file could not be written.");
    }
    if (!result.isEmpty()) partial_.remove();
    emit downloadFinished(result);
}
