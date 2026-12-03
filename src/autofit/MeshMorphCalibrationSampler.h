#pragma once
#include "material/MorphTargetDocument.h"
#include <QString>
#include <QVector>
#include <QVector3D>
namespace makeskin::autofit {
struct MeshLandmarkDefinition { QString id; QVector<int> vertexIndices; };
struct MeshMeasurementDefinition {
    QString id;
    QString fromLandmark;
    QString toLandmark;
    QString referenceFromLandmark;
    QString referenceToLandmark;
};
struct MorphCalibrationSamples {
    double minimumMeasurement = 0.0;
    double neutralMeasurement = 0.0;
    double maximumMeasurement = 0.0;
};
// Samples a real negative/positive TARGET pair at slider values 0, 50, and 100.
// Landmark vertex groups are explicitly authored for the exact source mesh;
// this class never guesses semantic vertex indices.
class MeshMorphCalibrationSampler {
public:
    static bool sample(const QVector<QVector3D> &basePositions,
                       const QString &expectedBaseMesh,
                       const makeskin::MorphTargetDocument &negativeTarget,
                       const makeskin::MorphTargetDocument &positiveTarget,
                       const QVector<MeshLandmarkDefinition> &landmarks,
                       const MeshMeasurementDefinition &measurement,
                       MorphCalibrationSamples *samples,
                       QString *error = nullptr);
};
} // namespace makeskin::autofit
