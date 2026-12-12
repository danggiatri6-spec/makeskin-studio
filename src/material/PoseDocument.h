#pragma once

#include "SkeletonDocument.h"

#include <QHash>
#include <QMatrix4x4>
#include <QString>

namespace makeskin {

// MPFB2 pose JSON reader. Produces full local bone transforms from bind-local
// frames plus the pose's rotation and translation deltas.
class PoseDocument {
public:
    bool loadFromFile(const QString &path, QString *error = nullptr);
    bool loadFromJson(const QByteArray &json, QString *error = nullptr);

    QString skeletonType() const { return m_skeletonType; }
    bool hasIkBones() const { return m_hasIkBones; }

    bool buildLocalPose(const SkeletonDocument &skeleton,
                        QHash<QString,QMatrix4x4> *localPose,
                        float spineLengthScale = 1.0f,
                        float shoulderWidthScale = 1.0f,
                        QString *error = nullptr) const;

private:
    struct Rotation {
        QString mode;
        QVector<float> values;
    };
    QString m_skeletonType;
    QHash<QString,Rotation> m_rotations;
    QHash<QString,QVector3D> m_translations;
    bool m_hasIkBones=false;
    float m_originalSpineLength=0.0f;
    float m_originalShoulderWidth=0.0f;
};

} // namespace makeskin
