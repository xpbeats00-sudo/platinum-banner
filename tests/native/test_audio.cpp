// Procedural sound synthesis tests (no audio device needed).
#include "pb/audio.h"
#include "pb_test.h"

using namespace pb::audio;

PB_TEST(synth_effects_are_audible_bounded_and_deterministic) {
    const Effect all[] = {Effect::ShotLight, Effect::ShotHeavy, Effect::ShotScatter, Effect::Hit, Effect::Kill,
                          Effect::PlayerHurt, Effect::Objective, Effect::MissionComplete, Effect::Reload};
    for (Effect e : all) {
        const SoundBuffer a = synthesize(e, 7, 48000);
        const SoundBuffer b = synthesize(e, 7, 48000);
        PB_CHECK(a.sampleRate == 48000);
        PB_CHECK(a.seconds() > 0.05 && a.seconds() < 2.0);
        PB_CHECK(peak(a) > 2000);           // clearly audible
        PB_CHECK(peak(a) <= 30000);         // headroom kept, never clips
        PB_CHECK(a.samples == b.samples);   // same seed, same sound
    }
    // Noise-based effects vary with the seed; tonal ones need not.
    PB_CHECK(synthesize(Effect::ShotLight, 1).samples != synthesize(Effect::ShotLight, 2).samples);
    // Sample rate scales the length.
    PB_CHECK(synthesize(Effect::Hit, 1, 24000).samples.size() * 2 == synthesize(Effect::Hit, 1, 48000).samples.size());
}
