#include "StyleTextureBatchProcessor.h"

#include <QSet>

namespace makeskin {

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
    QSet<QString> slots;

    for (const StyleTextureProcessRequest &material : request.materials) {
        QString validationError;
        if (!material.input.isValid(&validationError)) {
            result->error = QStringLiteral("Invalid material slot '%1': %2")
                .arg(material.input.materialSlot, validationError);
            return false;
        }
        if (material.input.assetId != assetId ||
            material.input.uvLayoutId != uvLayoutId ||
            material.outputRoot != outputRoot ||
            material.profile.styleId != styleId ||
            material.profile.strength != strength ||
            material.category != category) {
            result->error = QStringLiteral("All slots in one batch must share Asset ID, UV Layout ID, output root, style, strength and asset category.");
            return false;
        }
        if (slots.contains(material.input.materialSlot)) {
            result->error = QStringLiteral("Duplicate material slot in batch: ") + material.input.materialSlot;
            return false;
        }
        slots.insert(material.input.materialSlot);
    }

    result->items.reserve(request.materials.size());
    for (const StyleTextureProcessRequest &material : request.materials) {
        StyleTextureBatchItemResult item;
        item.materialSlot = material.input.materialSlot;
        StyleTextureProcessor::process(material, &item.result, backend);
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
