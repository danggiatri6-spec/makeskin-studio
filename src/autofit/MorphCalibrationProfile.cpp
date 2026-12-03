#include "MorphCalibrationProfile.h"

#include <QJsonArray>
#include <QJsonValue>

#include <cmath>
#include <limits>

namespace makeskin::autofit {
namespace {

bool validEntry(const MorphCalibrationEntry &entry)
{
    const auto &c = entry.calibration;
    return !entry.sliderId.trimmed().isEmpty() &&
           !entry.measurementId.trimmed().isEmpty() &&
           std::isfinite(c.minimumMeasurement) &&
           std::isfinite(c.neutralMeasurement) &&
           std::isfinite(c.maximumMeasurement) &&
           c.minimumMeasurement < c.neutralMeasurement &&
           c.neutralMeasurement < c.maximumMeasurement &&
           c.minimumValue <= c.neutralValue &&
           c.neutralValue <= c.maximumValue &&
           c.minimumValue >= 0 && c.maximumValue <= 100;
}

} // namespace

bool MorphCalibrationProfile::add(const MorphCalibrationEntry &entry, QString *error)
{
    if (!validEntry(entry)) {
        if (error) *error = QStringLiteral("Calibration entry has invalid IDs or unordered anchors.");
        return false;
    }
    if (m_entries.contains(entry.sliderId)) {
        if (error) *error = QStringLiteral("A calibration already exists for this slider ID.");
        return false;
    }
    m_entries.insert(entry.sliderId, entry);
    return true;
}

bool MorphCalibrationProfile::contains(const QString &sliderId) const
{
    return m_entries.contains(sliderId);
}

QString MorphCalibrationProfile::measurementId(const QString &sliderId) const
{
    const auto it = m_entries.constFind(sliderId);
    return it == m_entries.cend() ? QString() : it->measurementId;
}

std::optional<SliderProposal> MorphCalibrationProfile::propose(
    const QString &sliderId, double measurement, Confidence confidence) const
{
    const auto it = m_entries.constFind(sliderId);
    if (it == m_entries.cend())
        return std::nullopt;
    return MorphParameterSolver::propose(measurement, confidence, it->calibration);
}

QJsonObject MorphCalibrationProfile::toJson() const
{
    QJsonArray entries;
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        const auto &entry = it.value();
        const auto &c = entry.calibration;
        QJsonObject object;
        object.insert(QStringLiteral("sliderId"), entry.sliderId);
        object.insert(QStringLiteral("measurementId"), entry.measurementId);
        object.insert(QStringLiteral("minimumMeasurement"), c.minimumMeasurement);
        object.insert(QStringLiteral("neutralMeasurement"), c.neutralMeasurement);
        object.insert(QStringLiteral("maximumMeasurement"), c.maximumMeasurement);
        object.insert(QStringLiteral("minimumValue"), c.minimumValue);
        object.insert(QStringLiteral("neutralValue"), c.neutralValue);
        object.insert(QStringLiteral("maximumValue"), c.maximumValue);
        entries.append(object);
    }
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), CurrentSchemaVersion);
    root.insert(QStringLiteral("profileType"), QStringLiteral("makehuman-morph-calibration"));
    root.insert(QStringLiteral("entries"), entries);
    return root;
}

bool MorphCalibrationProfile::fromJson(
    const QJsonObject &json, MorphCalibrationProfile *profile, QString *error)
{
    if (!profile) {
        if (error) *error = QStringLiteral("Output profile pointer is null.");
        return false;
    }
    if (json.value(QStringLiteral("schemaVersion")).toInt(-1) != CurrentSchemaVersion ||
        json.value(QStringLiteral("profileType")).toString() !=
            QStringLiteral("makehuman-morph-calibration") ||
        !json.value(QStringLiteral("entries")).isArray()) {
        if (error) *error = QStringLiteral("Unsupported or malformed calibration profile.");
        return false;
    }

    MorphCalibrationProfile parsed;
    const QJsonArray entries = json.value(QStringLiteral("entries")).toArray();
    for (const QJsonValue &value : entries) {
        if (!value.isObject()) {
            if (error) *error = QStringLiteral("Calibration entry must be a JSON object.");
            return false;
        }
        const QJsonObject object = value.toObject();
        MorphCalibrationEntry entry;
        entry.sliderId = object.value(QStringLiteral("sliderId")).toString();
        entry.measurementId = object.value(QStringLiteral("measurementId")).toString();
        entry.calibration.minimumMeasurement = object.value(QStringLiteral("minimumMeasurement")).toDouble(
            std::numeric_limits<double>::quiet_NaN());
        entry.calibration.neutralMeasurement = object.value(QStringLiteral("neutralMeasurement")).toDouble(
            std::numeric_limits<double>::quiet_NaN());
        entry.calibration.maximumMeasurement = object.value(QStringLiteral("maximumMeasurement")).toDouble(
            std::numeric_limits<double>::quiet_NaN());
        entry.calibration.minimumValue = object.value(QStringLiteral("minimumValue")).toInt(-1);
        entry.calibration.neutralValue = object.value(QStringLiteral("neutralValue")).toInt(-1);
        entry.calibration.maximumValue = object.value(QStringLiteral("maximumValue")).toInt(-1);
        if (!parsed.add(entry, error))
            return false;
    }
    *profile = parsed;
    return true;
}

} // namespace makeskin::autofit
