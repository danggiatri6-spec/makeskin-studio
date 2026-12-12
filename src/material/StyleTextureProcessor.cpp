#include "StyleTextureProcessor.h"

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

struct LookParameters {
    double saturation = 1.0;
    double contrast = 1.0;
    double warmth = 0.0;
    double lift = 0.0;
};

LookParameters parametersFor(StyleAssetCategory category)
{
    switch (category) {
    case StyleAssetCategory::Shape:
        return {1.015, 1.025, 0.008, 0.004};
    case StyleAssetCategory::Skin:
        return {0.965, 0.985, 0.018, 0.006};
    case StyleAssetCategory::Cloth:
        return {0.975, 1.025, 0.002, 0.0};
    case StyleAssetCategory::Hair:
        return {0.955, 1.045, 0.004, 0.0};
    case StyleAssetCategory::Shoes:
        return {0.965, 1.035, 0.0, 0.0};
    case StyleAssetCategory::Accessories:
        return {0.985, 1.035, 0.0, 0.0};
    }
    return {};
}

double clamp01(double value)
{
    return std::max(0.0, std::min(1.0, value));
}

double blend(double original, double styled, double amount)
{
    return original + (styled - original) * amount;
}

QImage applyLook(const QImage &source, const QImage *mask,
                 StyleAssetCategory category, int strength)
{
    QImage output = source.convertToFormat(QImage::Format_RGBA8888);
    const LookParameters parameters = parametersFor(category);
    const double amount = static_cast<double>(strength) / 100.0;

    for (int y = 0; y < output.height(); ++y) {
        auto *line = output.scanLine(y);
        const auto *maskLine = mask ? mask->constScanLine(y) : nullptr;
        for (int x = 0; x < output.width(); ++x) {
            uchar *pixel = line + x * 4;
            const double region = maskLine
                ? static_cast<double>(maskLine[x]) / 255.0 : 1.0;
            const double a = amount * region;
            if (a <= 0.0) continue;

            const double red = pixel[0] / 255.0;
            const double green = pixel[1] / 255.0;
            const double blue = pixel[2] / 255.0;
            const double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;

            const double saturation = parameters.saturation;
            const double contrast = parameters.contrast;
            const double targetR = clamp01((luminance + (red - luminance) * saturation - 0.5)
                                           * contrast + 0.5 + parameters.warmth + parameters.lift);
            const double targetG = clamp01((luminance + (green - luminance) * saturation - 0.5)
                                           * contrast + 0.5 + parameters.lift * 0.35);
            const double targetB = clamp01((luminance + (blue - luminance) * saturation - 0.5)
                                           * contrast + 0.5 - parameters.warmth * 0.45 + parameters.lift * 0.15);

            pixel[0] = static_cast<uchar>(std::lround(blend(red, targetR, a) * 255.0));
            pixel[1] = static_cast<uchar>(std::lround(blend(green, targetG, a) * 255.0));
            pixel[2] = static_cast<uchar>(std::lround(blend(blue, targetB, a) * 255.0));
            // Alpha is intentionally untouched, especially for hair cards.
        }
    }
    output.setColorSpace(source.colorSpace());
    return output;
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
                                    StyleTextureProcessResult *result)
{
    if (!result) return false;
    *result = StyleTextureProcessResult{};

    QString error;
    if (!request.profile.isValid(&error)) {
        result->error = error;
        return false;
    }
    if (request.profile.styleId != QStringLiteral("semi_realistic")) {
        result->error = QStringLiteral("This deterministic processor currently supports semi_realistic only.");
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

    QImage mask;
    if (!request.regionMaskPath.isEmpty()) {
        mask.load(request.regionMaskPath);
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
    const QImage converted = applyLook(source, request.regionMaskPath.isEmpty()
        ? nullptr : &mask, request.category, request.profile.strength);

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
    manifest.insert(QStringLiteral("algorithm"), algorithmId());
    manifest.insert(QStringLiteral("preserve_original_design"),
                     request.profile.preserveOriginalDesign);
    manifest.insert(QStringLiteral("source_maps_sha256"), mapHashes);
    manifest.insert(QStringLiteral("output_maps_sha256"), outputMapHashes);
    manifest.insert(QStringLiteral("maps"), outputMaps);
    manifest.insert(QStringLiteral("dimensions"), QJsonArray{
        request.input.dimensions.width(), request.input.dimensions.height()});
    manifest.insert(QStringLiteral("region_mask_applied"), !request.regionMaskPath.isEmpty());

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
    result->algorithmId = algorithmId();
    result->warnings.append(QStringLiteral("This is a deterministic color-grade pass, not generative AI repainting."));
    result->warnings.append(QStringLiteral("Non-Base-Color maps are copied unchanged; category-specific map synthesis is not implemented."));
    return true;
}

} // namespace makeskin
