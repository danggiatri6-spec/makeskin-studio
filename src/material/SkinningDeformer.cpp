#include "SkinningDeformer.h"

#include <cmath>

namespace makeskin {

bool SkinningDeformer::deform(const QVector<QVector3D> &bindPositions,
                              const VertexBoneWeights::Groups &weights,
                              const QHash<QString, QMatrix4x4> &boneMatrices,
                              QVector<QVector3D> *deformedPositions,
                              QString *error)
{
    if (!deformedPositions) {
        if (error) *error = QStringLiteral("Skinning output buffer is null.");
        return false;
    }
    if (bindPositions.isEmpty()) {
        if (error) *error = QStringLiteral("Cannot skin an empty vertex buffer.");
        return false;
    }

    QVector<QVector3D> result(bindPositions.size());
    QVector<float> totalWeights(bindPositions.size(), 0.0f);
    for (auto group = weights.cbegin(); group != weights.cend(); ++group) {
        const auto matrixIt = boneMatrices.constFind(group.key());
        if (matrixIt == boneMatrices.cend() && !group.value().isEmpty()) {
            if (error) *error = QStringLiteral("Missing skinning matrix for bone '%1'.").arg(group.key());
            return false;
        }
        for (auto assignment = group.value().cbegin(); assignment != group.value().cend(); ++assignment) {
            const int vertex = assignment.key();
            const float weight = assignment.value();
            if (vertex < 0 || vertex >= bindPositions.size() ||
                !std::isfinite(weight) || weight < 0.0f || weight > 1.0f) {
                if (error) *error = QStringLiteral("Invalid skinning assignment in bone '%1'.").arg(group.key());
                return false;
            }
            if (weight <= 0.0f) continue;
            const QVector3D transformed = matrixIt.value() * bindPositions[vertex];
            result[vertex] += transformed * weight;
            totalWeights[vertex] += weight;
        }
    }

    for (int i = 0; i < bindPositions.size(); ++i) {
        const float sum = totalWeights[i];
        if (!std::isfinite(sum) || sum > 1.0001f) {
            if (error) *error = QStringLiteral("Vertex %1 has invalid total bone weight %2.").arg(i).arg(sum);
            return false;
        }
        // Preserve the unweighted remainder in bind space. This also keeps
        // partially weighted MakeHuman vertices stable instead of renormalizing.
        result[i] += bindPositions[i] * qMax(0.0f, 1.0f - sum);
    }

    *deformedPositions = std::move(result);
    if (error) error->clear();
    return true;
}

} // namespace makeskin
