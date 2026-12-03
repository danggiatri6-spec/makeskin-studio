#pragma once

#include "MorphParameterSolver.h"

#include <QJsonObject>
#include <QMap>
#include <QString>

namespace makeskin::autofit {

struct MorphCalibrationEntry {
    QString sliderId;
    QString measurementId;
    SliderCalibration calibration;
};

// Versioned calibration data. Entries are accepted only when all three
// measured anchors are strictly ordered around the neutral value.
class MorphCalibrationProfile
{
public:
    static constexpr int CurrentSchemaVersion = 1;

    bool add(const MorphCalibrationEntry &entry, QString *error = nullptr);
    bool contains(const QString &sliderId) const;
    QString measurementId(const QString &sliderId) const;
    std::optional<SliderProposal> propose(
        const QString &sliderId, double measurement, Confidence confidence) const;

    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json,
                         MorphCalibrationProfile *profile,
                         QString *error = nullptr);

    // Writes atomically so an interrupted save cannot leave a truncated file.
    bool saveToFile(const QString &filePath, QString *error = nullptr) const;
    static bool loadFromFile(const QString &filePath,
                             MorphCalibrationProfile *profile,
                             QString *error = nullptr);

    int size() const { return m_entries.size(); }

private:
    QMap<QString, MorphCalibrationEntry> m_entries;
};

} // namespace makeskin::autofit
