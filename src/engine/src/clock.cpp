#include "pb/clock.h"

namespace pb {

FixedStepClock::FixedStepClock(double stepSeconds, int maxStepsPerFrame)
    : step_(stepSeconds > 0.0 ? stepSeconds : 1.0 / 60.0),
      maxSteps_(maxStepsPerFrame > 0 ? maxStepsPerFrame : 1) {}

int FixedStepClock::advance(double frameSeconds) {
    if (frameSeconds < 0.0) frameSeconds = 0.0;
    accumulator_ += frameSeconds;
    int steps = 0;
    while (accumulator_ >= step_ && steps < maxSteps_) {
        accumulator_ -= step_;
        ++steps;
    }
    if (steps == maxSteps_ && accumulator_ >= step_) {
        // Fell too far behind (debugger pause, hitch): drop the backlog.
        accumulator_ = 0.0;
    }
    totalSteps_ += static_cast<unsigned long long>(steps);
    return steps;
}

}  // namespace pb
