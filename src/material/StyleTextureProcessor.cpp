#include "StyleTextureProcessor.h"
#include "DeterministicColorGradeBackend.h"

#include <QCryptographicHash>
#include <QColorSpace>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>

namespace makeskin {
namespace {

bool safePathComponent(const QString &value)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,95}$"));
    return safe.match(value).hasMatch() && value != QStringLiteral(".") &&
           value != QStringLiteral("..");
}

bool hashFile(const QString &path, QString *digest, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot read file for fingerprint: ") + path;
        return false;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        if (chunk.isEmpty() && file.error() != QFileDevice::NoError) {
            if (error) *error = QStringLiteral("Failed while fingerprinting: ") + path;
            return false;
        }
        hash.addData(chunk);
    }
    *digest = QString::fromLatin1(hash.result().toHex());
    return true;
}

bool writeBytesAtomically(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Cannot create output file: ") + path;
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error) *error = QStringLiteral("Cannot commit output file: ") + path;
        return false;
    }
    return true;
}

bool copyFileAtomically(const QString &source, const QString &destination,
                        QString *error)
{
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open source texture: ") + source;
        return false;
    }
    QSaveFile output(destination);
    if (!output.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Cannot create copied texture: ") + destination;
        return false;
    }
    while (!input.atEnd()) {
        const QByteArray chunk = input.read(1024 * 1024);
        if (chunk.isEmpty() && input.error() != QFileDevice::NoError) {
            if (error) *error = QStringLiteral("Failed reading source texture: ") + source;
            return false;
        }
        if (output.write(chunk) != chunk.size()) {
            if (error) *error = QStringLiteral("Failed writing copied texture: ") + destination;
            return false;
        }
    }
    if (!output.commit()) {
        if (error) *error = QStringLiteral("Failed committing copied texture: ") + destination;
        return false;
    }
    return true;
}

} // namespace

QString StyleTextureProcessor::algorithmId()
{
    return QStringLiteral("makeskin.semi-realistic-color-grade.v1");
}

bool StyleTextureProcessor::process(const StyleTextureProcessRequest &request,
                                    StyleTextureProcessResult *result,
                                    const IStyleTextureBackend *backend)
{
    if (!result) return false;
    *result = StyleTextureProcessResult{};

    QString error;
    if (!request.profile.isValid(&error)) {
        result->error = error;
        return false;
    }
    DeterministicColorGradeBackend defaultBackend;
    const IStyleTextureBackend *selectedBackend = backend ? backend : &defaultBackend;
    if (!selectedBackend->supports(request.profile.styleId, request.category)) {
        result->error = QStringLiteral("No selected texture backend supports this style and asset category.");
        return false;
    }
    if (!request.profile.categories.contains(
            QString::fromLatin1(styleAssetCategoryName(request.category)))) {
        result->error = QStringLiteral("The selected category is not enabled in this conversion profile.");
        return false;
    }
    if (!request.input.isValid(&error)) {
        result->error = error;
        return false;
    }
    if (!safePathComponent(request.input.assetId) ||
        !safePathComponent(request.input.materialSlot)) {
        result->error = QStringLiteral("Asset ID and material slot must be safe path components.");
        return false;
    }
    if (request.outputRoot.trimmed().isEmpty()) {
        result->error = QStringLiteral("An output root is required.");
        return false;
    }

    const StyleTextureMapInput *baseColor = request.input.find(StyleTextureChannel::BaseColor);
    if (!baseColor) {
        result->error = QStringLiteral("A base-color map is required.");
        return false;
    }

    // Decode from a single byte snapshot and fingerprint that exact snapshot.
    // This prevents a source-file change between hashing and image decoding.
    QFile baseColorFile(baseColor->canonicalPath);
    if (!baseColorFile.open(QIODevice::ReadOnly)) {
        result->error = QStringLiteral("Cannot open source Base Color map.");
        return false;
    }
    const QByteArray baseColorBytes = baseColorFile.readAll();
    if (baseColorFile.error() != QFileDevice::NoError) {
        result->error = QStringLiteral("Failed while reading source Base Color map.");
        return false;
    }
    const QString baseColorSnapshotHash = QString::fromLatin1(
        QCryptographicHash::hash(baseColorBytes, QCryptographicHash::Sha256).toHex());
    if (baseColorSnapshotHash != baseColor->sha256) {
        result->error = QStringLiteral("Source Base Color changed after input validation; rebuild the input manifest.");
        return false;
    }
    QImage source;
    if (!source.loadFromData(baseColorBytes) || source.size() != request.input.dimensions) {
        result->error = QStringLiteral("Base-color image could not be decoded at its declared dimensions.");
        return false;
    }

    const QString regionMaskPath = request.input.regionMaskPath.isEmpty()
        ? request.regionMaskPath : request.input.regionMaskPath;
    QImage mask;
    QString regionMaskHash;
    if (!regionMaskPath.isEmpty()) {
        if (!hashFile(regionMaskPath, &regionMaskHash, &error)) {
            result->error = error;
            return false;
        }
        if (!request.input.regionMaskSha256.isEmpty() &&
            regionMaskHash != request.input.regionMaskSha256) {
            result->error = QStringLiteral("Region mask changed after input validation; rebuild the material manifest.");
            return false;
        }
        mask.load(regionMaskPath);
        if (mask.isNull() || mask.size() != source.size()) {
            result->error = QStringLiteral("Region mask must be a readable image with the same dimensions as Base Color.");
            return false;
        }
        mask = mask.convertToFormat(QImage::Format_Grayscale8);
    }

    // Refuse to overwrite a previous variant. Build into a temporary sibling
    // directory and publish it with a directory rename only after every file is ready.
    const QString parentDirectory = QDir(request.outputRoot).filePath(
        request.input.assetId + QLatin1Char('/') + request.profile.styleId);
    const QString outputDirectory = QDir(parentDirectory).filePath(request.input.materialSlot);
    if (QFileInfo::exists(outputDirectory)) {
        result->error = QStringLiteral("Style variant already exists; refusing to overwrite it.");
        return false;
    }
    if (!QDir().mkpath(parentDirectory)) {
        result->error = QStringLiteral("Cannot create style-variant parent directory.");
        return false;
    }
    QTemporaryDir staging(QDir(parentDirectory).filePath(QStringLiteral(".makeskin-style-XXXXXX")));
    if (!staging.isValid()) {
        result->error = QStringLiteral("Cannot create temporary style-variant staging directory.");
        return false;
    }
    const QString stagingDirectory = staging.path();

    const QString baseOutput = QDir(stagingDirectory).filePath(QStringLiteral("base_color.png"));
    StyleTextureTransformRequest transformRequest;
    transformRequest.sourceBaseColor = source;
    transformRequest.regionMask = mask;
    transformRequest.hasRegionMask = !regionMaskPath.isEmpty();
    transformRequest.category = request.category;
    transformRequest.styleId = request.profile.styleId;
    transformRequest.strength = request.profile.strength;
    transformRequest.preserveOriginalDesign = request.profile.preserveOriginalDesign;
    StyleTextureTransformResult transformResult;
    if (!selectedBackend->transform(transformRequest, &transformResult) ||
        !transformResult.success || transformResult.image.isNull()) {
        result->error = transformResult.error.isEmpty()
            ? QStringLiteral("Texture backend failed to produce a valid Base Color image.")
            : transformResult.error;
        return false;
    }
    if (transformResult.image.size() != source.size()) {
        result->error = QStringLiteral("Texture backend changed the source image dimensions.");
        return false;
    }

    // Alpha coverage and color-space metadata are asset invariants, not
    // provider preferences. Enforce them centrally for hair/cards/accessories.
    QImage converted = transformResult.image.convertToFormat(QImage::Format_RGBA8888);
    const QImage sourceRgba = source.convertToFormat(QImage::Format_RGBA8888);
    for (int y = 0; y < converted.height(); ++y) {
        auto *destinationLine = converted.scanLine(y);
        const auto *sourceLine = sourceRgba.constScanLine(y);
        for (int x = 0; x < converted.width(); ++x)
            destinationLine[x * 4 + 3] = sourceLine[x * 4 + 3];
    }
    converted.setColorSpace(source.colorSpace());

    // Region masks are enforced centrally, not delegated to a particular
    // backend/workflow. This guarantees black pixels remain byte-identical
    // in color even when an AI provider ignores or miswires its mask input.
    if (!mask.isNull()) {
        const QImage sourceForBlend = source.convertToFormat(QImage::Format_RGBA8888);
        const QImage maskForBlend = mask.convertToFormat(QImage::Format_Grayscale8);
        for (int y = 0; y < converted.height(); ++y) {
            uchar *destinationLine = converted.scanLine(y);
            const uchar *sourceLine = sourceForBlend.constScanLine(y);
            const uchar *maskLine = maskForBlend.constScanLine(y);
            for (int x = 0; x < converted.width(); ++x) {
                const int coverage = maskLine[x];
                if (coverage >= 255) continue;
                uchar *destinationPixel = destinationLine + x * 4;
                const uchar *sourcePixel = sourceLine + x * 4;
                if (coverage <= 0) {
                    destinationPixel[0] = sourcePixel[0];
                    destinationPixel[1] = sourcePixel[1];
                    destinationPixel[2] = sourcePixel[2];
                    continue;
                }
                const int inverse = 255 - coverage;
                for (int channel = 0; channel < 3; ++channel) {
                    destinationPixel[channel] = static_cast<uchar>(
                        (int(sourcePixel[channel]) * inverse +
                         int(destinationPixel[channel]) * coverage + 127) / 255);
                }
            }
        }
    }

    QSaveFile imageFile(baseOutput);
    if (!imageFile.open(QIODevice::WriteOnly) ||
        !converted.save(&imageFile, "PNG") || !imageFile.commit()) {
        result->error = QStringLiteral("Failed to write converted Base Color map.");
        return false;
    }

    QJsonObject mapHashes;
    QJsonObject outputMaps;
    QJsonObject outputMapHashes;
    for (const StyleTextureMapInput &map : request.input.maps) {
        const QString channel = QString::fromLatin1(styleTextureChannelName(map.channel));
        if (map.channel == StyleTextureChannel::BaseColor) {
            QString digest;
            if (!hashFile(baseOutput, &digest, &error)) {
                result->error = error;
                return false;
            }
            mapHashes.insert(channel, baseColorSnapshotHash);
            outputMaps.insert(channel, QStringLiteral("base_color.png"));
            outputMapHashes.insert(channel, digest);
            result->sourceBaseColorSha256 = baseColorSnapshotHash;
            result->outputBaseColorSha256 = digest;
            continue;
        }

        const QFileInfo sourceInfo(map.canonicalPath);
        const QString suffix = sourceInfo.suffix().isEmpty()
            ? QStringLiteral("bin") : sourceInfo.suffix().toLower();
        const QString outputName = channel + QLatin1Char('.') + suffix;
        const QString outputPath = QDir(stagingDirectory).filePath(outputName);
        if (!copyFileAtomically(map.canonicalPath, outputPath, &error)) {
            result->error = error;
            return false;
        }
        QString copiedHash;
        if (!hashFile(outputPath, &copiedHash, &error)) {
            result->error = error;
            return false;
        }
        if (copiedHash != map.sha256) {
            result->error = QStringLiteral("A source texture changed while it was being copied; rebuild the input manifest.");
            return false;
        }
        mapHashes.insert(channel, map.sha256);
        outputMaps.insert(channel, outputName);
        outputMapHashes.insert(channel, copiedHash);
    }

    QJsonObject manifest;
    manifest.insert(QStringLiteral("schema_version"), 1);
    manifest.insert(QStringLiteral("asset_id"), request.input.assetId);
    manifest.insert(QStringLiteral("material_slot"), request.input.materialSlot);
    manifest.insert(QStringLiteral("uv_layout_id"), request.input.uvLayoutId);
    manifest.insert(QStringLiteral("target_style"), request.profile.styleId);
    manifest.insert(QStringLiteral("strength"), request.profile.strength);
    manifest.insert(QStringLiteral("category"),
                     QString::fromLatin1(styleAssetCategoryName(request.category)));
    manifest.insert(QStringLiteral("algorithm"),
                     transformResult.algorithmId.isEmpty()
                         ? selectedBackend->backendId()
                         : transformResult.algorithmId);
    manifest.insert(QStringLiteral("preserve_original_design"),
                     request.profile.preserveOriginalDesign);
    manifest.insert(QStringLiteral("preserve_source_assets"),
                     request.profile.preserveSourceAssets);
    manifest.insert(QStringLiteral("preserve_uv_layout"),
                     request.profile.preserveUvLayout);
    manifest.insert(QStringLiteral("preserve_topology"),
                     request.profile.preserveTopology);
    manifest.insert(QStringLiteral("preserve_rig_and_weights"),
                     request.profile.preserveRigAndWeights);
    manifest.insert(QStringLiteral("source_maps_sha256"), mapHashes);
    manifest.insert(QStringLiteral("output_maps_sha256"), outputMapHashes);
    manifest.insert(QStringLiteral("maps"), outputMaps);
    manifest.insert(QStringLiteral("dimensions"), QJsonArray{
        request.input.dimensions.width(), request.input.dimensions.height()});
    manifest.insert(QStringLiteral("region_mask_applied"), !regionMaskPath.isEmpty());
    if (!regionMaskPath.isEmpty())
        manifest.insert(QStringLiteral("region_mask_sha256"), regionMaskHash);

    const QString manifestPath = QDir(stagingDirectory).filePath(QStringLiteral("variant.json"));
    const QByteArray manifestBytes = QJsonDocument(manifest).toJson(QJsonDocument::Indented);
    if (!writeBytesAtomically(manifestPath, manifestBytes, &error)) {
        result->error = error;
        return false;
    }

    QDir parentDir(parentDirectory);
    if (!parentDir.rename(QFileInfo(stagingDirectory).fileName(),
                          request.input.materialSlot)) {
        result->error = QStringLiteral("Failed to publish completed style variant directory.");
        return false;
    }

    result->success = true;
    result->outputDirectory = outputDirectory;
    result->outputManifestPath = QDir(outputDirectory).filePath(QStringLiteral("variant.json"));
    result->outputBaseColorPath = QDir(outputDirectory).filePath(QStringLiteral("base_color.png"));
    result->algorithmId = transformResult.algorithmId.isEmpty()
        ? selectedBackend->backendId() : transformResult.algorithmId;
    result->warnings.append(transformResult.warnings);
    result->warnings.append(QStringLiteral("Non-Base-Color maps are copied unchanged; category-specific map synthesis is not implemented."));
    return true;
}

} // namespace makeskin
