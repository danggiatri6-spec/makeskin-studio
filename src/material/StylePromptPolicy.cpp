#include "StylePromptPolicy.h"

namespace makeskin {
namespace {

QString categoryDescription(StyleAssetCategory category)
{
    switch (category) {
    case StyleAssetCategory::Skin:
        return QStringLiteral("human skin texture; keep face, neck, hands and body skin tones coherent, retain natural tonal transitions and believable skin detail");
    case StyleAssetCategory::Cloth:
        return QStringLiteral("garment fabric texture; retain weave direction, seams, stitching, folds, panel boundaries and existing prints");
    case StyleAssetCategory::Hair:
        return QStringLiteral("hair texture for UV-mapped hair cards or strands; retain strand flow, clump structure and fine strand detail");
    case StyleAssetCategory::Shoes:
        return QStringLiteral("footwear material texture; retain upper, sole, heel, trim and material boundaries with realistic leather, fabric or rubber response");
    case StyleAssetCategory::Accessories:
        return QStringLiteral("accessory material texture; retain exact object identity and distinguish metal, glass, leather, fabric, gems and emissive elements");
    case StyleAssetCategory::Shape:
        return {};
    }
    return {};
}

QString categoryNegative(StyleAssetCategory category)
{
    switch (category) {
    case StyleAssetCategory::Skin:
        return QStringLiteral("waxy skin, plastic smoothing, makeup redesign, altered skin tone, painted facial features, pore over-sharpening");
    case StyleAssetCategory::Cloth:
        return QStringLiteral("changed garment design, moved logos, misspelled text, invented embroidery, altered patterns, melted seams, new folds crossing UV islands");
    case StyleAssetCategory::Hair:
        return QStringLiteral("filled transparent regions, opaque background, changed hair silhouette, merged cards, painted halos, lost strand edges");
    case StyleAssetCategory::Shoes:
        return QStringLiteral("changed shoe silhouette, moved sole boundary, invented laces, altered logos, inconsistent left-right design");
    case StyleAssetCategory::Accessories:
        return QStringLiteral("changed accessory shape, invented ornaments, flattened metallic response, lost transparency, unintended glow");
    case StyleAssetCategory::Shape:
        return {};
    }
    return {};
}

} // namespace

StylePromptPolicyResult StylePromptPolicy::build(const StylePromptPolicyRequest &request)
{
    StylePromptPolicyResult result;
    if (request.styleId != QStringLiteral("semi_realistic")) {
        result.error = QStringLiteral("No prompt policy is registered for the requested style.");
        return result;
    }
    if (request.strength < 0 || request.strength > 100) {
        result.error = QStringLiteral("Style strength must be between 0 and 100.");
        return result;
    }
    if (request.category == StyleAssetCategory::Shape) {
        result.error = QStringLiteral("Shape is geometry conversion and cannot use a texture prompt policy.");
        return result;
    }

    const QString description = categoryDescription(request.category);
    if (description.isEmpty()) {
        result.error = QStringLiteral("Unsupported asset category.");
        return result;
    }

    result.supported = true;
    result.positivePrompt = QStringLiteral(
        "Semi-realistic high-quality PBR texture conversion at requested intensity %1/100. "
        "Process the supplied UV texture as a flat 2D image, not as a rendered object. "
        "Keep the original UV layout, island placement, pixel alignment, dimensions and material-region boundaries. "
        "Category guidance: %2. "
        "Improve material believability, coherent micro-detail and physically plausible surface response "
        "without inventing new design elements.")
        .arg(request.strength).arg(description);
    if (request.preserveOriginalDesign) {
        result.positivePrompt += QStringLiteral(" Preserve source identity and original design; do not redesign.");
    }
    result.negativePrompt = categoryNegative(request.category)
        + QStringLiteral(", perspective view, 3D render, lighting baked into albedo, "
                         "UV layout changes, shifted islands, seams between unrelated islands, "
                         "watermark, signature, text, border, crop, resolution change");

    result.preservationRules = {
        QStringLiteral("Keep image dimensions and UV island coordinates unchanged."),
        QStringLiteral("Do not move, add, remove or reinterpret material-region boundaries.")
    };
    if (request.preserveOriginalDesign) {
        result.preservationRules.append(QStringLiteral(
            "Preserve logos, text, embroidery, patterns, color blocking and recognizable design details."));
        result.preservationRules.append(QStringLiteral(
            "Treat the source image as the authoritative design reference; do not redesign it."));
    }
    if (request.category == StyleAssetCategory::Hair) {
        result.preservationRules.append(QStringLiteral(
            "Preserve the original alpha channel and transparent hair-card coverage exactly."));
    }
    if (request.category == StyleAssetCategory::Cloth) {
        result.preservationRules.append(QStringLiteral(
            "Keep garment prints, labels, seams and stitching anchored to their original UV positions."));
    }
    if (request.category == StyleAssetCategory::Skin) {
        result.preservationRules.append(QStringLiteral(
            "Maintain consistent face-to-neck-to-body skin color relationships."));
    }
    if (request.category == StyleAssetCategory::Shoes) {
        result.preservationRules.append(QStringLiteral(
            "Keep sole, upper, heel and trim regions distinct and in their original positions."));
    }
    if (request.category == StyleAssetCategory::Accessories) {
        result.preservationRules.append(QStringLiteral(
            "Preserve transparency, metallic, roughness and emissive semantics; do not bake them into Base Color."));
    }
    return result;
}

} // namespace makeskin
