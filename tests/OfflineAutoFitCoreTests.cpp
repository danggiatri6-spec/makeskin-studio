#include "autofit/MorphParameterSolver.h"
#include "autofit/MorphCalibrationProfile.h"
#include "autofit/MeshMorphCalibrationSampler.h"
#include "material/MorphTargetDocument.h"

#include <QJsonObject>
#include <QTemporaryDir>
#include <QFile>
#include <QString>
#include "autofit/FaceLandmarkMeasurements.h"

#include <QMap>
#include <QPointF>
#include <QSize>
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


    QMap<QString, QPointF> facePoints{
        {"forehead_top", {0.50, 0.10}}, {"chin", {0.50, 0.90}},
        {"cheek_left", {0.20, 0.48}}, {"cheek_right", {0.80, 0.48}},
        {"eye_left_inner", {0.44, 0.38}}, {"eye_left_outer", {0.30, 0.36}},
        {"eye_right_inner", {0.56, 0.38}}, {"eye_right_outer", {0.70, 0.40}},
        {"nose_wing_left", {0.43, 0.57}}, {"nose_wing_right", {0.57, 0.57}},
        {"nose_base", {0.50, 0.62}}, {"mouth_left", {0.38, 0.70}},
        {"mouth_right", {0.62, 0.70}}, {"upper_lip", {0.50, 0.70}},
        {"lower_lip", {0.50, 0.73}}, {"jaw_left", {0.28, 0.80}},
        {"jaw_right", {0.72, 0.80}}
    };
    const auto faceMetrics = FaceLandmarkMeasurements::fromFrontPhoto(
        facePoints, QSize(1000, 1000));
    if (!check(faceMetrics.contains("face_width_over_height") &&
               std::abs(faceMetrics.value("face_width_over_height") - 0.75) < 1e-9,
               "front face width is normalized by face height")) return 1;
    if (!check(faceMetrics.contains("eye_spacing_over_face_width") &&
               std::abs(faceMetrics.value("eye_spacing_over_face_width") - 0.2) < 1e-9,
               "inner eye spacing is normalized by cheek width")) return 1;
    if (!check(faceMetrics.contains("philtrum_length_over_face_height"),
               "philtrum metric requires a separately marked nose base")) return 1;
    if (!check(!FaceLandmarkMeasurements::fromFrontPhoto(
                   facePoints, QSize()).contains("face_width_over_height"),
               "invalid source image dimensions produce no metrics")) return 1;
    facePoints.remove("nose_base");
    if (!check(!FaceLandmarkMeasurements::fromFrontPhoto(
                   facePoints, QSize(1000, 1000)).contains("philtrum_length_over_face_height"),
               "missing landmarks omit only dependent metrics")) return 1;


    MorphCalibrationProfile calibrationProfile;
    QString calibrationError;
    const MorphCalibrationEntry eyeSpacingCalibration{
        "eye_spacing", "eye_spacing_over_face_width",
        {0.12, 0.20, 0.30, 0, 50, 100}
    };
    if (!check(calibrationProfile.add(eyeSpacingCalibration, &calibrationError),
               "valid slider calibration is accepted")) return 1;
    if (!check(!calibrationProfile.add(eyeSpacingCalibration, &calibrationError),
               "duplicate slider calibration is rejected")) return 1;
    const auto calibratedProposal = calibrationProfile.propose(
        "eye_spacing", 0.25, Confidence::High);
    if (!check(calibratedProposal && calibratedProposal->value == 75,
               "calibrated measurement maps to slider proposal")) return 1;
    if (!check(!calibrationProfile.propose("nose_width", 0.2, Confidence::High),
               "missing calibration never invents a slider proposal")) return 1;
    MorphCalibrationProfile restoredCalibration;
    if (!check(MorphCalibrationProfile::fromJson(
                   calibrationProfile.toJson(), &restoredCalibration, &calibrationError),
               "calibration profile round-trips through JSON")) return 1;
    if (!check(restoredCalibration.measurementId("eye_spacing") ==
                   "eye_spacing_over_face_width",
               "calibration retains semantic measurement ID")) return 1;
    QJsonObject invalidCalibration = calibrationProfile.toJson();
    invalidCalibration.insert("schemaVersion", 99);
    if (!check(!MorphCalibrationProfile::fromJson(
                   invalidCalibration, &restoredCalibration, &calibrationError),
               "unsupported calibration schema is rejected")) return 1;


    QTemporaryDir calibrationDirectory;
    if (!check(calibrationDirectory.isValid(), "temporary directory is available")) return 1;
    const QString calibrationPath = calibrationDirectory.filePath("eye-calibration.json");
    if (!check(calibrationProfile.saveToFile(calibrationPath, &calibrationError),
               "calibration profile saves atomically to a JSON file")) return 1;
    MorphCalibrationProfile loadedFromDisk;
    if (!check(MorphCalibrationProfile::loadFromFile(
                   calibrationPath, &loadedFromDisk, &calibrationError),
               "calibration profile loads from a JSON file")) return 1;
    const auto diskProposal = loadedFromDisk.propose("eye_spacing", 0.25, Confidence::High);
    if (!check(diskProposal && diskProposal->value == 75,
               "file round-trip preserves usable calibration data")) return 1;
    if (!check(!MorphCalibrationProfile::loadFromFile(
                   calibrationDirectory.filePath("missing.json"), &loadedFromDisk, &calibrationError),
               "missing calibration file reports failure")) return 1;


    QTemporaryDir meshCalibrationDirectory;
    if (!check(meshCalibrationDirectory.isValid(), "mesh calibration temp directory is available")) return 1;
    const QString negativeTargetPath = meshCalibrationDirectory.filePath("negative.target");
    const QString positiveTargetPath = meshCalibrationDirectory.filePath("positive.target");
    QFile negativeTargetFile(negativeTargetPath), positiveTargetFile(positiveTargetPath);
    if (!check(negativeTargetFile.open(QIODevice::WriteOnly | QIODevice::Text), "negative TARGET fixture opens")) return 1;
    negativeTargetFile.write("# basemesh hm08\n1 -0.5 0 0\n");
    negativeTargetFile.close();
    if (!check(positiveTargetFile.open(QIODevice::WriteOnly | QIODevice::Text), "positive TARGET fixture opens")) return 1;
    positiveTargetFile.write("# basemesh hm08\n1 0.5 0 0\n");
    positiveTargetFile.close();
    makeskin::MorphTargetDocument negativeTarget, positiveTarget;
    std::string targetError;
    if (!check(negativeTarget.loadFromFile(negativeTargetPath.toStdString(), &targetError) &&
               positiveTarget.loadFromFile(positiveTargetPath.toStdString(), &targetError),
               "negative and positive TARGET fixtures parse")) return 1;
    const QVector<QVector3D> calibrationMesh{
        {0.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}, {0.0f, 3.0f, 0.0f}
    };
    const QVector<MeshLandmarkDefinition> meshLandmarks{
        {"left", {0}}, {"right", {1}}, {"reference_top", {2}}, {"reference_bottom", {3}}
    };
    const MeshMeasurementDefinition meshMeasurement{
        "eye_spacing_over_face_height", "left", "right", "reference_top", "reference_bottom"
    };
    MorphCalibrationSamples meshSamples;
    QString meshCalibrationError;
    if (!check(MeshMorphCalibrationSampler::sample(
                   calibrationMesh, "hm08", negativeTarget, positiveTarget,
                   meshLandmarks, meshMeasurement, &meshSamples, &meshCalibrationError),
               "mesh sampler measures actual TARGET endpoints and neutral mesh")) return 1;
    if (!check(std::abs(meshSamples.minimumMeasurement - 0.75) < 1e-6 &&
               std::abs(meshSamples.neutralMeasurement - 1.0) < 1e-6 &&
               std::abs(meshSamples.maximumMeasurement - 1.25) < 1e-6,
               "mesh sampler returns expected 0/50/100 geometric ratios")) return 1;
    if (!check(!MeshMorphCalibrationSampler::sample(
                   calibrationMesh, "wrong-base", negativeTarget, positiveTarget,
                   meshLandmarks, meshMeasurement, &meshSamples, &meshCalibrationError),
               "mesh sampler rejects TARGET/base-mesh mismatch")) return 1;
    const QVector<MeshLandmarkDefinition> invalidMeshLandmarks{
        {"left", {0}}, {"right", {99}}, {"reference_top", {2}}, {"reference_bottom", {3}}
    };
    if (!check(!MeshMorphCalibrationSampler::sample(
                   calibrationMesh, "hm08", negativeTarget, positiveTarget,
                   invalidMeshLandmarks, meshMeasurement, &meshSamples, &meshCalibrationError),
               "mesh sampler rejects out-of-range authored vertex IDs")) return 1;

    return 0;
}
