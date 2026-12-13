#include "StyleTextureBatchManifest.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSet>

namespace makeskin {
namespace {

bool parseCategory(const QString &name, StyleAssetCategory *category)
{
    if (name == QStringLiteral("skin")) *category = StyleAssetCategory::Skin;
    else if (name == QStringLiteral("cloth")) *category = StyleAssetCategory::Cloth;
    else if (name == QStringLiteral("hair")) *category = StyleAssetCategory::Hair;
    else if (name == QStringLiteral("shoes")) *category = StyleAssetCategory::Shoes;
    else if (name == QStringLiteral("accessories")) *category = StyleAssetCategory::Accessories;
    else return false; // Shape is a geometry pipeline, not a texture batch.
    return true;
}

bool safeId(const QString &value)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,95}$"));
    return pattern.match(value).hasMatch() &&
           value != QStringLiteral(".") && value != QStringLiteral("..");
}

} // namespace

bool StyleTextureBatchManifest::fromJson(const QByteArray &json,
                                         const QString &assetRoot,
                                         StyleTextureBatchManifest *manifest,
                                         QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (!manifest) return fail(QStringLiteral("Batch manifest output pointer is null."));

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return fail(QStringLiteral("Invalid asset batch manifest: ") + parseError.errorString());

    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("schema_version")).toInt(-1);
    if (version != 1)
        return fail(QStringLiteral("Unsupported batch manifest schema_version; expected 1."));

    StyleTextureBatchManifest parsed;
    parsed.schemaVersion = version;
    parsed.assetId = root.value(QStringLiteral("asset_id")).toString().trimmed();
    parsed.uvLayoutId = root.value(QStringLiteral("uv_layout_id")).toString().trimmed();
    if (!safeId(parsed.assetId) || !safeId(parsed.uvLayoutId))
        return fail(QStringLiteral("Batch manifest asset_id and uv_layout_id must be safe identifiers."));

    const QString categoryName = root.value(QStringLiteral("category")).toString();
    if (!parseCategory(categoryName, &parsed.category))
        return fail(QStringLiteral("Batch manifest category must be skin, cloth, hair, shoes or accessories."));

    const QJsonValue materialsValue = root.value(QStringLiteral("materials"));
    if (!materialsValue.isArray())
        return fail(QStringLiteral("Batch manifest materials must be an array."));
    const QJsonArray materials = materialsValue.toArray();
    if (materials.isEmpty() || materials.size() > 64)
        return fail(QStringLiteral("A batch must contain between 1 and 64 material slots."));

    QSet<QString> seenSlots;
    for (int index = 0; index < materials.size(); ++index) {
        if (!materials.at(index).isObject())
            return fail(QStringLiteral("Material entry %1 must be an object.").arg(index));
        const QJsonObject entry = materials.at(index).toObject();
        const QString slot = entry.value(QStringLiteral("material_slot")).toString().trimmed();
        if (!safeId(slot))
            return fail(QStringLiteral("Material entry %1 has an invalid material_slot.").arg(index));
        if (seenSlots.contains(slot))
            return fail(QStringLiteral("Duplicate material_slot in batch manifest: ") + slot);
        seenSlots.insert(slot);

        const QJsonValue mapsValue = entry.value(QStringLiteral("maps"));
        if (!mapsValue.isObject())
            return fail(QStringLiteral("Material slot '%1' must define a maps object.").arg(slot));

        const QJsonObject singleMaterial{
            {QStringLiteral("asset_id"), parsed.assetId},
            {QStringLiteral("uv_layout_id"), parsed.uvLayoutId},
            {QStringLiteral("material_slot"), slot},
            {QStringLiteral("maps"), mapsValue.toObject()},
            {QStringLiteral("region_mask"), entry.value(QStringLiteral("region_mask"))}
        };
        StyleTextureInput input;
        QString inputError;
        if (!StyleTextureInput::fromJson(
                QJsonDocument(singleMaterial).toJson(QJsonDocument::Compact),
                assetRoot, &input, &inputError)) {
            return fail(QStringLiteral("Invalid material slot '%1': %2").arg(slot, inputError));
        }
        parsed.materials.append(input);
    }

    *manifest = parsed;
    if (error) error->clear();
    return true;
}

} // namespace makeskin
