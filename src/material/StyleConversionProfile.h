#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace makeskin {

enum class StyleAssetCategory {
    Shape,
    Skin,
    Cloth,
    Hair,
    Shoes,
    Accessories
};

enum class StyleConversionStage {
    Geometry,
    Texture,
    Material
};

struct StyleConversionPlanItem {
    StyleAssetCategory category = StyleAssetCategory::Skin;
    QVector<StyleConversionStage> stages;
    int strength = 65;
    bool preserveDesign = true;
    bool preserveSourceAssets = true;
    bool preserveUvLayout = true;
    bool preserveTopology = true;
    bool preserveRigAndWeights = true;
};

struct StyleConversionProfile {
    int schemaVersion = 1;
    QString styleId = QStringLiteral("semi_realistic");
    int strength = 65;
    bool preserveOriginalDesign = true;
    bool preserveSourceAssets = true;
    bool preserveUvLayout = true;
    bool preserveTopology = true;
    bool preserveRigAndWeights = true;
    QStringList categories{
        QStringLiteral("shape"),
        QStringLiteral("skin"),
        QStringLiteral("cloth"),
        QStringLiteral("hair"),
        QStringLiteral("shoes"),
        QStringLiteral("accessories")
    };

    static StyleConversionProfile defaults();
    static QStringList supportedStyles();
    static QStringList supportedCategories();

    bool isValid(QString *error = nullptr) const;
    QVector<StyleConversionPlanItem> buildPlan() const;

    QJsonObject toJson() const;
    static bool fromJson(const QByteArray &json,
                         StyleConversionProfile *profile,
                         QString *error = nullptr);
};

const char *styleAssetCategoryName(StyleAssetCategory category) noexcept;

} // namespace makeskin
