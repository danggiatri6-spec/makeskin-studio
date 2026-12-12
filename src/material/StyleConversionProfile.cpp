#include "StyleConversionProfile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>

namespace makeskin {
namespace {

bool containsExactlyOnce(const QStringList &values, const QString &value)
{
    return values.count(value) == 1;
}

bool parseBool(const QJsonObject &object, const QString &key,
               bool fallback, bool *value)
{
    const QJsonValue entry = object.value(key);
    if (entry.isUndefined()) {
        *value = fallback;
        return true;
    }
    if (!entry.isBool()) return false;
    *value = entry.toBool();
    return true;
}

} // namespace

StyleConversionProfile StyleConversionProfile::defaults()
{
    return StyleConversionProfile{};
}

QStringList StyleConversionProfile::supportedStyles()
{
    return {
        QStringLiteral("realistic"),
        QStringLiteral("semi_realistic"),
        QStringLiteral("anime")
    };
}

QStringList StyleConversionProfile::supportedCategories()
{
    return {
        QStringLiteral("shape"),
        QStringLiteral("skin"),
        QStringLiteral("cloth"),
        QStringLiteral("hair"),
        QStringLiteral("shoes"),
        QStringLiteral("accessories")
    };
}

bool StyleConversionProfile::isValid(QString *error) const
{
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };

    if (schemaVersion != 1)
        return fail(QStringLiteral("Unsupported style-conversion schema version."));
    if (!supportedStyles().contains(styleId))
        return fail(QStringLiteral("Unsupported target style: ") + styleId);
    if (strength < 0 || strength > 100)
        return fail(QStringLiteral("Conversion strength must be between 0 and 100."));
    if (categories.isEmpty())
        return fail(QStringLiteral("At least one asset category must be selected."));

    QSet<QString> seen;
    const QStringList allowed = supportedCategories();
    for (const QString &category : categories) {
        if (!allowed.contains(category))
            return fail(QStringLiteral("Unknown asset category: ") + category);
        if (seen.contains(category))
            return fail(QStringLiteral("Duplicate asset category: ") + category);
        seen.insert(category);
    }

    if (error) error->clear();
    return true;
}

QVector<StyleConversionPlanItem> StyleConversionProfile::buildPlan() const
{
    QVector<StyleConversionPlanItem> result;
    if (!isValid()) return result;

    const auto append = [this, &result](const QString &name,
                                        StyleAssetCategory category) {
        if (!categories.contains(name)) return;
        StyleConversionPlanItem item;
        item.category = category;
        item.strength = strength;
        item.preserveDesign = preserveOriginalDesign;
        item.preserveUvLayout = preserveUvLayout;
        item.preserveTopology = preserveTopology;
        item.preserveRigAndWeights = preserveRigAndWeights;

        if (category == StyleAssetCategory::Shape) {
            item.stages = {StyleConversionStage::Geometry,
                           StyleConversionStage::Material};
        } else {
            item.stages = {StyleConversionStage::Texture,
                           StyleConversionStage::Material};
        }
        result.append(item);
    };

    // Keep this order stable for deterministic UI and batch processing.
    append(QStringLiteral("shape"), StyleAssetCategory::Shape);
    append(QStringLiteral("skin"), StyleAssetCategory::Skin);
    append(QStringLiteral("cloth"), StyleAssetCategory::Cloth);
    append(QStringLiteral("hair"), StyleAssetCategory::Hair);
    append(QStringLiteral("shoes"), StyleAssetCategory::Shoes);
    append(QStringLiteral("accessories"), StyleAssetCategory::Accessories);
    return result;
}

QJsonObject StyleConversionProfile::toJson() const
{
    QJsonArray categoryArray;
    for (const QString &category : categories)
        categoryArray.append(category);

    QJsonObject object;
    object.insert(QStringLiteral("schema_version"), schemaVersion);
    object.insert(QStringLiteral("target_style"), styleId);
    object.insert(QStringLiteral("strength"), strength);
    object.insert(QStringLiteral("preserve_original_design"), preserveOriginalDesign);
    object.insert(QStringLiteral("preserve_source_assets"), preserveSourceAssets);
    object.insert(QStringLiteral("preserve_uv_layout"), preserveUvLayout);
    object.insert(QStringLiteral("preserve_topology"), preserveTopology);
    object.insert(QStringLiteral("preserve_rig_and_weights"), preserveRigAndWeights);
    object.insert(QStringLiteral("categories"), categoryArray);
    return object;
}

bool StyleConversionProfile::fromJson(const QByteArray &json,
                                      StyleConversionProfile *profile,
                                      QString *error)
{
    if (!profile) {
        if (error) *error = QStringLiteral("Style-conversion profile output pointer is null.");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid style-conversion JSON: ") +
                            parseError.errorString();
        return false;
    }

    const QJsonObject object = document.object();
    StyleConversionProfile parsed;
    parsed.schemaVersion = object.value(QStringLiteral("schema_version")).toInt(0);
    parsed.styleId = object.value(QStringLiteral("target_style")).toString();
    parsed.strength = object.value(QStringLiteral("strength")).toInt(-1);

    if (!parseBool(object, QStringLiteral("preserve_original_design"), true,
                   &parsed.preserveOriginalDesign) ||
        !parseBool(object, QStringLiteral("preserve_source_assets"), true,
                   &parsed.preserveSourceAssets) ||
        !parseBool(object, QStringLiteral("preserve_uv_layout"), true,
                   &parsed.preserveUvLayout) ||
        !parseBool(object, QStringLiteral("preserve_topology"), true,
                   &parsed.preserveTopology) ||
        !parseBool(object, QStringLiteral("preserve_rig_and_weights"), true,
                   &parsed.preserveRigAndWeights)) {
        if (error) *error = QStringLiteral("Style-conversion preservation flags must be booleans.");
        return false;
    }

    const QJsonValue categoryValue = object.value(QStringLiteral("categories"));
    if (!categoryValue.isArray()) {
        if (error) *error = QStringLiteral("Style-conversion categories must be an array.");
        return false;
    }
    parsed.categories.clear();
    for (const QJsonValue &entry : categoryValue.toArray()) {
        if (!entry.isString()) {
            if (error) *error = QStringLiteral("Every asset category must be a string.");
            return false;
        }
        parsed.categories.append(entry.toString());
    }

    if (!parsed.isValid(error)) return false;
    *profile = parsed;
    return true;
}

const char *styleAssetCategoryName(StyleAssetCategory category) noexcept
{
    switch (category) {
    case StyleAssetCategory::Shape: return "shape";
    case StyleAssetCategory::Skin: return "skin";
    case StyleAssetCategory::Cloth: return "cloth";
    case StyleAssetCategory::Hair: return "hair";
    case StyleAssetCategory::Shoes: return "shoes";
    case StyleAssetCategory::Accessories: return "accessories";
    }
    return "unknown";
}

} // namespace makeskin
