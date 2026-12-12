#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace makeskin {

struct AvatarStyleProfile
{
    QString id;
    QString displayName;
    QString family;
    int schemaVersion = 1;
    QStringList compatibleBaseMeshes;
    QString topologyFingerprint;
    QString skinShader;
    QString hairShader;
    QString eyeModel;
    QVariantMap materialParameters;
    QHash<QString, QStringList> semanticTargetBindings;
    QStringList unavailableControls;

    bool isValid() const;
    bool isCompatible(const QString &baseMeshId,
                      const QString &topologyHash = QString()) const;

    static bool loadFromFile(const QString &path,
                             AvatarStyleProfile *profile,
                             QString *error = nullptr);
    static bool fromJson(const QByteArray &json,
                         AvatarStyleProfile *profile,
                         QString *error = nullptr);
};

} // namespace makeskin
