#include "MorphParameterSolver.h"

#include <algorithm>
#include <cmath>

namespace makeskin::autofit {

std::optional<SliderProposal> MorphParameterSolver::propose(
    double measurement,
    Confidence confidence,
    const SliderCalibration &calibration)
{
    if (!std::isfinite(measurement) ||
        !std::isfinite(calibration.minimumMeasurement) ||
        !std::isfinite(calibration.neutralMeasurement) ||
        !std::isfinite(calibration.maximumMeasurement) ||
        calibration.minimumMeasurement >= calibration.neutralMeasurement ||
        calibration.neutralMeasurement >= calibration.maximumMeasurement ||
        calibration.minimumValue > calibration.neutralValue ||
        calibration.neutralValue > calibration.maximumValue)
        return std::nullopt;

    double mapped = static_cast<double>(calibration.neutralValue);
    if (measurement < calibration.neutralMeasurement) {
        const double t = (measurement - calibration.minimumMeasurement) /
                         (calibration.neutralMeasurement - calibration.minimumMeasurement);
        mapped = calibration.minimumValue +
                 std::clamp(t, 0.0, 1.0) *
                 (calibration.neutralValue - calibration.minimumValue);
    } else {
        const double t = (measurement - calibration.neutralMeasurement) /
                         (calibration.maximumMeasurement - calibration.neutralMeasurement);
        mapped = calibration.neutralValue +
                 std::clamp(t, 0.0, 1.0) *
                 (calibration.maximumValue - calibration.neutralValue);
    }

    return SliderProposal{
        static_cast<int>(std::lround(mapped)),
        confidence
    };
}

} // namespace makeskin::autofit
