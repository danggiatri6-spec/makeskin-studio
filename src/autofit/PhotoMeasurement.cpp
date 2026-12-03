#include "PhotoMeasurement.h"

#include <cmath>
#include <limits>

namespace makeskin::autofit {

std::optional<double> PhotoMeasurement::centimetresPerPixel(
    double knownHeightCm, Point2D crown, Point2D floor)
{
    if (!std::isfinite(knownHeightCm) || knownHeightCm <= 0.0 ||
        !std::isfinite(crown.x) || !std::isfinite(crown.y) ||
        !std::isfinite(floor.x) || !std::isfinite(floor.y))
        return std::nullopt;

    const double heightPixels = floor.y - crown.y;
    if (heightPixels <= std::numeric_limits<double>::epsilon())
        return std::nullopt;

    return knownHeightCm / heightPixels;
}

std::optional<double> PhotoMeasurement::distanceInCentimetres(
    Point2D a, Point2D b, double centimetresPerPixel)
{
    if (!std::isfinite(a.x) || !std::isfinite(a.y) ||
        !std::isfinite(b.x) || !std::isfinite(b.y) ||
        !std::isfinite(centimetresPerPixel) || centimetresPerPixel <= 0.0)
        return std::nullopt;

    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double result = std::hypot(dx, dy) * centimetresPerPixel;
    if (!std::isfinite(result)) return std::nullopt;
    return result;
}

std::optional<double> PhotoMeasurement::normalizedRatio(
    double numeratorPixels, double referencePixels)
{
    if (!std::isfinite(numeratorPixels) || numeratorPixels < 0.0 ||
        !std::isfinite(referencePixels) || referencePixels <= 0.0)
        return std::nullopt;

    const double result = numeratorPixels / referencePixels;
    if (!std::isfinite(result)) return std::nullopt;
    return result;
}

std::optional<double> PhotoMeasurement::normalizedDistancePixels(
    Point2D a, Point2D b, double imageWidth, double imageHeight)
{
    const auto validPoint = [](Point2D p) {
        return std::isfinite(p.x) && std::isfinite(p.y) &&
               p.x >= 0.0 && p.x <= 1.0 && p.y >= 0.0 && p.y <= 1.0;
    };
    if (!validPoint(a) || !validPoint(b) ||
        !std::isfinite(imageWidth) || imageWidth <= 0.0 ||
        !std::isfinite(imageHeight) || imageHeight <= 0.0)
        return std::nullopt;

    const double dx = (b.x - a.x) * imageWidth;
    const double dy = (b.y - a.y) * imageHeight;
    const double distance = std::hypot(dx, dy);
    if (!std::isfinite(distance)) return std::nullopt;
    return distance;
}

std::optional<double> PhotoMeasurement::distanceRatio(
    Point2D a, Point2D b, Point2D referenceA, Point2D referenceB,
    double imageWidth, double imageHeight)
{
    const auto numerator = normalizedDistancePixels(a, b, imageWidth, imageHeight);
    const auto denominator = normalizedDistancePixels(
        referenceA, referenceB, imageWidth, imageHeight);
    if (!numerator || !denominator || *denominator <= 0.0)
        return std::nullopt;
    return *numerator / *denominator;
}

std::optional<Observation> PhotoMeasurement::preferredObservation(
    const std::optional<Observation> &photo,
    const std::optional<Observation> &userEntered)
{
    if (userEntered && userEntered->source == MeasurementSource::UserEntered)
        return userEntered;
    if (photo) return photo;
    return std::nullopt;
}

} // namespace makeskin::autofit
