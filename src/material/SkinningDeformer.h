#pragma once

#include "VertexBoneWeights.h"

#include <QHash>
#include <QMatrix4x4>
#include <QString>
#include <QVector>
#include <QVector3D>

namespace makeskin {

// CPU linear-blend skinning primitive. Matrices are bone skinning matrices
// (global animated transform multiplied by inverse bind transform).
class SkinningDeformer {
public:
    static bool deform(const QVector<QVector3D> &bindPositions,
                       const VertexBoneWeights::Groups &weights,
                       const QHash<QString, QMatrix4x4> &boneMatrices,
                       QVector<QVector3D> *deformedPositions,
                       QString *error = nullptr);
};

} // namespace makeskin
