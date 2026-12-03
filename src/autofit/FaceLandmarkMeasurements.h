#pragma once

#include <QMap>
#include <QPointF>
#include <QSize>
#include <QString>

namespace makeskin::autofit {

// Ratios are dimensionless and are measured in source-image pixel space.
// Values are observations only; they are not slider values.
class FaceLandmarkMeasurements
{
public:
    static QMap<QString, double> fromFrontPhoto(
        const QMap<QString, QPointF> &landmarksNormalized,
        const QSize &imageSize);
};

} // namespace makeskin::autofit
