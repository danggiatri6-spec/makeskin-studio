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
    struct Endpoint {
        QString strategy = QStringLiteral("DEFAULT");
        QString cubeName;
        QVector<int> vertexIndices;
        QVector3D defaultPosition;
        QVector3D offset;
    };

    struct Bone {
        QString name;
        QString parent;
        QVector3D head;
        QVector3D tail;
        Endpoint headEndpoint;
        Endpoint tailEndpoint;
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

    // Resolve CUBE/VERTEX/MEAN/XYZ endpoints against the shaped base mesh.
    // Missing source groups/vertices use MPFB's default_position fallback.
    bool resolveAgainstMesh(const QVector<QVector3D> &baseVertices,
                            const QHash<QString, QVector<int>> &jointVertexGroups,
                            float rigScaleFactor = 1.0f,
                            QString *error = nullptr);

private:
    static QVector3D resolveEndpoint(const Endpoint &endpoint,
                                     const QVector<QVector3D> &baseVertices,
                                     const QHash<QString, QVector<int>> &jointVertexGroups,
                                     float rigScaleFactor);
    bool buildBindHierarchy(QString *error);
    QVector<Bone> m_bones;
    QHash<QString, int> m_indices;
};

} // namespace makeskin
