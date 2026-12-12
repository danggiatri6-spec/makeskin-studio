#pragma once

#include <QHash>
#include <QMatrix4x4>
#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QVector>
#include <QVector3D>

namespace makeskin {

// Strict BVH hierarchy + motion reader. Channel order is preserved exactly as
// declared in the file; sampling returns one local transform per named joint.
class BvhDocument {
public:
    struct Joint {
        QString name;
        QString parent;
        QVector3D offset;
        QStringList channels;
        bool endSite = false;
    };

    bool loadFromFile(const QString &path, QString *error = nullptr);
    bool loadFromData(const QByteArray &data, QString *error = nullptr);

    const QVector<Joint> &joints() const { return m_joints; }
    int frameCount() const { return m_frames.size(); }
    double frameTime() const { return m_frameTime; }
    double duration() const { return m_frames.size() > 1 ? (m_frames.size() - 1) * m_frameTime : 0.0; }
    QString sourceName() const { return m_sourceName; }

    // timeSeconds is clamped or wrapped; translation is in BVH source units.
    bool sampleLocalTransforms(double timeSeconds, bool loop,
                               QHash<QString, QMatrix4x4> *transforms,
                               QString *error = nullptr) const;

private:
    QVector<Joint> m_joints;
    QVector<QVector<double>> m_frames;
    QString m_sourceName;
    double m_frameTime = 0.0;
    int m_channelCount = 0;
};

} // namespace makeskin
