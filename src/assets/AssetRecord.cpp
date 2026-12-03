#include "AssetRecord.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace {
QJsonArray stringsToJson(const QStringList &values)
{
    QJsonArray result;
    for (const QString &value : values) result.append(value);
    return result;
}

QStringList stringsFromJson(const QJsonValue &value)
{
    QStringList result;
    for (const QJsonValue &entry : value.toArray()) {
        if (entry.isString()) result.append(entry.toString());
    }
    return result;
}

bool matchesRequired(const QString &actual, const QString &required)
{
    return required.isEmpty() || (!actual.isEmpty() && actual == required);
}
}

QString AssetRecord::stableId(const QString &provider, const QString &path)
{
    const QByteArray identity = (provider.trimmed().toLower() + QLatin1Char(':') +
                                 path.trimmed().replace('\\', '/')).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(
        identity, QCryptographicHash::Sha256).toHex().left(24));
}

QJsonObject AssetRecord::toJson() const
{
    QJsonObject json;
    json.insert("schemaVersion", 1);
    json.insert("id", id);
    json.insert("providerId", providerId);
    json.insert("sourceRepository", sourceRepository);
    json.insert("sourceRevision", sourceRevision);
    json.insert("assetType", assetType);
    json.insert("nativeFormat", nativeFormat);
    json.insert("filePath", filePath);
    json.insert("relativePath", relativePath);
    json.insert("licenseId", licenseId);
    json.insert("licenseUrl", licenseUrl);
    json.insert("author", author);
    json.insert("attributionRequired", attributionRequired);
    json.insert("redistributionAllowed", redistributionAllowed);
    json.insert("licenseEvidencePath", licenseEvidencePath);
    json.insert("meshProfileId", meshProfileId);
    json.insert("topologyHash", topologyHash);
    json.insert("vertexCount", vertexCount);
    json.insert("faceCount", faceCount);
    json.insert("uvProfileId", uvProfileId);
    json.insert("uvSetNames", stringsToJson(uvSetNames));
    json.insert("skeletonProfileId", skeletonProfileId);
    json.insert("boneNamesHash", boneNamesHash);
    json.insert("dependencies", stringsToJson(dependencies));
    json.insert("materialChannels", stringsToJson(materialChannels));
    json.insert("formatParseStatus", formatParseStatus);
    json.insert("parserDiagnostics", stringsToJson(parserDiagnostics));
    json.insert("compatibilityStatus", compatibilityStatus);
    json.insert("compatibilityReasons", stringsToJson(compatibilityReasons));
    return json;
}

AssetRecord AssetRecord::fromJson(const QJsonObject &json)
{
    AssetRecord asset;
    asset.id = json.value("id").toString();
    asset.providerId = json.value("providerId").toString();
    asset.sourceRepository = json.value("sourceRepository").toString();
    asset.sourceRevision = json.value("sourceRevision").toString();
    asset.assetType = json.value("assetType").toString();
    asset.nativeFormat = json.value("nativeFormat").toString();
    asset.filePath = json.value("filePath").toString();
    asset.relativePath = json.value("relativePath").toString();
    asset.licenseId = json.value("licenseId").toString();
    asset.licenseUrl = json.value("licenseUrl").toString();
    asset.author = json.value("author").toString();
    asset.attributionRequired = json.value("attributionRequired").toBool();
    asset.redistributionAllowed = json.value("redistributionAllowed").toBool();
    asset.licenseEvidencePath = json.value("licenseEvidencePath").toString();
    asset.meshProfileId = json.value("meshProfileId").toString();
    asset.topologyHash = json.value("topologyHash").toString();
    asset.vertexCount = json.value("vertexCount").toInt(-1);
    asset.faceCount = json.value("faceCount").toInt(-1);
    asset.uvProfileId = json.value("uvProfileId").toString();
    asset.uvSetNames = stringsFromJson(json.value("uvSetNames"));
    asset.skeletonProfileId = json.value("skeletonProfileId").toString();
    asset.boneNamesHash = json.value("boneNamesHash").toString();
    asset.dependencies = stringsFromJson(json.value("dependencies"));
    asset.materialChannels = stringsFromJson(json.value("materialChannels"));
    asset.formatParseStatus = json.value("formatParseStatus").toString("uninspected");
    asset.parserDiagnostics = stringsFromJson(json.value("parserDiagnostics"));
    asset.compatibilityStatus = json.value("compatibilityStatus").toString("unknown");
    asset.compatibilityReasons = stringsFromJson(json.value("compatibilityReasons"));
    return asset;
}

AssetCompatibilityResult AssetCompatibility::evaluate(
    const AssetRecord &asset, const AssetCompatibilityProfile &target)
{
    AssetCompatibilityResult result;
    auto reject = [&result](const QString &reason) {
        result.status = QStringLiteral("incompatible");
        result.reasons.append(reason);
    };
    auto unknown = [&result](const QString &reason) {
        if (result.status != QStringLiteral("incompatible"))
            result.status = QStringLiteral("candidate");
        result.reasons.append(reason);
    };

    if (asset.assetType.isEmpty() || target.assetType.isEmpty()) {
        unknown(QStringLiteral("Asset type or target type is unknown."));
    } else if (asset.assetType != target.assetType) {
        reject(QStringLiteral("Asset type does not match the target."));
    }

    if (asset.assetType == QStringLiteral("morph_target")) {
        if (asset.topologyHash.isEmpty() || target.topologyHash.isEmpty())
            unknown(QStringLiteral("Morph target topology identity is missing."));
        else if (asset.topologyHash != target.topologyHash)
            reject(QStringLiteral("Morph target topology hash mismatch; vertex order must be identical."));
    }

    if (!matchesRequired(asset.meshProfileId, target.meshProfileId))
        reject(QStringLiteral("Base mesh profile mismatch or missing."));
    if (!matchesRequired(asset.uvProfileId, target.uvProfileId))
        reject(QStringLiteral("UV profile mismatch or missing."));
    if (!matchesRequired(asset.skeletonProfileId, target.skeletonProfileId))
        reject(QStringLiteral("Skeleton profile mismatch or missing."));

    const QSet<QString> available(asset.dependencies.cbegin(), asset.dependencies.cend());
    for (const QString &dependency : target.requiredDependencies) {
        if (!available.contains(dependency))
            unknown(QStringLiteral("Required dependency is not confirmed: %1").arg(dependency));
    }

    if (result.status == QStringLiteral("unknown"))
        result.status = QStringLiteral("compatible");
    if (result.status == QStringLiteral("compatible"))
        result.reasons.append(QStringLiteral("Declared profiles match; visual validation is still required."));
    return result;
}

bool AssetCompatibility::mayRedistribute(const AssetRecord &asset, QString *reason)
{
    if (asset.licenseId.trimmed().isEmpty() ||
        asset.licenseId.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) == 0) {
        if (reason) *reason = QStringLiteral("License is unknown; keep this asset local-only.");
        return false;
    }
    if (!asset.redistributionAllowed) {
        if (reason) *reason = QStringLiteral("Redistribution is not explicitly permitted by recorded license evidence.");
        return false;
    }
    if (asset.attributionRequired && asset.author.trimmed().isEmpty()) {
        if (reason) *reason = QStringLiteral("Attribution is required but the author is missing.");
        return false;
    }
    if (asset.licenseEvidencePath.trimmed().isEmpty()) {
        if (reason) *reason = QStringLiteral("License evidence is missing; redistribution is blocked.");
        return false;
    }
    if (reason) reason->clear();
    return true;
}
