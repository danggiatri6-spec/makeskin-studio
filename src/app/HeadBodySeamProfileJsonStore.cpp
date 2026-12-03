#include "HeadBodySeamProfileJsonStore.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>

#include <cmath>
#include <limits>
#include <utility>

namespace makeskin::app {
namespace {
void setError(QString* error, const QString& message) {
    if (error) *error = message;
}

bool readString(const QJsonObject& object, const QString& key, QString& value) {
    const auto item = object.value(key);
    if (!item.isString()) return false;
    value = item.toString();
    return true;
}

bool readCount(const QJsonObject& object, const QString& key, std::size_t& value) {
    const auto item = object.value(key);
    if (!item.isString()) return false;
    bool ok = false;
    const qulonglong parsed = item.toString().toULongLong(&ok, 10);
    if (!ok || parsed == 0 ||
        parsed > static_cast<qulonglong>(std::numeric_limits<std::size_t>::max()))
        return false;
    value = static_cast<std::size_t>(parsed);
    return true;
}

bool readFiniteNumber(const QJsonObject& object, const QString& key, double& value) {
    const auto item = object.value(key);
    if (!item.isDouble()) return false;
    value = item.toDouble();
    return std::isfinite(value);
}
}

QByteArray HeadBodySeamProfileJsonStore::serialize(
    const uv::HeadBodySeamProfile& profile, QString* error) {
    const auto validation = uv::HeadBodySeamProfileValidator::validate(profile);
    if (!validation.valid) {
        setError(error, QString::fromStdString(validation.error));
        return {};
    }

    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), static_cast<int>(profile.schemaVersion));
    root.insert(QStringLiteral("sourceMeshSha256"), QString::fromStdString(profile.sourceMeshSha256));
    root.insert(QStringLiteral("sourceVertexCount"), QString::number(
        static_cast<qulonglong>(profile.sourceVertexCount)));
    root.insert(QStringLiteral("sourceFaceCount"), QString::number(
        static_cast<qulonglong>(profile.sourceFaceCount)));
    root.insert(QStringLiteral("sourceGroup"), QString::fromStdString(profile.sourceGroup));
    switch (profile.axis) {
        case uv::SeamAxis::X: root.insert(QStringLiteral("axis"), QStringLiteral("X")); break;
        case uv::SeamAxis::Y: root.insert(QStringLiteral("axis"), QStringLiteral("Y")); break;
        case uv::SeamAxis::Z: root.insert(QStringLiteral("axis"), QStringLiteral("Z")); break;
    }
    root.insert(QStringLiteral("coordinate"), profile.coordinate);
    root.insert(QStringLiteral("tolerance"), profile.tolerance);
    root.insert(QStringLiteral("positiveSideIsHead"), profile.positiveSideIsHead);

    QJsonArray loop;
    for (const auto& point : profile.seamLoop) {
        QJsonArray xyz;
        xyz.append(point.x);
        xyz.append(point.y);
        xyz.append(point.z);
        loop.append(xyz);
    }
    root.insert(QStringLiteral("seamLoop"), loop);
    root.insert(QStringLiteral("reviewStatus"),
                profile.reviewStatus == uv::SeamReviewStatus::Approved
                    ? QStringLiteral("Approved") : QStringLiteral("Candidate"));
    root.insert(QStringLiteral("reviewedBy"), QString::fromStdString(profile.reviewedBy));
    root.insert(QStringLiteral("reviewRecord"), QString::fromStdString(profile.reviewRecord));

    if (error) error->clear();
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool HeadBodySeamProfileJsonStore::deserialize(
    const QByteArray& json, uv::HeadBodySeamProfile& output, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("Invalid seam profile JSON: %1")
                            .arg(parseError.errorString()));
        return false;
    }

    const QJsonObject root = document.object();
    uv::HeadBodySeamProfile candidate;
    const auto schema = root.value(QStringLiteral("schemaVersion"));
    if (!schema.isDouble() || schema.toDouble() != 2.0) {
        setError(error, QStringLiteral("Unsupported or missing seam profile schema version."));
        return false;
    }
    candidate.schemaVersion = 2;

    QString value;
    if (!readString(root, QStringLiteral("sourceMeshSha256"), value)) {
        setError(error, QStringLiteral("Missing or invalid sourceMeshSha256."));
        return false;
    }
    candidate.sourceMeshSha256 = value.toStdString();
    if (!readCount(root, QStringLiteral("sourceVertexCount"), candidate.sourceVertexCount) ||
        !readCount(root, QStringLiteral("sourceFaceCount"), candidate.sourceFaceCount)) {
        setError(error, QStringLiteral("Source vertex and face counts must be positive decimal strings."));
        return false;
    }
    if (!readString(root, QStringLiteral("sourceGroup"), value) || value.isEmpty()) {
        setError(error, QStringLiteral("Missing or invalid sourceGroup."));
        return false;
    }
    candidate.sourceGroup = value.toStdString();

    if (!readString(root, QStringLiteral("axis"), value)) {
        setError(error, QStringLiteral("Missing or invalid seam axis."));
        return false;
    }
    if (value == QStringLiteral("X")) candidate.axis = uv::SeamAxis::X;
    else if (value == QStringLiteral("Y")) candidate.axis = uv::SeamAxis::Y;
    else if (value == QStringLiteral("Z")) candidate.axis = uv::SeamAxis::Z;
    else {
        setError(error, QStringLiteral("Seam axis must be X, Y, or Z."));
        return false;
    }

    if (!readFiniteNumber(root, QStringLiteral("coordinate"), candidate.coordinate) ||
        !readFiniteNumber(root, QStringLiteral("tolerance"), candidate.tolerance)) {
        setError(error, QStringLiteral("Seam coordinate and tolerance must be finite numbers."));
        return false;
    }
    const auto positive = root.value(QStringLiteral("positiveSideIsHead"));
    if (!positive.isBool()) {
        setError(error, QStringLiteral("Missing or invalid positiveSideIsHead flag."));
        return false;
    }
    candidate.positiveSideIsHead = positive.toBool();

    const auto loopValue = root.value(QStringLiteral("seamLoop"));
    if (!loopValue.isArray()) {
        setError(error, QStringLiteral("seamLoop must be an array of [x,y,z] points."));
        return false;
    }
    const QJsonArray loop = loopValue.toArray();
    for (const auto& pointValue : loop) {
        if (!pointValue.isArray()) {
            setError(error, QStringLiteral("Each seamLoop point must be a three-number array."));
            return false;
        }
        const QJsonArray xyz = pointValue.toArray();
        if (xyz.size() != 3 || !xyz[0].isDouble() || !xyz[1].isDouble() || !xyz[2].isDouble()) {
            setError(error, QStringLiteral("Each seamLoop point must contain exactly three numbers."));
            return false;
        }
        const double x = xyz[0].toDouble(), y = xyz[1].toDouble(), z = xyz[2].toDouble();
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
            setError(error, QStringLiteral("seamLoop contains a non-finite coordinate."));
            return false;
        }
        candidate.seamLoop.push_back({x, y, z});
    }

    if (!readString(root, QStringLiteral("reviewStatus"), value)) {
        setError(error, QStringLiteral("Missing or invalid reviewStatus."));
        return false;
    }
    if (value == QStringLiteral("Candidate")) candidate.reviewStatus = uv::SeamReviewStatus::Candidate;
    else if (value == QStringLiteral("Approved")) candidate.reviewStatus = uv::SeamReviewStatus::Approved;
    else {
        setError(error, QStringLiteral("reviewStatus must be Candidate or Approved."));
        return false;
    }
    if (!readString(root, QStringLiteral("reviewedBy"), value)) {
        setError(error, QStringLiteral("Missing or invalid reviewedBy."));
        return false;
    }
    candidate.reviewedBy = value.toStdString();
    if (!readString(root, QStringLiteral("reviewRecord"), value)) {
        setError(error, QStringLiteral("Missing or invalid reviewRecord."));
        return false;
    }
    candidate.reviewRecord = value.toStdString();

    const auto validation = uv::HeadBodySeamProfileValidator::validate(candidate);
    if (!validation.valid) {
        setError(error, QString::fromStdString(validation.error));
        return false;
    }
    output = std::move(candidate);
    if (error) error->clear();
    return true;
}

bool HeadBodySeamProfileJsonStore::saveFile(
    const QString& path, const uv::HeadBodySeamProfile& profile, QString* error) {
    const QByteArray bytes = serialize(profile, error);
    if (bytes.isEmpty()) return false;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Cannot open seam profile for atomic writing: %1").arg(file.errorString()));
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        setError(error, QStringLiteral("Cannot write complete seam profile: %1").arg(file.errorString()));
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Cannot commit seam profile: %1").arg(file.errorString()));
        return false;
    }
    if (error) error->clear();
    return true;
}

bool HeadBodySeamProfileJsonStore::loadFile(
    const QString& path, uv::HeadBodySeamProfile& output, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Cannot open seam profile: %1").arg(file.errorString()));
        return false;
    }
    return deserialize(file.readAll(), output, error);
}

} // namespace makeskin::app
