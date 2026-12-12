#include "material/StyleConversionProfile.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonDocument>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    auto profile = makeskin::StyleConversionProfile::defaults();
    QString error;
    CHECK(profile.isValid(&error));
    CHECK(profile.styleId == QStringLiteral("semi_realistic"));
    CHECK(profile.strength == 65);
    CHECK(profile.preserveOriginalDesign);
    CHECK(profile.preserveSourceAssets);
    CHECK(profile.categories.size() == 6);

    const auto plan = profile.buildPlan();
    CHECK(plan.size() == 6);
    CHECK(plan.at(0).category == makeskin::StyleAssetCategory::Shape);
    CHECK(plan.at(0).stages.contains(makeskin::StyleConversionStage::Geometry));
    CHECK(plan.at(1).category == makeskin::StyleAssetCategory::Skin);
    CHECK(plan.at(1).stages.contains(makeskin::StyleConversionStage::Texture));
    CHECK(plan.at(2).category == makeskin::StyleAssetCategory::Cloth);
    CHECK(plan.at(3).category == makeskin::StyleAssetCategory::Hair);
    CHECK(plan.at(4).category == makeskin::StyleAssetCategory::Shoes);
    CHECK(plan.at(5).category == makeskin::StyleAssetCategory::Accessories);
    for (const auto &item : plan) {
        CHECK(item.strength == 65);
        CHECK(item.preserveDesign);
        CHECK(item.preserveSourceAssets);
        CHECK(item.preserveUvLayout);
        CHECK(item.preserveTopology);
        CHECK(item.preserveRigAndWeights);
    }

    const QByteArray serialized = QJsonDocument(profile.toJson()).toJson(QJsonDocument::Compact);
    makeskin::StyleConversionProfile roundTrip;
    CHECK(makeskin::StyleConversionProfile::fromJson(serialized, &roundTrip, &error));
    CHECK(roundTrip.styleId == profile.styleId);
    CHECK(roundTrip.strength == profile.strength);
    CHECK(roundTrip.categories == profile.categories);
    CHECK(roundTrip.preserveOriginalDesign == profile.preserveOriginalDesign);

    profile.strength = 101;
    CHECK(!profile.isValid(&error));
    profile = makeskin::StyleConversionProfile::defaults();
    profile.categories.clear();
    CHECK(!profile.isValid(&error));
    profile = makeskin::StyleConversionProfile::defaults();
    profile.categories.append(QStringLiteral("cloth"));
    CHECK(!profile.isValid(&error));
    profile = makeskin::StyleConversionProfile::defaults();
    profile.categories = {QStringLiteral("skin"), QStringLiteral("made_up")};
    CHECK(!profile.isValid(&error));
    CHECK(profile.buildPlan().isEmpty());

    makeskin::StyleConversionProfile parsed;
    CHECK(!makeskin::StyleConversionProfile::fromJson("{broken", &parsed, &error));
    CHECK(!makeskin::StyleConversionProfile::fromJson("{}", &parsed, &error));
    CHECK(!makeskin::StyleConversionProfile::fromJson(serialized, nullptr, &error));
    return 0;
}
