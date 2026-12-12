#pragma once

#include <QHash>
#include <QString>
#include <QVector>
#include <QVector3D>

namespace makeskin {

struct MorphTargetChannel {
    QHash<int, QVector3D> decreaseDeltas;
    QHash<int, QVector3D> increaseDeltas;
    float weight = 0.5f;
    bool oneSided = false;
};

class MorphTargetBlend
{
public:
    // Returns base positions plus all active sparse target channels.
    // Every channel uses 50% as neutral, with decrease/increase endpoints.
    static QVector<QVector3D> apply(
        const QVector<QVector3D> &basePositions,
        const QHash<int, QVector3D> &directDeltas,
        float directWeight,
        const QHash<QString, MorphTargetChannel> &channels);
};

} // namespace makeskin
