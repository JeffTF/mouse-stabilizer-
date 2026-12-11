#include "Stabilizer.h"
#include <algorithm>
#include <cmath>

double Stabilizer::LowPass(double sample, double& state, bool& initialized, double cutoff, double dt) {
    if (!initialized) { state = sample; initialized = true; return sample; }
    const double tau = 1.0 / (2.0 * 3.141592653589793 * std::max(0.01, cutoff));
    const double alpha = dt / (tau + dt);
    state += alpha * (sample - state);
    return state;
}

PointDelta Stabilizer::Process(double dx, double dy, double dt, const Settings& s) {
    dt = std::clamp(dt, 0.00005, 0.050);
    // Slower motion gets a lower cutoff (more smoothing); fast motion stays responsive.
    const double strength = s.smoothing / 100.0;
    const double response = 0.25 + s.responsiveness / 100.0 * 3.0;
    const double beta = s.adaptive ? (0.001 + response * 0.020) : 0.0;
    const double baseCutoff = 1.2 + (1.0 - strength) * 18.0;
    double vx, vy;
    if (!derivativeInitialized_) {
        derivX_ = dx / dt; derivY_ = dy / dt; derivativeInitialized_ = true;
        vx = derivX_; vy = derivY_;
    } else {
        vx = LowPass(dx / dt, derivX_, derivativeInitialized_, 1.0, dt);
        vy = LowPass(dy / dt, derivY_, derivativeInitialized_, 1.0, dt);
    }
    const double cutoff = baseCutoff + beta * std::hypot(vx, vy);
    PointDelta out{LowPass(dx, filteredX_, initialized_, cutoff, dt), LowPass(dy, filteredY_, initialized_, cutoff, dt)};
    // Soft dead-zone: attenuate only the smallest deltas, never discard them permanently.
    const double threshold = 0.02 + (s.jitter / 100.0) * 0.42;
    const double magnitude = std::hypot(out.x, out.y);
    if (magnitude < threshold && magnitude > 0.000001) {
        const double blend = 0.20 + 0.80 * (magnitude / threshold);
        out.x *= blend; out.y *= blend;
    }
    carryX_ += out.x; carryY_ += out.y;
    PointDelta emitted{std::trunc(carryX_), std::trunc(carryY_)};
    carryX_ -= emitted.x; carryY_ -= emitted.y;
    return emitted;
}

void Stabilizer::Reset() { filteredX_=filteredY_=derivX_=derivY_=carryX_=carryY_=0; initialized_=derivativeInitialized_=false; }
