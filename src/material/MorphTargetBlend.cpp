#include "MorphTargetBlend.h"

#include <QtGlobal>

#include <cmath>
#include <limits>

namespace makeskin {

QVector<QVector3D> MorphTargetBlend::apply(
    const QVector<QVector3D> &basePositions,
    const QHash<int, QVector3D> &directDeltas,
    float directWeight,
    const QHash<QString, MorphTargetChannel> &channels)
{
    QVector<QVector3D> result = basePositions;

    const auto applyDeltas = [&result](const QHash<int, QVector3D> &deltas, float weight) {
        if (!std::isfinite(weight) || weight <= 0.0001f) return;
        for (auto it = deltas.cbegin(); it != deltas.cend(); ++it) {
            const int index = it.key();
            if (index < 0 || index >= result.size()) continue;
            const QVector3D &delta = it.value();
            if (!std::isfinite(delta.x()) || !std::isfinite(delta.y()) ||
                !std::isfinite(delta.z()))
                continue;
            const QVector3D &base = result[index];
            const double x = static_cast<double>(base.x()) + static_cast<double>(delta.x()) * weight;
            const double y = static_cast<double>(base.y()) + static_cast<double>(delta.y()) * weight;
            const double z = static_cast<double>(base.z()) + static_cast<double>(delta.z()) * weight;
            const double maxFloat = static_cast<double>(std::numeric_limits<float>::max());
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
                std::abs(x) > maxFloat || std::abs(y) > maxFloat || std::abs(z) > maxFloat)
                continue;
            result[index] = QVector3D(static_cast<float>(x),
                                      static_cast<float>(y),
                                      static_cast<float>(z));
        }
    };

    const float safeDirectWeight = std::isfinite(directWeight)
        ? qBound(0.0f, directWeight, 1.0f) : 0.0f;
    applyDeltas(directDeltas, safeDirectWeight);

    for (auto it = channels.cbegin(); it != channels.cend(); ++it) {
        const float weight = std::isfinite(it->weight)
            ? qBound(0.0f, it->weight, 1.0f) : 0.5f;
        if (weight < 0.5f)
            applyDeltas(it->decreaseDeltas, 1.0f - 2.0f * weight);
        else
            applyDeltas(it->increaseDeltas, 2.0f * weight - 1.0f);
    }

    return result;
}

} // namespace makeskin
