#include "platform/Microphone.h"

#ifdef _WIN32
#include <Windows.h>
#include <mmsystem.h>

struct Microphone::Device {
    HWAVEIN handle{};
    WAVEHDR header{};
    QByteArray samples;
};

Microphone::Microphone() = default;
Microphone::~Microphone() { static_cast<void>(stop()); }

bool Microphone::isRecording() const noexcept { return device_ != nullptr; }

bool Microphone::start()
{
    if (device_) return true;
    auto device = std::make_unique<Device>();
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = sampleRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = sampleRate * 2;
    if (waveInOpen(&device->handle, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return false;
    // One buffer for the longest recording: nothing to refill, no thread needed.
    device->samples.resize(sampleRate * 2 * maxSeconds);
    device->header.lpData = device->samples.data();
    device->header.dwBufferLength = static_cast<DWORD>(device->samples.size());
    if (waveInPrepareHeader(device->handle, &device->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR
        || waveInAddBuffer(device->handle, &device->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR
        || waveInStart(device->handle) != MMSYSERR_NOERROR) {
        waveInReset(device->handle);
        waveInUnprepareHeader(device->handle, &device->header, sizeof(WAVEHDR));
        waveInClose(device->handle);
        return false;
    }
    device_ = std::move(device);
    return true;
}

QByteArray Microphone::stop()
{
    if (!device_) return {};
    const auto device = std::move(device_);
    waveInReset(device->handle);        // hands the buffer back with what was recorded
    const auto recorded = static_cast<qsizetype>(device->header.dwBytesRecorded);
    waveInUnprepareHeader(device->handle, &device->header, sizeof(WAVEHDR));
    waveInClose(device->handle);
    device->samples.truncate(recorded);
    return device->samples;
}
#else
struct Microphone::Device {};
Microphone::Microphone() = default;
Microphone::~Microphone() = default;
bool Microphone::start() { return false; }
bool Microphone::isRecording() const noexcept { return false; }
QByteArray Microphone::stop() { return {}; }
#endif
