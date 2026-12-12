#include "AvatarStyleProfile.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace makeskin {
namespace {
QStringList stringList(const QJsonValue &value)
{
    QStringList result;
    if (!value.isArray()) return result;
    for (const auto &entry : value.toArray()) {
        if (entry.isString() && !entry.toString().trimmed().isEmpty())
            result.append(entry.toString().trimmed());
    }
    return result;
}
}

bool AvatarStyleProfile::isValid() const
{
    return schemaVersion == 1 && !id.trimmed().isEmpty() &&
           !displayName.trimmed().isEmpty() &&
           (family == QStringLiteral("semi_realistic") ||
            family == QStringLiteral("anime")) &&
           !compatibleBaseMeshes.isEmpty();
}

bool AvatarStyleProfile::isCompatible(const QString &baseMeshId,
                                      const QString &topologyHash) const
{
    if (!isValid() || baseMeshId.trimmed().isEmpty() ||
        !compatibleBaseMeshes.contains(baseMeshId))
        return false;
    // An empty profile fingerprint means the profile accepts only the
    // declared base-mesh identity; it does not bypass a fingerprint check
    // when the profile explicitly pins one.
    return topologyFingerprint.isEmpty() ||
           (!topologyHash.isEmpty() && topologyFingerprint == topologyHash);
}

bool AvatarStyleProfile::loadFromFile(const QString &path,
                                      AvatarStyleProfile *profile,
                                      QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open avatar style profile: ") + path;
        return false;
    }
    return fromJson(file.readAll(), profile, error);
}

bool AvatarStyleProfile::fromJson(const QByteArray &json,
                                  AvatarStyleProfile *profile,
                                  QString *error)
{
    if (!profile) {
        if (error) *error = QStringLiteral("Profile output pointer is null.");
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid avatar style JSON: ") + parseError.errorString();
        return false;
    }

    const QJsonObject root = document.object();
    AvatarStyleProfile parsed;
    parsed.schemaVersion = root.value(QStringLiteral("schema_version")).toInt(0);
    parsed.id = root.value(QStringLiteral("id")).toString();
    parsed.displayName = root.value(QStringLiteral("display_name")).toString();
    parsed.family = root.value(QStringLiteral("family")).toString();
    parsed.compatibleBaseMeshes = stringList(root.value(QStringLiteral("compatible_base_meshes")));
    parsed.topologyFingerprint = root.value(QStringLiteral("topology_fingerprint")).toString();

    const QJsonObject materials = root.value(QStringLiteral("materials")).toObject();
    parsed.skinShader = materials.value(QStringLiteral("skin_shader")).toString();
    parsed.hairShader = materials.value(QStringLiteral("hair_shader")).toString();
    parsed.eyeModel = materials.value(QStringLiteral("eye_model")).toString();
    for (auto it = materials.begin(); it != materials.end(); ++it) {
        if (it.value().isObject())
            parsed.materialParameters.insert(it.key(), it.value().toObject().toVariantMap());
    }

    const QJsonObject bindings = root.value(QStringLiteral("semantic_target_bindings")).toObject();
    for (auto it = bindings.begin(); it != bindings.end(); ++it)
        parsed.semanticTargetBindings.insert(it.key(), stringList(it.value()));
    parsed.unavailableControls = stringList(root.value(QStringLiteral("unavailable_controls")));

    if (!parsed.isValid()) {
        if (error) *error = QStringLiteral("Avatar style profile is missing required fields or uses an unsupported schema/family.");
        return false;
    }
    *profile = parsed;
    if (error) error->clear();
    return true;
}

} // namespace makeskin
