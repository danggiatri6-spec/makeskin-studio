#include "material/StyleTextureInput.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

static QByteArray manifest(const QString &baseColor, const QString &normal = QString())
{
    QJsonObject maps;
    maps.insert(QStringLiteral("base_color"), baseColor);
    if (!normal.isEmpty()) maps.insert(QStringLiteral("normal"), normal);
    QJsonObject root;
    root.insert(QStringLiteral("asset_id"), QStringLiteral("shirt-001"));
    root.insert(QStringLiteral("uv_layout_id"), QStringLiteral("hm08-clothing-uv-v1"));
    root.insert(QStringLiteral("material_slot"), QStringLiteral("shirt"));
    root.insert(QStringLiteral("maps"), maps);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());

    const QString root = temp.path();
    CHECK(QDir().mkpath(QDir(root).filePath(QStringLiteral("textures"))));
    QImage base(64, 64, QImage::Format_ARGB32);
    base.fill(Qt::white);
    CHECK(base.save(QDir(root).filePath(QStringLiteral("textures/base.png"))));
    QImage normal(64, 64, QImage::Format_RGB32);
    normal.fill(Qt::gray);
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("textures/normal.png"))));

    makeskin::StyleTextureInput input;
    QString error;
    CHECK(makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("textures/base.png"), QStringLiteral("textures/normal.png")),
        root, &input, &error));
    CHECK(input.assetId == QStringLiteral("shirt-001"));
    CHECK(input.dimensions == QSize(64, 64));
    CHECK(input.maps.size() == 2);
    CHECK(input.find(makeskin::StyleTextureChannel::BaseColor) != nullptr);
    CHECK(input.find(makeskin::StyleTextureChannel::Normal) != nullptr);
    CHECK(input.find(makeskin::StyleTextureChannel::BaseColor)->sha256.size() == 64);

    CHECK(!makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("../outside.png")), root, &input, &error));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("missing.png")), root, &input, &error));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("textures/base.png")), QStringLiteral("missing-root"), &input, &error));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("textures/base.png"), QStringLiteral("textures/normal.png")),
        root, nullptr, &error));
    CHECK(!makeskin::StyleTextureInput::fromJson("{broken", root, &input, &error));

    QImage maskImage(64, 64, QImage::Format_Grayscale8);
    maskImage.fill(128);
    CHECK(maskImage.save(QDir(root).filePath(QStringLiteral("textures/mask.png"))));
    QJsonObject maskMaps;
    maskMaps.insert(QStringLiteral("base_color"), QStringLiteral("textures/base.png"));
    QJsonObject maskManifest{
        {QStringLiteral("asset_id"), QStringLiteral("shirt-001")},
        {QStringLiteral("uv_layout_id"), QStringLiteral("hm08-clothing-uv-v1")},
        {QStringLiteral("material_slot"), QStringLiteral("shirt")},
        {QStringLiteral("maps"), maskMaps},
        {QStringLiteral("region_mask"), QStringLiteral("textures/mask.png")}
    };
    CHECK(makeskin::StyleTextureInput::fromJson(
        QJsonDocument(maskManifest).toJson(QJsonDocument::Compact), root, &input, &error));
    CHECK(!input.regionMaskPath.isEmpty());
    CHECK(input.regionMaskSha256.size() == 64);

    maskManifest.insert(QStringLiteral("region_mask"), QStringLiteral("../outside-mask.png"));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        QJsonDocument(maskManifest).toJson(QJsonDocument::Compact), root, &input, &error));

    QImage wrongMaskSize(32, 32, QImage::Format_Grayscale8);
    wrongMaskSize.fill(255);
    CHECK(wrongMaskSize.save(QDir(root).filePath(QStringLiteral("textures/wrong-mask.png"))));
    maskManifest.insert(QStringLiteral("region_mask"), QStringLiteral("textures/wrong-mask.png"));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        QJsonDocument(maskManifest).toJson(QJsonDocument::Compact), root, &input, &error));

    QImage wrongSize(32, 32, QImage::Format_RGB32);
    wrongSize.fill(Qt::gray);
    CHECK(wrongSize.save(QDir(root).filePath(QStringLiteral("textures/wrong.png"))));
    CHECK(!makeskin::StyleTextureInput::fromJson(
        manifest(QStringLiteral("textures/base.png"), QStringLiteral("textures/wrong.png")),
        root, &input, &error));

    return 0;
}
