#include "MeshMorphCalibrationSampler.h"
#include "material/MorphTargetBlend.h"
#include <QHash>
#include <QSet>
#include <QStringList>
#include <cmath>
namespace makeskin::autofit {
namespace {
bool buildLandmarkPositions(const QVector<QVector3D> &positions,
                            const QVector<MeshLandmarkDefinition> &definitions,
                            QHash<QString, QVector3D> *result, QString *error) {
    if (!result) { if (error) *error = "Landmark output map is null."; return false; }
    QHash<QString, QVector3D> parsed;
    for (const auto &definition : definitions) {
        if (definition.id.trimmed().isEmpty() || definition.vertexIndices.isEmpty() ||
            parsed.contains(definition.id)) {
            if (error) *error = "Landmark IDs must be unique and vertex groups cannot be empty.";
            return false;
        }
        QVector3D sum;
        QSet<int> seen;
        for (int index : definition.vertexIndices) {
            if (index < 0 || index >= positions.size() || seen.contains(index)) {
                if (error) *error = QString("Landmark '%1' has an invalid or duplicate vertex index.").arg(definition.id);
                return false;
            }
            seen.insert(index);
            sum += positions[index];
        }
        parsed.insert(definition.id, sum / float(definition.vertexIndices.size()));
    }
    *result = parsed;
    return true;
}
bool measureRatio(const QHash<QString, QVector3D> &landmarks,
                  const MeshMeasurementDefinition &measurement,
                  double *value, QString *error) {
    const QStringList required{measurement.fromLandmark, measurement.toLandmark,
                               measurement.referenceFromLandmark, measurement.referenceToLandmark};
    for (const QString &id : required) {
        if (!landmarks.contains(id)) {
            if (error) *error = QString("Measurement '%1' references missing landmark '%2'.").arg(measurement.id, id);
            return false;
        }
    }
    const double numerator = double((landmarks.value(measurement.fromLandmark) -
                                     landmarks.value(measurement.toLandmark)).length());
    const double denominator = double((landmarks.value(measurement.referenceFromLandmark) -
                                       landmarks.value(measurement.referenceToLandmark)).length());
    if (!std::isfinite(numerator) || !std::isfinite(denominator) || denominator <= 1.0e-8) {
        if (error) *error = QString("Measurement '%1' has a zero or invalid reference distance.").arg(measurement.id);
        return false;
    }
    *value = numerator / denominator;
    return std::isfinite(*value);
}
}
bool MeshMorphCalibrationSampler::sample(
    const QVector<QVector3D> &basePositions, const QString &expectedBaseMesh,
    const makeskin::MorphTargetDocument &negativeTarget,
    const makeskin::MorphTargetDocument &positiveTarget,
    const QVector<MeshLandmarkDefinition> &landmarks,
    const MeshMeasurementDefinition &measurement,
    MorphCalibrationSamples *samples, QString *error) {
    if (!samples) { if (error) *error = "Calibration samples output is null."; return false; }
    if (basePositions.isEmpty() || expectedBaseMesh.trimmed().isEmpty()) {
        if (error) *error = "A non-empty source mesh and base-mesh ID are required.";
        return false;
    }
    const QString negativeBase = QString::fromStdString(negativeTarget.baseMesh());
    const QString positiveBase = QString::fromStdString(positiveTarget.baseMesh());
    if (negativeBase.compare(expectedBaseMesh, Qt::CaseInsensitive) != 0 ||
        positiveBase.compare(expectedBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Both TARGET files must declare the expected base mesh '%1'.").arg(expectedBaseMesh);
        return false;
    }
    if (negativeTarget.isEmpty() || positiveTarget.isEmpty() ||
        negativeTarget.maximumVertexIndex() >= basePositions.size() ||
        positiveTarget.maximumVertexIndex() >= basePositions.size()) {
        if (error) *error = "TARGET data is empty or references vertices outside the source mesh.";
        return false;
    }
    if (measurement.id.trimmed().isEmpty()) {
        if (error) *error = "Measurement ID cannot be empty.";
        return false;
    }
    QHash<QString, QVector3D> baseLandmarks;
    if (!buildLandmarkPositions(basePositions, landmarks, &baseLandmarks, error)) return false;
    QHash<int, QVector3D> negativeDeltas, positiveDeltas;
    for (const auto &delta : negativeTarget.deltas()) negativeDeltas.insert(delta.vertexIndex, delta.offset);
    for (const auto &delta : positiveTarget.deltas()) positiveDeltas.insert(delta.vertexIndex, delta.offset);
    const auto sampleAt = [&](float weight, double *value) {
        makeskin::MorphTargetChannel channel;
        channel.decreaseDeltas = negativeDeltas;
        channel.increaseDeltas = positiveDeltas;
        channel.weight = weight;
        const QHash<QString, makeskin::MorphTargetChannel> channels{{measurement.id, channel}};
        const QVector<QVector3D> morphed = makeskin::MorphTargetBlend::apply(basePositions, {}, 0.0f, channels);
        QHash<QString, QVector3D> morphedLandmarks;
        return buildLandmarkPositions(morphed, landmarks, &morphedLandmarks, error) &&
               measureRatio(morphedLandmarks, measurement, value, error);
    };
    MorphCalibrationSamples parsed;
    if (!sampleAt(0.0f, &parsed.minimumMeasurement) ||
        !sampleAt(0.5f, &parsed.neutralMeasurement) ||
        !sampleAt(1.0f, &parsed.maximumMeasurement)) return false;
    if (!(parsed.minimumMeasurement < parsed.neutralMeasurement &&
          parsed.neutralMeasurement < parsed.maximumMeasurement)) {
        if (error) *error = "Selected landmarks do not change monotonically for this TARGET pair.";
        return false;
    }
    *samples = parsed;
    return true;
}
} // namespace makeskin::autofit
