#pragma once

#include <optional>

namespace makeskin::autofit {

struct Point2D {
    double x = 0.0;
    double y = 0.0;
};

enum class MeasurementSource {
    PhotoLandmark,
    UserEntered
};

enum class Confidence {
    Low,
    Medium,
    High
};

struct Observation {
    double value = 0.0;
    MeasurementSource source = MeasurementSource::PhotoLandmark;
    Confidence confidence = Confidence::Low;
};

class PhotoMeasurement
{
public:
    // The user marks crown and floor/sole on a full-body photo.
    // Returns no calibration for invalid height or coincident/reversed points.
    static std::optional<double> centimetresPerPixel(
        double knownHeightCm, Point2D crown, Point2D floor);

    static std::optional<double> distanceInCentimetres(
        Point2D a, Point2D b, double centimetresPerPixel);

    // A dimensionless ratio, useful when a close-up has no physical scale.
    static std::optional<double> normalizedRatio(
        double numeratorPixels, double referencePixels);

    // Convert normalized image coordinates to a pixel-space distance.
    static std::optional<double> normalizedDistancePixels(
        Point2D a, Point2D b, double imageWidth, double imageHeight);

    // Compare two distances in the same image, e.g. shoulder width / body height.
    static std::optional<double> distanceRatio(
        Point2D a, Point2D b, Point2D referenceA, Point2D referenceB,
        double imageWidth, double imageHeight);

    // Direct tape measurements outrank photo estimates for the same dimension.
    static std::optional<Observation> preferredObservation(
        const std::optional<Observation> &photo,
        const std::optional<Observation> &userEntered);
};

} // namespace makeskin::autofit
