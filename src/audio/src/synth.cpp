// Procedural placeholder sound effects: noise bursts and tones with simple
// envelopes. Original, generated at run time.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "pb/audio.h"

namespace pb::audio {
namespace {

constexpr double kTau = 6.283185307179586;

class Noise {
public:
    explicit Noise(std::uint32_t seed) : s_(seed ? seed : 0x1234567u) {}
    double next() {  // [-1, 1)
        s_ ^= s_ << 13;
        s_ ^= s_ >> 17;
        s_ ^= s_ << 5;
        return static_cast<double>(s_) / 2147483648.0 - 1.0;
    }

private:
    std::uint32_t s_;
};

struct Builder {
    int rate;
    std::vector<double> mix;
    explicit Builder(int r, double seconds) : rate(r), mix(static_cast<std::size_t>(seconds * r), 0.0) {}

    // Low-passed noise burst with exponential decay.
    void noise(Noise& n, double start, double length, double gain, double decay, double cutoff) {
        const double a = std::exp(-kTau * cutoff / rate);
        double lp = 0;
        const auto s0 = static_cast<std::size_t>(start * rate);
        const auto len = static_cast<std::size_t>(length * rate);
        for (std::size_t i = 0; i < len && s0 + i < mix.size(); ++i) {
            const double t = static_cast<double>(i) / rate;
            lp = lp * a + n.next() * (1.0 - a);
            mix[s0 + i] += lp * gain * std::exp(-t * decay) * 3.0;
        }
    }
    // Sine sweep from f0 to f1 with an attack/decay envelope.
    void tone(double start, double length, double f0, double f1, double gain, double decay) {
        const auto s0 = static_cast<std::size_t>(start * rate);
        const auto len = static_cast<std::size_t>(length * rate);
        double phase = 0;
        for (std::size_t i = 0; i < len && s0 + i < mix.size(); ++i) {
            const double t = static_cast<double>(i) / rate;
            const double f = f0 + (f1 - f0) * (t / length);
            phase += kTau * f / rate;
            const double attack = std::min(1.0, t / 0.004);
            mix[s0 + i] += std::sin(phase) * gain * attack * std::exp(-t * decay);
        }
    }
    SoundBuffer finish() const {
        SoundBuffer b;
        b.sampleRate = rate;
        b.samples.resize(mix.size());
        for (std::size_t i = 0; i < mix.size(); ++i) {
            // Soft clip, then scale to 16-bit with headroom.
            const double v = std::tanh(mix[i]);
            b.samples[i] = static_cast<std::int16_t>(std::lround(v * 30000.0));
        }
        return b;
    }
};

}  // namespace

SoundBuffer synthesize(Effect e, std::uint32_t seed, int rate) {
    Noise n(seed);
    switch (e) {
        case Effect::ShotLight: {
            Builder b(rate, 0.18);
            b.noise(n, 0, 0.18, 0.9, 28, 5000);
            b.tone(0, 0.06, 180, 60, 0.6, 40);
            return b.finish();
        }
        case Effect::ShotHeavy: {
            Builder b(rate, 0.45);
            b.noise(n, 0, 0.45, 1.0, 9, 2500);
            b.tone(0, 0.2, 110, 40, 0.8, 14);
            return b.finish();
        }
        case Effect::ShotScatter: {
            Builder b(rate, 0.35);
            b.noise(n, 0, 0.35, 1.0, 12, 3500);
            b.noise(n, 0.004, 0.2, 0.5, 20, 8000);
            return b.finish();
        }
        case Effect::Hit: {
            Builder b(rate, 0.08);
            b.tone(0, 0.08, 1400, 900, 0.35, 45);
            return b.finish();
        }
        case Effect::Kill: {
            Builder b(rate, 0.3);
            b.tone(0, 0.12, 700, 700, 0.4, 18);
            b.tone(0.1, 0.18, 1050, 1050, 0.4, 14);
            return b.finish();
        }
        case Effect::PlayerHurt: {
            Builder b(rate, 0.25);
            b.noise(n, 0, 0.25, 0.6, 14, 900);
            b.tone(0, 0.2, 220, 140, 0.4, 12);
            return b.finish();
        }
        case Effect::Objective: {
            Builder b(rate, 0.6);
            b.tone(0, 0.2, 523, 523, 0.35, 6);
            b.tone(0.15, 0.2, 659, 659, 0.35, 6);
            b.tone(0.3, 0.3, 784, 784, 0.35, 5);
            return b.finish();
        }
        case Effect::MissionComplete: {
            Builder b(rate, 1.4);
            const double notes[] = {392, 523, 659, 784, 1047};
            for (int i = 0; i < 5; ++i) b.tone(i * 0.16, 0.6, notes[i], notes[i], 0.3, 3);
            return b.finish();
        }
        case Effect::Reload: {
            Builder b(rate, 0.25);
            b.noise(n, 0, 0.03, 0.5, 60, 6000);
            b.noise(n, 0.14, 0.04, 0.6, 50, 4000);
            return b.finish();
        }
    }
    return {};
}

int peak(const SoundBuffer& b) {
    int p = 0;
    for (std::int16_t s : b.samples) p = std::max(p, std::abs(static_cast<int>(s)));
    return p;
}

}  // namespace pb::audio
