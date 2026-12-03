#include "FaceLandmarkMeasurements.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace makeskin::autofit {
namespace {

bool valid(const QPointF &point)
{
    return std::isfinite(point.x()) && std::isfinite(point.y()) &&
           point.x() >= 0.0 && point.x() <= 1.0 &&
           point.y() >= 0.0 && point.y() <= 1.0;
}

std::optional<double> distance(
    const QMap<QString, QPointF> &points,
    const QString &a, const QString &b, const QSize &size)
{
    if (!points.contains(a) || !points.contains(b) ||
        size.width() <= 0 || size.height() <= 0)
        return std::nullopt;
    const QPointF pa = points.value(a);
    const QPointF pb = points.value(b);
    if (!valid(pa) || !valid(pb))
        return std::nullopt;
    const double dx = (pa.x() - pb.x()) * size.width();
    const double dy = (pa.y() - pb.y()) * size.height();
    const double result = std::hypot(dx, dy);
    if (!std::isfinite(result) || result <= 1e-9)
        return std::nullopt;
    return result;
}

void addRatio(QMap<QString, double> &out, const QString &name,
              const std::optional<double> &numerator,
              const std::optional<double> &denominator)
{
    if (!numerator || !denominator || *denominator <= 1e-9)
        return;
    const double value = *numerator / *denominator;
    if (std::isfinite(value) && value >= 0.0)
        out.insert(name, value);
}

} // namespace

QMap<QString, double> FaceLandmarkMeasurements::fromFrontPhoto(
    const QMap<QString, QPointF> &points, const QSize &size)
{
    QMap<QString, double> result;
    if (size.width() <= 0 || size.height() <= 0)
        return result;

    const auto faceHeight = distance(points, "forehead_top", "chin", size);
    const auto faceWidth = distance(points, "cheek_left", "cheek_right", size);
    const auto eyeSpan = distance(points, "eye_left_inner", "eye_right_inner", size);
    const auto leftEyeWidth = distance(points, "eye_left_inner", "eye_left_outer", size);
    const auto rightEyeWidth = distance(points, "eye_right_inner", "eye_right_outer", size);
    const auto noseWidth = distance(points, "nose_wing_left", "nose_wing_right", size);
    const auto mouthWidth = distance(points, "mouth_left", "mouth_right", size);
    const auto lipThickness = distance(points, "upper_lip", "lower_lip", size);
    const auto philtrumLength = distance(points, "nose_base", "upper_lip", size);
    const auto jawWidth = distance(points, "jaw_left", "jaw_right", size);

    addRatio(result, "face_width_over_height", faceWidth, faceHeight);
    addRatio(result, "eye_spacing_over_face_width", eyeSpan, faceWidth);

    if (leftEyeWidth && rightEyeWidth && faceHeight) {
        addRatio(result, "eye_width_over_face_height",
                 (*leftEyeWidth + *rightEyeWidth) / 2.0, faceHeight);
    }
    addRatio(result, "nose_width_over_face_height", noseWidth, faceHeight);
    addRatio(result, "mouth_width_over_face_height", mouthWidth, faceHeight);
    addRatio(result, "lip_thickness_over_face_height", lipThickness, faceHeight);
    addRatio(result, "philtrum_length_over_face_height", philtrumLength, faceHeight);
    addRatio(result, "jaw_width_over_face_width", jawWidth, faceWidth);

    if (faceHeight && points.contains("forehead_top") &&
        points.contains("eye_left_inner") && points.contains("eye_right_inner")) {
        const QPointF forehead = points.value("forehead_top");
        const QPointF left = points.value("eye_left_inner");
        const QPointF right = points.value("eye_right_inner");
        if (valid(forehead) && valid(left) && valid(right)) {
            const double eyeLineY = (left.y() + right.y()) * 0.5;
            const double foreheadPixels = (eyeLineY - forehead.y()) * size.height();
            if (foreheadPixels >= 0.0)
                addRatio(result, "forehead_height_over_face_height",
                         foreheadPixels, faceHeight);
        }
    }

    // Normalize both eye angles to a left-to-right image direction before averaging.
    if (points.contains("eye_left_outer") && points.contains("eye_left_inner") &&
        points.contains("eye_right_inner") && points.contains("eye_right_outer")) {
        const QPointF lo = points.value("eye_left_outer");
        const QPointF li = points.value("eye_left_inner");
        const QPointF ri = points.value("eye_right_inner");
        const QPointF ro = points.value("eye_right_outer");
        if (valid(lo) && valid(li) && valid(ri) && valid(ro)) {
            const double leftDx = (li.x() - lo.x()) * size.width();
            const double leftDy = (li.y() - lo.y()) * size.height();
            const double rightDx = (ro.x() - ri.x()) * size.width();
            const double rightDy = (ro.y() - ri.y()) * size.height();
            if (leftDx > 1e-9 && rightDx > 1e-9) {
                const double leftAngle = std::atan2(leftDy, leftDx);
                const double rightAngle = std::atan2(rightDy, rightDx);
                result.insert("eye_corner_tilt_degrees",
                              (leftAngle + rightAngle) * 90.0 / std::acos(-1.0));
            }
        }
    }

    return result;
}

} // namespace makeskin::autofit
