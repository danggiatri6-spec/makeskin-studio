#include "StyleTextureBatchProcessor.h"
#include "DeterministicColorGradeBackend.h"

#include <QRegularExpression>
#include <QSet>

namespace makeskin {
namespace {

bool safeComponent(const QString &value)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,95}$"));
    return pattern.match(value).hasMatch() &&
           value != QStringLiteral(".") && value != QStringLiteral("..");
}

} // namespace

bool StyleTextureBatchProcessor::process(const StyleTextureBatchRequest &request,
                                         StyleTextureBatchResult *result,
                                         const IStyleTextureBackend *backend)
{
    if (!result) return false;
    *result = StyleTextureBatchResult{};

    if (request.materials.isEmpty()) {
        result->error = QStringLiteral("A material batch must contain at least one material slot.");
        return false;
    }

    const StyleTextureProcessRequest &first = request.materials.first();
    const QString assetId = first.input.assetId;
    const QString uvLayoutId = first.input.uvLayoutId;
    const QString outputRoot = first.outputRoot;
    const QString styleId = first.profile.styleId;
    const int strength = first.profile.strength;
    const StyleAssetCategory category = first.category;
    DeterministicColorGradeBackend defaultBackend;
    const IStyleTextureBackend *selectedBackend = backend ? backend : &defaultBackend;
    QSet<QString> materialSlots;

    // Preflight every slot before publishing any output. This catches metadata,
    // profile, backend and path errors without leaving a half-started batch.
    for (const StyleTextureProcessRequest &material : request.materials) {
        QString validationError;
        if (!material.input.isValid(&validationError)) {
            result->error = QStringLiteral("Invalid material slot '%1': %2")
                .arg(material.input.materialSlot, validationError);
            return false;
        }
        if (!material.profile.isValid(&validationError)) {
            result->error = QStringLiteral("Invalid conversion profile for slot '%1': %2")
                .arg(material.input.materialSlot, validationError);
            return false;
        }
        if (!safeComponent(material.input.assetId) ||
            !safeComponent(material.input.materialSlot)) {
            result->error = QStringLiteral("Asset ID and material slot must be safe path components.");
            return false;
        }
        if (material.input.assetId != assetId ||
            material.input.uvLayoutId != uvLayoutId ||
            material.outputRoot != outputRoot ||
            material.profile.styleId != styleId ||
            material.profile.strength != strength ||
            material.profile.preserveOriginalDesign != first.profile.preserveOriginalDesign ||
            material.profile.preserveSourceAssets != first.profile.preserveSourceAssets ||
            material.profile.preserveUvLayout != first.profile.preserveUvLayout ||
            material.profile.preserveTopology != first.profile.preserveTopology ||
            material.profile.preserveRigAndWeights != first.profile.preserveRigAndWeights ||
            material.profile.categories != first.profile.categories ||
            material.category != category) {
            result->error = QStringLiteral("All material slots in one batch must share Asset ID, UV Layout ID, output root, style, strength, design-preservation setting and asset category.");
            return false;
        }
        if (!material.profile.categories.contains(
                QString::fromLatin1(styleAssetCategoryName(material.category)))) {
            result->error = QStringLiteral("The selected category is not enabled in the conversion profile.");
            return false;
        }
        if (!selectedBackend->supports(material.profile.styleId, material.category)) {
            result->error = QStringLiteral("The selected texture backend does not support this batch style and category.");
            return false;
        }
        if (materialSlots.contains(material.input.materialSlot)) {
            result->error = QStringLiteral("Duplicate material slot in batch: ") + material.input.materialSlot;
            return false;
        }
        materialSlots.insert(material.input.materialSlot);
    }

    result->items.reserve(request.materials.size());
    for (const StyleTextureProcessRequest &material : request.materials) {
        StyleTextureBatchItemResult item;
        item.materialSlot = material.input.materialSlot;
        StyleTextureProcessor::process(material, &item.result, selectedBackend);
        result->items.append(item);
        if (!item.result.success) {
            result->error = QStringLiteral("Batch stopped at material slot '%1': %2")
                .arg(item.materialSlot, item.result.error);
            return false;
        }
        ++result->completedCount;
    }

    result->success = true;
    return true;
}

} // namespace makeskin
