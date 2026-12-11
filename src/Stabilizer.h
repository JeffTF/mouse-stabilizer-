#pragma once
#include "Settings.h"

struct PointDelta { double x = 0.0, y = 0.0; };

// One Euro low-pass filter with dead-zone blending and fractional output accounting.
class Stabilizer {
public:
    PointDelta Process(double dx, double dy, double dtSeconds, const Settings& settings);
    void Reset();
private:
    static double LowPass(double sample, double& state, bool& initialized, double cutoff, double dt);
    double filteredX_ = 0, filteredY_ = 0, derivX_ = 0, derivY_ = 0;
    bool initialized_ = false;
    bool derivativeInitialized_ = false;
    double carryX_ = 0, carryY_ = 0;
};
