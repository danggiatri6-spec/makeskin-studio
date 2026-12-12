#include "material/StyleTextureBatchManifest.h"

#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cstdlib>
#include <iostream>

namespace {

void require(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << message << std::endl;
        std::exit(1);
    }
}

QByteArray manifestJson(const QJsonArray &materials, int version = 1)
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("schema_version"), version},
        {QStringLiteral("asset_id"), QStringLiteral("avatar_01")},
        {QStringLiteral("uv_layout_id"), QStringLiteral("mh_uv_v1")},
        {QStringLiteral("category"), QStringLiteral("cloth")},
        {QStringLiteral("materials"), materials}
    }).toJson(QJsonDocument::Compact);
}

QJsonObject material(const QString &slot, const QString &texture,
                     const QString &regionMask = QString())
{
    QJsonObject entry{
        {QStringLiteral("material_slot"), slot},
        {QStringLiteral("maps"), QJsonObject{
            {QStringLiteral("base_color"), texture}
        }}
    };
    if (!regionMask.isEmpty())
        entry.insert(QStringLiteral("region_mask"), regionMask);
    return entry;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temporary;
    require(temporary.isValid(), "temporary directory must be available");

    QImage image(8, 8, QImage::Format_RGBA8888);
    image.fill(Qt::white);
    require(image.save(QDir(temporary.path()).filePath(QStringLiteral("fabric.png"))),
            "fixture texture must be written");
    require(image.save(QDir(temporary.path()).filePath(QStringLiteral("trim.png"))),
            "second fixture texture must be written");
    require(image.save(QDir(temporary.path()).filePath(QStringLiteral("fabric-mask.png"))),
            "fabric mask fixture must be written");
    require(image.save(QDir(temporary.path()).filePath(QStringLiteral("trim-mask.png"))),
            "trim mask fixture must be written");

    const QJsonArray validMaterials{
        material(QStringLiteral("fabric"), QStringLiteral("fabric.png")),
        material(QStringLiteral("trim"), QStringLiteral("trim.png"))
    };
    makeskin::StyleTextureBatchManifest parsed;
    QString error;
    require(makeskin::StyleTextureBatchManifest::fromJson(
                manifestJson(validMaterials), temporary.path(), &parsed, &error),
            "valid two-slot manifest must parse");
    require(parsed.materials.size() == 2, "both material slots must be retained");
    require(parsed.assetId == QStringLiteral("avatar_01"), "asset id must be retained");
    require(parsed.uvLayoutId == QStringLiteral("mh_uv_v1"), "UV layout id must be retained");
    require(parsed.category == makeskin::StyleAssetCategory::Cloth, "category must be retained");
    require(parsed.materials.at(1).materialSlot == QStringLiteral("trim"),
            "slot order must be retained");

    const QJsonArray perSlotMasks{
        material(QStringLiteral("fabric"), QStringLiteral("fabric.png"), QStringLiteral("fabric-mask.png")),
        material(QStringLiteral("trim"), QStringLiteral("trim.png"), QStringLiteral("trim-mask.png"))
    };
    require(makeskin::StyleTextureBatchManifest::fromJson(
                manifestJson(perSlotMasks), temporary.path(), &parsed, &error),
            "per-slot region masks must parse");
    require(!parsed.materials.at(0).regionMaskPath.isEmpty() &&
            !parsed.materials.at(1).regionMaskPath.isEmpty(),
            "each material slot must retain its own region mask");
    require(parsed.materials.at(0).regionMaskPath != parsed.materials.at(1).regionMaskPath,
            "material slots must not share an implicit global mask");

    const QJsonArray duplicateMaterials{
        material(QStringLiteral("fabric"), QStringLiteral("fabric.png")),
        material(QStringLiteral("fabric"), QStringLiteral("trim.png"))
    };
    require(!makeskin::StyleTextureBatchManifest::fromJson(
                manifestJson(duplicateMaterials), temporary.path(), &parsed, &error),
            "duplicate material slots must be rejected");

    require(!makeskin::StyleTextureBatchManifest::fromJson(
                manifestJson(validMaterials, 2), temporary.path(), &parsed, &error),
            "unknown schema versions must be rejected");

    const QByteArray shapeManifest = QJsonDocument(QJsonObject{
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("asset_id"), QStringLiteral("avatar_01")},
        {QStringLiteral("uv_layout_id"), QStringLiteral("mh_uv_v1")},
        {QStringLiteral("category"), QStringLiteral("shape")},
        {QStringLiteral("materials"), validMaterials}
    }).toJson(QJsonDocument::Compact);
    require(!makeskin::StyleTextureBatchManifest::fromJson(
                shapeManifest, temporary.path(), &parsed, &error),
            "shape must be routed to the geometry pipeline");

    const QJsonArray missingBaseColor{
        QJsonObject{
            {QStringLiteral("material_slot"), QStringLiteral("fabric")},
            {QStringLiteral("maps"), QJsonObject{
                {QStringLiteral("normal"), QStringLiteral("fabric.png")}
            }}
        }
    };
    require(!makeskin::StyleTextureBatchManifest::fromJson(
                manifestJson(missingBaseColor), temporary.path(), &parsed, &error),
            "material slots without Base Color must be rejected");

    std::cout << "StyleTextureBatchManifestTests passed" << std::endl;
    return 0;
}
