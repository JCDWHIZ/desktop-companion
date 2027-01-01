#include "platform/Speaker.h"

#ifdef _WIN32
#include <Windows.h>
#include <sapi.h>

struct Speaker::Voice {
    ISpVoice* voice{};
    ~Voice() { if (voice) voice->Release(); }
};

Speaker::Speaker() = default;
Speaker::~Speaker() { stop(); }

void Speaker::say(const QString& text)
{
    if (!voice_) {
        // Qt has already prepared COM on this thread.
        auto voice = std::make_unique<Voice>();
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void**>(&voice->voice)))) return;
        voice_ = std::move(voice);
    }
    // The text comes from a model: never treat it as speech markup.
    voice_->voice->Speak(reinterpret_cast<LPCWSTR>(text.utf16()), SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr);
}

void Speaker::stop()
{
    if (voice_) voice_->voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
}
#else
struct Speaker::Voice {};
Speaker::Speaker() = default;
Speaker::~Speaker() = default;
void Speaker::say(const QString&) {}
void Speaker::stop() {}
#endif
