#include "autofit/MorphParameterSolver.h"
#include "autofit/PhotoMeasurement.h"

#include <cmath>
#include <iostream>

using namespace makeskin::autofit;

static bool check(bool condition, const char *message)
{
    if (!condition) std::cerr << "FAILED: " << message << '\n';
    return condition;
}

int main()
{
    const auto scale = PhotoMeasurement::centimetresPerPixel(
        180.0, {100.0, 20.0}, {100.0, 920.0});
    if (!check(scale && std::abs(*scale - 0.2) < 1e-9,
               "height calibration uses known height / pixel height")) return 1;

    const auto width = PhotoMeasurement::distanceInCentimetres(
        {100.0, 300.0}, {300.0, 300.0}, *scale);
    if (!check(width && std::abs(*width - 40.0) < 1e-9,
               "pixel distance converts to centimetres")) return 1;

    const auto ratio = PhotoMeasurement::normalizedRatio(80.0, 160.0);
    if (!check(ratio && std::abs(*ratio - 0.5) < 1e-9,
               "normalized ratio is dimensionless")) return 1;

    const auto widthHeightRatio = PhotoMeasurement::distanceRatio(
        {0.3, 0.1}, {0.7, 0.1}, {0.5, 0.1}, {0.5, 0.9}, 1000.0, 2000.0);
    if (!check(widthHeightRatio && std::abs(*widthHeightRatio - 0.25) < 1e-9,
               "normalized landmarks account for image aspect ratio")) return 1;
    if (!check(!PhotoMeasurement::normalizedDistancePixels(
                   {-0.1, 0.5}, {0.5, 0.5}, 100.0, 100.0),
               "out-of-range normalized landmark is rejected")) return 1;

    if (!check(!PhotoMeasurement::centimetresPerPixel(
                   0.0, {0.0, 0.0}, {0.0, 100.0}),
               "zero height is rejected")) return 1;
    if (!check(!PhotoMeasurement::normalizedRatio(10.0, 0.0),
               "zero reference dimension is rejected")) return 1;
    if (!check(!PhotoMeasurement::centimetresPerPixel(
                   180.0, {0.0, 100.0}, {0.0, 20.0}),
               "floor above crown is rejected")) return 1;

    const Observation photo{72.0, MeasurementSource::PhotoLandmark, Confidence::Medium};
    const Observation tape{70.0, MeasurementSource::UserEntered, Confidence::High};
    const auto preferred = PhotoMeasurement::preferredObservation(photo, tape);
    if (!check(preferred && preferred->value == 70.0,
               "direct user measurement takes precedence over photo estimate")) return 1;

    const SliderCalibration calibration{0.8, 1.0, 1.2, 0, 50, 100};
    const auto low = MorphParameterSolver::propose(0.8, Confidence::High, calibration);
    const auto neutral = MorphParameterSolver::propose(1.0, Confidence::High, calibration);
    const auto high = MorphParameterSolver::propose(1.2, Confidence::High, calibration);
    const auto clamped = MorphParameterSolver::propose(1.5, Confidence::Low, calibration);
    if (!check(low && low->value == 0, "minimum anchor maps to slider minimum")) return 1;
    if (!check(neutral && neutral->value == 50, "neutral anchor maps to 50")) return 1;
    if (!check(high && high->value == 100, "maximum anchor maps to slider maximum")) return 1;
    if (!check(clamped && clamped->value == 100, "values clamp at slider maximum")) return 1;
    if (!check(!MorphParameterSolver::propose(
                   1.0, Confidence::High, {1.0, 1.0, 1.0, 0, 50, 100}),
               "degenerate calibration is rejected")) return 1;

    return 0;
}
