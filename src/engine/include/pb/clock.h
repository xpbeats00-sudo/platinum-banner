// Platinum Banner - frame timing.
// Rendering runs at an unlocked rate; simulation advances in fixed steps and
// the renderer interpolates with alpha(). This keeps gameplay deterministic
// and independent of display refresh rate.
#pragma once

namespace pb {

class FixedStepClock {
public:
    explicit FixedStepClock(double stepSeconds = 1.0 / 60.0, int maxStepsPerFrame = 8);

    // Feeds real elapsed time; returns how many fixed steps to simulate now.
    // Excess time beyond maxStepsPerFrame is dropped (no spiral of death).
    int advance(double frameSeconds);

    double step() const { return step_; }
    // Fraction [0, 1) of a step accumulated but not yet simulated.
    double alpha() const { return accumulator_ / step_; }
    unsigned long long totalSteps() const { return totalSteps_; }

private:
    double step_;
    int maxSteps_;
    double accumulator_ = 0.0;
    unsigned long long totalSteps_ = 0;
};

}  // namespace pb
