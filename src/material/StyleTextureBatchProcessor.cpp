#include "StyleTextureBatchProcessor.h"
#include "DeterministicColorGradeBackend.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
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

bool hashFile(const QString &path, QString *digest)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        if (chunk.isEmpty() && file.error() != QFileDevice::NoError) return false;
        hash.addData(chunk);
    }
    *digest = QString::fromLatin1(hash.result().toHex());
    return true;
}

bool matchesExistingVariant(const StyleTextureProcessRequest &request,
                            const QString &directory,
                            StyleTextureProcessResult *result,
                            QString *error)
{
    const QString manifestPath = QDir(directory).filePath(QStringLiteral("variant.json"));
    QFile manifestFile(manifestPath);
    if (!manifestFile.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("An output directory exists but has no readable variant.json: ") + directory;
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(manifestFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("An existing variant has an invalid provenance manifest: ") + manifestPath;
        return false;
    }
    const QJsonObject manifest = document.object();
    const QString category = QString::fromLatin1(styleAssetCategoryName(request.category));
    if (manifest.value(QStringLiteral("asset_id")).toString() != request.input.assetId ||
        manifest.value(QStringLiteral("material_slot")).toString() != request.input.materialSlot ||
        manifest.value(QStringLiteral("uv_layout_id")).toString() != request.input.uvLayoutId ||
        manifest.value(QStringLiteral("target_style")).toString() != request.profile.styleId ||
        manifest.value(QStringLiteral("strength")).toInt(-1) != request.profile.strength ||
        manifest.value(QStringLiteral("category")).toString() != category ||
        manifest.value(QStringLiteral("preserve_original_design")).toBool() != request.profile.preserveOriginalDesign ||
        manifest.value(QStringLiteral("preserve_source_assets")).toBool() != request.profile.preserveSourceAssets ||
        manifest.value(QStringLiteral("preserve_uv_layout")).toBool() != request.profile.preserveUvLayout ||
        manifest.value(QStringLiteral("preserve_topology")).toBool() != request.profile.preserveTopology ||
        manifest.value(QStringLiteral("preserve_rig_and_weights")).toBool() != request.profile.preserveRigAndWeights ||
        manifest.value(QStringLiteral("region_mask_applied")).toBool() != !request.input.regionMaskPath.isEmpty() ||
        manifest.value(QStringLiteral("region_mask_sha256")).toString() != request.input.regionMaskSha256) {
        if (error) *error = QStringLiteral("An existing variant does not match the requested profile or asset metadata: ") + directory;
        return false;
    }

    const QJsonObject sourceHashes = manifest.value(QStringLiteral("source_maps_sha256")).toObject();
    const QJsonObject outputHashes = manifest.value(QStringLiteral("output_maps_sha256")).toObject();
    const QJsonObject outputMaps = manifest.value(QStringLiteral("maps")).toObject();
    if (sourceHashes.size() != request.input.maps.size() ||
        outputHashes.size() != request.input.maps.size() ||
        outputMaps.size() != request.input.maps.size()) {
        if (error) *error = QStringLiteral("An existing variant does not contain the exact set of requested texture maps.");
        return false;
    }
    for (const StyleTextureMapInput &map : request.input.maps) {
        const QString channel = QString::fromLatin1(styleTextureChannelName(map.channel));
        QString currentSourceHash;
        if (!hashFile(map.canonicalPath, &currentSourceHash) ||
            currentSourceHash != map.sha256) {
            if (error) *error = QStringLiteral("A source map changed after batch manifest validation: ") + channel;
            return false;
        }
        if (sourceHashes.value(channel).toString() != map.sha256) {
            if (error) *error = QStringLiteral("An existing variant was created from different source maps: ") + channel;
            return false;
        }
        const QString relativeOutput = QDir::fromNativeSeparators(
            outputMaps.value(channel).toString());
        if (relativeOutput.isEmpty() || QDir::isAbsolutePath(relativeOutput) ||
            relativeOutput.startsWith(QStringLiteral("../")) ||
            relativeOutput == QStringLiteral("..")) {
            if (error) *error = QStringLiteral("An existing variant has an unsafe output-map path: ") + channel;
            return false;
        }
        const QFileInfo outputInfo(QDir(directory).filePath(relativeOutput));
        const QString canonicalOutput = outputInfo.canonicalFilePath();
        const QString relativeToVariant = QDir(directory).relativeFilePath(canonicalOutput);
        if (!outputInfo.isFile() || canonicalOutput.isEmpty() ||
            relativeToVariant.startsWith(QStringLiteral("../")) ||
            QDir::isAbsolutePath(relativeToVariant)) {
            if (error) *error = QStringLiteral("An existing variant is missing an output map: ") + channel;
            return false;
        }
        QString actualHash;
        if (!hashFile(canonicalOutput, &actualHash) ||
            actualHash != outputHashes.value(channel).toString()) {
            if (error) *error = QStringLiteral("An existing variant output map failed its SHA-256 check: ") + channel;
            return false;
        }
    }

    result->success = true;
    result->outputDirectory = directory;
    result->outputManifestPath = manifestPath;
    result->outputBaseColorPath = QDir(directory).filePath(
        outputMaps.value(QStringLiteral("base_color")).toString());
    result->algorithmId = manifest.value(QStringLiteral("algorithm")).toString();
    result->warnings.append(QStringLiteral("Skipped: an existing variant matches the current source fingerprints and conversion profile."));
    return true;
}

} // namespace

bool StyleTextureBatchProcessor::process(const StyleTextureBatchRequest &request,
                                         StyleTextureBatchResult *result,
                                         const IStyleTextureBackend *backend,
                                         const StyleTextureBatchProcessor::ProgressCallback &progress,
                                         const StyleTextureBatchProcessor::CancelCallback &cancel)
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
    int currentIndex = 0;
    for (const StyleTextureProcessRequest &material : request.materials) {
        if (cancel && cancel()) {
            result->cancelled = true;
            result->error = QStringLiteral("Batch cancelled between material slots; completed variants were retained.");
            return false;
        }
        ++currentIndex;
        StyleTextureBatchItemResult item;
        item.materialSlot = material.input.materialSlot;
        if (progress) progress(item.materialSlot, QStringLiteral("processing"),
                               currentIndex, request.materials.size());
        const QString outputDirectory = QDir(material.outputRoot).filePath(
            material.input.assetId + QLatin1Char('/') + material.profile.styleId +
            QLatin1Char('/') + material.input.materialSlot);
        if (QFileInfo::exists(outputDirectory)) {
            QString existingError;
            if (!matchesExistingVariant(material, outputDirectory, &item.result, &existingError)) {
                item.result.error = existingError;
                result->items.append(item);
                result->error = QStringLiteral("Batch stopped at material slot '%1': %2")
                    .arg(item.materialSlot, existingError);
                if (progress) progress(item.materialSlot, QStringLiteral("failed"),
                                       currentIndex, request.materials.size());
                return false;
            }
            item.skipped = true;
            result->items.append(item);
            ++result->skippedCount;
            if (progress) progress(item.materialSlot, QStringLiteral("skipped"),
                                   currentIndex, request.materials.size());
            continue;
        }

        StyleTextureProcessor::process(material, &item.result, selectedBackend);
        result->items.append(item);
        if (!item.result.success) {
            result->error = QStringLiteral("Batch stopped at material slot '%1': %2")
                .arg(item.materialSlot, item.result.error);
            if (progress) progress(item.materialSlot, QStringLiteral("failed"),
                                   currentIndex, request.materials.size());
            return false;
        }
        ++result->completedCount;
        if (progress) progress(item.materialSlot, QStringLiteral("completed"),
                               currentIndex, request.materials.size());
    }

    result->success = true;
    return true;
}

} // namespace makeskin
