#pragma once

#include <QHash>
#include <QMatrix4x4>
#include <QString>
#include <QVector>
#include <QVector3D>

namespace makeskin {

// Runtime-ready subset of the MPFB2 rig definition. Endpoint strategies are
// retained as metadata only through their default_position; resolving CUBE,
// VERTEX or MEAN requires fitting against the actual MakeHuman base mesh.
class SkeletonDocument {
public:
    struct Bone {
        QString name;
        QString parent;
        QVector3D head;
        QVector3D tail;
        float roll = 0.0f;
        QMatrix4x4 bindLocal;
        QMatrix4x4 bindGlobal;
        QMatrix4x4 inverseBindGlobal;
    };

    bool loadFromFile(const QString &path, QString *error = nullptr);
    bool loadFromJson(const QByteArray &json, QString *error = nullptr);

    const QVector<Bone> &bones() const { return m_bones; }
    int boneCount() const { return m_bones.size(); }
    int indexOf(const QString &name) const { return m_indices.value(name, -1); }
    bool contains(const QString &name) const { return m_indices.contains(name); }

    // localPose contains absolute bone-local transforms. Missing entries use
    // the bind-local transform. Output matrices are animatedGlobal * inverseBindGlobal.
    bool buildSkinningMatrices(const QHash<QString, QMatrix4x4> &localPose,
                               QHash<QString, QMatrix4x4> *matrices,
                               QString *error = nullptr) const;

private:
    bool buildBindHierarchy(QString *error);
    QVector<Bone> m_bones;
    QHash<QString, int> m_indices;
};

} // namespace makeskin
