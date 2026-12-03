#pragma once

#include "PhotoMeasurement.h"

#include <optional>

namespace makeskin::autofit {

struct SliderCalibration {
    double minimumMeasurement = 0.0;
    double neutralMeasurement = 0.0;
    double maximumMeasurement = 0.0;
    int minimumValue = 0;
    int neutralValue = 50;
    int maximumValue = 100;
};

struct SliderProposal {
    int value = 50;
    Confidence confidence = Confidence::Low;
};

class MorphParameterSolver
{
public:
    // Piecewise-linear mapping around the neutral measurement.
    // Returns no proposal for invalid or degenerate calibration.
    static std::optional<SliderProposal> propose(
        double measurement,
        Confidence confidence,
        const SliderCalibration &calibration);
};

} // namespace makeskin::autofit
