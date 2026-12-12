#include "material/StylePromptPolicy.h"

#include <QCoreApplication>
#include <QDebug>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using namespace makeskin;

    const StyleAssetCategory categories[] = {
        StyleAssetCategory::Skin, StyleAssetCategory::Cloth,
        StyleAssetCategory::Hair, StyleAssetCategory::Shoes,
        StyleAssetCategory::Accessories
    };
    for (const auto category : categories) {
        StylePromptPolicyRequest request;
        request.category = category;
        request.strength = 65;
        request.preserveOriginalDesign = true;
        const auto policy = StylePromptPolicy::build(request);
        CHECK(policy.supported);
        CHECK(!policy.positivePrompt.isEmpty());
        CHECK(!policy.negativePrompt.isEmpty());
        CHECK(policy.positivePrompt.contains(QStringLiteral("65/100")));
        CHECK(policy.positivePrompt.contains(QStringLiteral("UV")));
        CHECK(policy.preservationRules.size() >= 3);
    }

    StylePromptPolicyRequest hair;
    hair.category = StyleAssetCategory::Hair;
    const auto hairPolicy = StylePromptPolicy::build(hair);
    CHECK(hairPolicy.preservationRules.join(QLatin1Char(' ')).contains(
        QStringLiteral("alpha channel")));

    StylePromptPolicyRequest cloth;
    cloth.category = StyleAssetCategory::Cloth;
    const auto clothPolicy = StylePromptPolicy::build(cloth);
    CHECK(clothPolicy.negativePrompt.contains(QStringLiteral("logos")));
    CHECK(clothPolicy.preservationRules.join(QLatin1Char(' ')).contains(
        QStringLiteral("stitching")));

    StylePromptPolicyRequest shape;
    shape.category = StyleAssetCategory::Shape;
    CHECK(!StylePromptPolicy::build(shape).supported);

    StylePromptPolicyRequest invalid;
    invalid.strength = 101;
    CHECK(!StylePromptPolicy::build(invalid).supported);
    invalid.strength = 65;
    invalid.styleId = QStringLiteral("unknown");
    CHECK(!StylePromptPolicy::build(invalid).supported);

    return 0;
}
