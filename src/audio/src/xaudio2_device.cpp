#include <windows.h>

#include <objbase.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#include "pb/audio.h"
#include "pb/log.h"

namespace pb::audio {
namespace {

class NullDevice final : public AudioDevice {
public:
    explicit NullDevice(std::string why) : why_(std::move(why)) {}
    bool available() const override { return false; }
    std::string description() const override { return "silent (" + why_ + ")"; }
    bool play(std::shared_ptr<const SoundBuffer>, float, float) override { return false; }
    void update() override {}
    int activeVoices() const override { return 0; }
    void setMasterVolume(float) override {}

private:
    std::string why_;
};

class XAudio2Device final : public AudioDevice {
public:
    bool init(std::string& why) {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comInitialized_ = SUCCEEDED(co);
        HRESULT hr = XAudio2Create(&engine_, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (FAILED(hr)) {
            why = std::format("XAudio2Create failed (0x{:08X})", static_cast<unsigned>(hr));
            return false;
        }
        hr = engine_->CreateMasteringVoice(&master_);
        if (FAILED(hr)) {
            why = std::format("no audio output device (0x{:08X})", static_cast<unsigned>(hr));
            return false;
        }
        XAUDIO2_VOICE_DETAILS d{};
        master_->GetVoiceDetails(&d);
        channels_ = d.InputChannels;
        rate_ = d.InputSampleRate;
        return true;
    }

    ~XAudio2Device() override {
        for (Voice& v : voices_) {
            if (v.source) v.source->DestroyVoice();
        }
        voices_.clear();
        if (master_) master_->DestroyVoice();
        if (engine_) engine_->Release();
        if (comInitialized_) CoUninitialize();
    }

    bool available() const override { return true; }
    std::string description() const override {
        return std::format("XAudio2, {} channels at {} Hz", channels_, rate_);
    }

    bool play(std::shared_ptr<const SoundBuffer> sound, float volume, float pan) override {
        if (!sound || sound->samples.empty() || voices_.size() >= kMaxVoices) return false;
        WAVEFORMATEX fmt{};
        fmt.wFormatTag = WAVE_FORMAT_PCM;
        fmt.nChannels = 1;
        fmt.nSamplesPerSec = static_cast<DWORD>(sound->sampleRate);
        fmt.wBitsPerSample = 16;
        fmt.nBlockAlign = 2;
        fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        IXAudio2SourceVoice* src = nullptr;
        if (FAILED(engine_->CreateSourceVoice(&src, &fmt))) return false;

        // Equal-power pan of the mono source onto the first two outputs.
        const float p = std::clamp(pan, -1.0f, 1.0f);
        const float angle = (p + 1.0f) * 0.25f * 3.14159265f;
        std::vector<float> matrix(channels_, 0.0f);
        if (channels_ >= 2) {
            matrix[0] = std::cos(angle);
            matrix[1] = std::sin(angle);
        } else if (channels_ == 1) {
            matrix[0] = 1.0f;
        }
        src->SetOutputMatrix(master_, 1, channels_, matrix.data());
        src->SetVolume(std::clamp(volume, 0.0f, 1.0f));

        XAUDIO2_BUFFER buf{};
        buf.AudioBytes = static_cast<UINT32>(sound->samples.size() * sizeof(std::int16_t));
        buf.pAudioData = reinterpret_cast<const BYTE*>(sound->samples.data());
        buf.Flags = XAUDIO2_END_OF_STREAM;
        if (FAILED(src->SubmitSourceBuffer(&buf)) || FAILED(src->Start(0))) {
            src->DestroyVoice();
            return false;
        }
        // The buffer must outlive the voice; the slot keeps it alive.
        voices_.push_back({src, std::move(sound)});
        return true;
    }

    void update() override {
        std::erase_if(voices_, [](Voice& v) {
            XAUDIO2_VOICE_STATE st{};
            v.source->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if (st.BuffersQueued != 0) return false;
            v.source->DestroyVoice();
            return true;
        });
    }

    int activeVoices() const override { return static_cast<int>(voices_.size()); }
    void setMasterVolume(float v) override {
        if (master_) master_->SetVolume(std::clamp(v, 0.0f, 1.0f));
    }

private:
    static constexpr std::size_t kMaxVoices = 48;
    struct Voice {
        IXAudio2SourceVoice* source = nullptr;
        std::shared_ptr<const SoundBuffer> sound;
    };
    IXAudio2* engine_ = nullptr;
    IXAudio2MasteringVoice* master_ = nullptr;
    UINT32 channels_ = 0;
    UINT32 rate_ = 0;
    bool comInitialized_ = false;
    std::vector<Voice> voices_;
};

}  // namespace

std::unique_ptr<AudioDevice> AudioDevice::create() {
    auto dev = std::make_unique<XAudio2Device>();
    std::string why;
    if (dev->init(why)) {
        log::info("audio: {}", dev->description());
        return dev;
    }
    log::warn("audio disabled: {}", why);
    return std::make_unique<NullDevice>(why);
}

}  // namespace pb::audio
