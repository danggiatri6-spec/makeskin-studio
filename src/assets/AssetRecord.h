#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

struct AssetRecord
{
    QString id;
    QString providerId;
    QString sourceRepository;
    QString sourceRevision;
    QString assetType;
    QString nativeFormat;
    QString filePath;
    QString relativePath;
    QString licenseId;
    QString licenseUrl;
    QString author;
    bool attributionRequired = false;
    bool redistributionAllowed = false;
    QString licenseEvidencePath;
    QString meshProfileId;
    QString topologyHash;
    int vertexCount = -1;
    int faceCount = -1;
    QString uvProfileId;
    QStringList uvSetNames;
    QString skeletonProfileId;
    QString boneNamesHash;
    QStringList dependencies;
    QStringList materialChannels;
    QString formatParseStatus = QStringLiteral("uninspected");
    QStringList parserDiagnostics;
    QString compatibilityStatus = QStringLiteral("unknown");
    QStringList compatibilityReasons;

    static QString stableId(const QString &providerId, const QString &relativePath);
    QJsonObject toJson() const;
    static AssetRecord fromJson(const QJsonObject &json);
};

struct AssetCompatibilityProfile
{
    QString assetType;
    QString meshProfileId;
    QString topologyHash;
    QString uvProfileId;
    QString skeletonProfileId;
    QStringList requiredDependencies;
};

struct AssetCompatibilityResult
{
    QString status = QStringLiteral("unknown");
    QStringList reasons;
    bool canApply() const { return status == QStringLiteral("compatible") ||
                                   status == QStringLiteral("verified"); }
};

class AssetCompatibility
{
public:
    static AssetCompatibilityResult evaluate(
        const AssetRecord &asset, const AssetCompatibilityProfile &target);
    static bool mayRedistribute(const AssetRecord &asset, QString *reason = nullptr);
};
