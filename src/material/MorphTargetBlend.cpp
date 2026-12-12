#include "MorphTargetBlend.h"

#include <QtGlobal>

namespace makeskin {

QVector<QVector3D> MorphTargetBlend::apply(
    const QVector<QVector3D> &basePositions,
    const QHash<int, QVector3D> &directDeltas,
    float directWeight,
    const QHash<QString, MorphTargetChannel> &channels)
{
    QVector<QVector3D> result = basePositions;

    const auto applyDeltas = [&result](const QHash<int, QVector3D> &deltas, float weight) {
        if (weight <= 0.0001f) return;
        for (auto it = deltas.cbegin(); it != deltas.cend(); ++it) {
            const int index = it.key();
            if (index < 0 || index >= result.size()) continue;
            result[index] += it.value() * weight;
        }
    };

    applyDeltas(directDeltas, qBound(0.0f, directWeight, 1.0f));

    for (auto it = channels.cbegin(); it != channels.cend(); ++it) {
        const float weight = qBound(0.0f, it->weight, 1.0f);
        if (it->oneSided) {
            applyDeltas(it->increaseDeltas, weight);
        } else if (weight < 0.5f) {
            applyDeltas(it->decreaseDeltas, 1.0f - 2.0f * weight);
        } else {
            applyDeltas(it->increaseDeltas, 2.0f * weight - 1.0f);
        }
    }

    return result;
}

} // namespace makeskin
