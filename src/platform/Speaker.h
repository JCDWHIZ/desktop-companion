#pragma once

#include <QString>

#include <memory>

// Reads text aloud with the voice chosen in Windows. Works offline.
class Speaker final {
public:
    Speaker();
    ~Speaker();

    void say(const QString& text);
    void stop();

private:
    struct Voice;
    std::unique_ptr<Voice> voice_;
};
