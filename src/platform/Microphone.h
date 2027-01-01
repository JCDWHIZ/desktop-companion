#pragma once

#include <QByteArray>

#include <memory>

// Records from the default microphone between start() and stop(), into memory.
// The microphone is open only in between, and Windows shows that it is.
class Microphone final {
public:
    static constexpr int sampleRate = 16000;
    static constexpr int maxSeconds = 60;

    Microphone();
    ~Microphone();

    [[nodiscard]] bool start();
    [[nodiscard]] bool isRecording() const noexcept;
    // 16-bit mono samples. Recording ends by itself after maxSeconds.
    [[nodiscard]] QByteArray stop();

private:
    struct Device;
    std::unique_ptr<Device> device_;
};
