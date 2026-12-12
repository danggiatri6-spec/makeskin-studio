#include "StyleTextureInput.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>

namespace makeskin {
namespace {

bool hashFile(const QString &path, QString *digest, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot read texture file: ") + path;
        return false;
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(1024 * 1024);
        if (chunk.isEmpty() && file.error() != QFileDevice::NoError) {
            if (error) *error = QStringLiteral("Failed while hashing texture file: ") + path;
            return false;
        }
        hash.addData(chunk);
    }
    *digest = QString::fromLatin1(hash.result().toHex());
    return true;
}

bool resolveChannel(const QString &name, StyleTextureChannel *channel)
{
    if (name == QStringLiteral("base_color")) *channel = StyleTextureChannel::BaseColor;
    else if (name == QStringLiteral("normal")) *channel = StyleTextureChannel::Normal;
    else if (name == QStringLiteral("roughness")) *channel = StyleTextureChannel::Roughness;
    else if (name == QStringLiteral("metallic")) *channel = StyleTextureChannel::Metallic;
    else if (name == QStringLiteral("ambient_occlusion")) *channel = StyleTextureChannel::AmbientOcclusion;
    else if (name == QStringLiteral("emissive")) *channel = StyleTextureChannel::Emissive;
    else if (name == QStringLiteral("opacity")) *channel = StyleTextureChannel::Opacity;
    else return false;
    return true;
}

bool isInsideRoot(const QString &rootPath, const QString &filePath)
{
    const QString relative = QDir::cleanPath(QDir(rootPath).relativeFilePath(filePath));
    return relative != QStringLiteral(".") &&
           relative != QStringLiteral("..") &&
           !relative.startsWith(QStringLiteral("../")) &&
           !relative.startsWith(QStringLiteral("..\\")) &&
           !QDir::isAbsolutePath(relative);
}

} // namespace

bool StyleTextureInput::isValid(QString *error) const
{
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };
    if (assetId.trimmed().isEmpty())
        return fail(QStringLiteral("Texture asset ID is required."));
    if (uvLayoutId.trimmed().isEmpty())
        return fail(QStringLiteral("Texture UV-layout ID is required."));
    if (materialSlot.trimmed().isEmpty())
        return fail(QStringLiteral("Texture material-slot name is required."));
    if (!dimensions.isValid() || dimensions.width() > 8192 || dimensions.height() > 8192)
        return fail(QStringLiteral("Texture dimensions must be between 1 and 8192 pixels per side."));
    if (!find(StyleTextureChannel::BaseColor))
        return fail(QStringLiteral("A base_color map is required."));
    if (maps.isEmpty())
        return fail(QStringLiteral("At least one texture map is required."));
    if (!regionMaskPath.isEmpty() && regionMaskSha256.size() != 64)
        return fail(QStringLiteral("Region mask is missing its SHA-256 fingerprint."));
    if (regionMaskPath.isEmpty() && !regionMaskSha256.isEmpty())
        return fail(QStringLiteral("Region mask fingerprint was supplied without a mask path."));

    QSet<int> seen;
    for (const auto &map : maps) {
        const int channel = static_cast<int>(map.channel);
        if (seen.contains(channel))
            return fail(QStringLiteral("Duplicate texture channel."));
        seen.insert(channel);
        if (map.dimensions != dimensions)
            return fail(QStringLiteral("All maps in a material set must have identical dimensions."));
        if (map.canonicalPath.isEmpty() || map.sha256.size() != 64)
            return fail(QStringLiteral("Texture map is missing a canonical path or SHA-256 fingerprint."));
    }
    if (error) error->clear();
    return true;
}

const StyleTextureMapInput *StyleTextureInput::find(StyleTextureChannel channel) const noexcept
{
    for (const auto &map : maps)
        if (map.channel == channel) return &map;
    return nullptr;
}

bool StyleTextureInput::fromJson(const QByteArray &json,
                                 const QString &assetRoot,
                                 StyleTextureInput *input,
                                 QString *error)
{
    if (!input) {
        if (error) *error = QStringLiteral("Texture input output pointer is null.");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid texture asset manifest: ") + parseError.errorString();
        return false;
    }

    const QFileInfo rootInfo(assetRoot);
    const QString rootPath = rootInfo.canonicalFilePath();
    if (rootPath.isEmpty() || !rootInfo.isDir()) {
        if (error) *error = QStringLiteral("Texture asset root must be an existing directory.");
        return false;
    }

    const QJsonObject root = document.object();
    StyleTextureInput parsed;
    parsed.assetId = root.value(QStringLiteral("asset_id")).toString();
    parsed.uvLayoutId = root.value(QStringLiteral("uv_layout_id")).toString();
    parsed.materialSlot = root.value(QStringLiteral("material_slot")).toString();

    const QJsonValue mapsValue = root.value(QStringLiteral("maps"));
    if (!mapsValue.isObject()) {
        if (error) *error = QStringLiteral("Texture manifest maps must be an object.");
        return false;
    }

    const QJsonObject mapsObject = mapsValue.toObject();
    for (auto it = mapsObject.begin(); it != mapsObject.end(); ++it) {
        StyleTextureChannel channel;
        if (!resolveChannel(it.key(), &channel)) {
            if (error) *error = QStringLiteral("Unsupported texture channel: ") + it.key();
            return false;
        }
        if (!it.value().isString() || it.value().toString().trimmed().isEmpty()) {
            if (error) *error = QStringLiteral("Texture map path must be a non-empty string.");
            return false;
        }

        const QString relativePath = QDir::fromNativeSeparators(it.value().toString());
        if (QDir::isAbsolutePath(relativePath) || relativePath.startsWith(QStringLiteral("../")) ||
            relativePath == QStringLiteral("..")) {
            if (error) *error = QStringLiteral("Texture map paths must stay inside the asset root.");
            return false;
        }

        const QFileInfo fileInfo(QDir(rootPath).filePath(relativePath));
        const QString canonicalPath = fileInfo.canonicalFilePath();
        if (!fileInfo.isFile() || canonicalPath.isEmpty() ||
            !isInsideRoot(rootPath, canonicalPath)) {
            if (error) *error = QStringLiteral("Texture map is missing or escapes the asset root: ") + relativePath;
            return false;
        }

        constexpr qint64 maxTextureFileBytes = 256LL * 1024LL * 1024LL;
        if (fileInfo.size() < 1 || fileInfo.size() > maxTextureFileBytes) {
            if (error) *error = QStringLiteral("Texture map file size is outside the supported 1–256 MiB range: ") + relativePath;
            return false;
        }

        QImageReader reader(canonicalPath);
        const QSize size = reader.size();
        if (!reader.canRead() || !size.isValid() ||
            size.width() < 1 || size.height() < 1 ||
            size.width() > 8192 || size.height() > 8192) {
            if (error) *error = QStringLiteral("Unsupported, unreadable or oversized texture map: ") + relativePath;
            return false;
        }

        StyleTextureMapInput map;
        map.channel = channel;
        map.relativePath = relativePath;
        map.canonicalPath = canonicalPath;
        map.dimensions = size;
        if (!hashFile(canonicalPath, &map.sha256, error)) return false;
        parsed.maps.append(map);
        if (parsed.dimensions.isEmpty()) parsed.dimensions = size;
        else if (parsed.dimensions != size) {
            if (error) *error = QStringLiteral("Texture maps have mismatched dimensions.");
            return false;
        }
    }

    const QJsonValue maskValue = root.value(QStringLiteral("region_mask"));
    if (!maskValue.isUndefined() && !maskValue.isNull()) {
        if (!maskValue.isString() || maskValue.toString().trimmed().isEmpty()) {
            if (error) *error = QStringLiteral("Region mask path must be a non-empty string when supplied.");
            return false;
        }
        const QString maskRelative = QDir::fromNativeSeparators(maskValue.toString());
        if (QDir::isAbsolutePath(maskRelative) || maskRelative == QStringLiteral("..") ||
            maskRelative.startsWith(QStringLiteral("../"))) {
            if (error) *error = QStringLiteral("Region mask path must stay inside the material asset root.");
            return false;
        }
        const QFileInfo maskInfo(QDir(rootPath).filePath(maskRelative));
        const QString maskCanonical = maskInfo.canonicalFilePath();
        if (!maskInfo.isFile() || maskCanonical.isEmpty() ||
            !isInsideRoot(rootPath, maskCanonical) || maskInfo.size() < 1 ||
            maskInfo.size() > 256LL * 1024LL * 1024LL) {
            if (error) *error = QStringLiteral("Region mask is missing, oversized or escapes the asset root.");
            return false;
        }
        QImageReader maskReader(maskCanonical);
        const QSize maskSize = maskReader.size();
        if (!maskReader.canRead() || maskSize != parsed.dimensions) {
            if (error) *error = QStringLiteral("Region mask must be readable and match the Base Color dimensions.");
            return false;
        }
        parsed.regionMaskPath = maskCanonical;
        if (!hashFile(maskCanonical, &parsed.regionMaskSha256, error)) return false;
    }

    if (!parsed.isValid(error)) return false;
    *input = parsed;
    return true;
}

const char *styleTextureChannelName(StyleTextureChannel channel) noexcept
{
    switch (channel) {
    case StyleTextureChannel::BaseColor: return "base_color";
    case StyleTextureChannel::Normal: return "normal";
    case StyleTextureChannel::Roughness: return "roughness";
    case StyleTextureChannel::Metallic: return "metallic";
    case StyleTextureChannel::AmbientOcclusion: return "ambient_occlusion";
    case StyleTextureChannel::Emissive: return "emissive";
    case StyleTextureChannel::Opacity: return "opacity";
    }
    return "unknown";
}

} // namespace makeskin
