#include "material/StyleConversionProfile.h"
#include "material/StyleTextureInput.h"
#include "material/StyleTextureProcessor.h"
#include "material/IStyleTextureBackend.h"
#include "ui/RegionMaskEditorDialog.h"

#include <QApplication>
#include <QMouseEvent>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        std::fflush(stderr); \
        return 1; \
    } \
} while (false)

class PassThroughTestBackend final : public makeskin::IStyleTextureBackend {
public:
    mutable bool receivedRegionMask = false;
    QString backendId() const override { return QStringLiteral("test.pass-through.v1"); }
    bool supports(const QString &styleId, makeskin::StyleAssetCategory) const override
    {
        return styleId == QStringLiteral("anime");
    }
    bool transform(const makeskin::StyleTextureTransformRequest &request,
                   makeskin::StyleTextureTransformResult *result) const override
    {
        if (!result || request.sourceBaseColor.isNull()) return false;
        receivedRegionMask = request.hasRegionMask && !request.regionMask.isNull();
        result->success = true;
        result->image = request.sourceBaseColor.convertToFormat(QImage::Format_RGBA8888);
        result->image.fill(QColor(200, 180, 160, 255));
        result->algorithmId = backendId();
        return true;
    }
};

static QByteArray makeManifest()
{
    QJsonObject maps;
    maps.insert(QStringLiteral("base_color"), QStringLiteral("base.png"));
    maps.insert(QStringLiteral("normal"), QStringLiteral("normal.png"));
    maps.insert(QStringLiteral("roughness"), QStringLiteral("roughness.png"));
    maps.insert(QStringLiteral("metallic"), QStringLiteral("metallic.png"));
    maps.insert(QStringLiteral("ambient_occlusion"), QStringLiteral("ao.png"));
    maps.insert(QStringLiteral("emissive"), QStringLiteral("emissive.png"));
    maps.insert(QStringLiteral("opacity"), QStringLiteral("opacity.png"));
    QJsonObject root;
    root.insert(QStringLiteral("asset_id"), QStringLiteral("shirt-01"));
    root.insert(QStringLiteral("uv_layout_id"), QStringLiteral("shirt-uv-v1"));
    root.insert(QStringLiteral("material_slot"), QStringLiteral("shirt"));
    root.insert(QStringLiteral("maps"), maps);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

int main(int argc, char **argv)
{
    // The canvas interaction test runs in a headless CI worker.
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString root = temp.path();
    QImage base(32, 32, QImage::Format_ARGB32);
    base.fill(QColor(180, 120, 90, 127));
    CHECK(base.save(QDir(root).filePath(QStringLiteral("base.png"))));
    QImage normal(32, 32, QImage::Format_RGB32);
    normal.fill(QColor(128, 128, 255));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("normal.png"))));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("roughness.png"))));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("metallic.png"))));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("ao.png"))));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("emissive.png"))));
    CHECK(normal.save(QDir(root).filePath(QStringLiteral("opacity.png"))));

    makeskin::StyleTextureInput input;
    QString error;
    CHECK(makeskin::StyleTextureInput::fromJson(makeManifest(), root, &input, &error));

    auto profile = makeskin::StyleConversionProfile::defaults();
    makeskin::StyleTextureProcessRequest request;
    request.input = input;
    request.profile = profile;
    request.category = makeskin::StyleAssetCategory::Skin;
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants"));

    makeskin::StyleTextureProcessResult result;
    CHECK(makeskin::StyleTextureProcessor::process(request, &result));
    CHECK(result.success);
    CHECK(QFileInfo::exists(result.outputManifestPath));
    CHECK(QFileInfo::exists(result.outputBaseColorPath));
    CHECK(result.sourceBaseColorSha256.size() == 64);
    CHECK(result.outputBaseColorSha256.size() == 64);
    CHECK(result.sourceBaseColorSha256 != result.outputBaseColorSha256);

    QImage output(result.outputBaseColorPath);
    CHECK(!output.isNull());
    CHECK(output.size() == base.size());
    CHECK(qAbs(output.pixelColor(0, 0).alpha() - base.pixelColor(0, 0).alpha()) <= 1);
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("normal.png"))));
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("roughness.png"))));
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("metallic.png"))));
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("ambient_occlusion.png"))));
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("emissive.png"))));
    CHECK(QFileInfo::exists(QDir(result.outputDirectory).filePath(QStringLiteral("opacity.png"))));

    QFile sourceFile(QDir(root).filePath(QStringLiteral("base.png")));
    CHECK(sourceFile.open(QIODevice::ReadOnly));
    const QByteArray originalBytes = sourceFile.readAll();
    sourceFile.close();
    CHECK(!originalBytes.isEmpty());
    CHECK(QString::fromLatin1(QCryptographicHash::hash(
        originalBytes, QCryptographicHash::Sha256).toHex()) == input.find(
            makeskin::StyleTextureChannel::BaseColor)->sha256);

    request.category = makeskin::StyleAssetCategory::Cloth;
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-second"));
    request.regionMaskPath = QDir(root).filePath(QStringLiteral("mask.png"));
    QImage mask(32, 32, QImage::Format_Grayscale8);
    mask.fill(0);
    CHECK(mask.save(request.regionMaskPath));
    CHECK(makeskin::StyleTextureProcessor::process(request, &result));
    QImage maskedOutput(result.outputBaseColorPath);
    CHECK(maskedOutput.pixelColor(0, 0) == base.pixelColor(0, 0));
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants"));
    CHECK(!makeskin::StyleTextureProcessor::process(request, &result));

    // A manifest-bound region mask is fingerprinted and checked again before
    // processing, so replacing it after validation cannot silently alter output.
    QImage validatedMask(32, 32, QImage::Format_Grayscale8);
    validatedMask.fill(0);
    const QString validatedMaskPath = QDir(root).filePath(QStringLiteral("validated-mask.png"));
    CHECK(validatedMask.save(validatedMaskPath));
    QJsonObject maskedManifest = QJsonDocument::fromJson(makeManifest()).object();
    maskedManifest.insert(QStringLiteral("region_mask"), QStringLiteral("validated-mask.png"));
    makeskin::StyleTextureInput maskedInput;
    CHECK(makeskin::StyleTextureInput::fromJson(
        QJsonDocument(maskedManifest).toJson(QJsonDocument::Compact), root,
        &maskedInput, &error));
    CHECK(maskedInput.regionMaskSha256.size() == 64);
    request.input = maskedInput;
    request.regionMaskPath.clear();
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-validated-mask"));
    CHECK(makeskin::StyleTextureProcessor::process(request, &result));
    QFile variantManifestFile(result.outputManifestPath);
    CHECK(variantManifestFile.open(QIODevice::ReadOnly));
    const QJsonObject variantManifest = QJsonDocument::fromJson(
        variantManifestFile.readAll()).object();
    CHECK(variantManifest.value(QStringLiteral("region_mask_applied")).toBool());
    CHECK(variantManifest.value(QStringLiteral("region_mask_sha256")).toString()
          == maskedInput.regionMaskSha256);

    PassThroughTestBackend manifestMaskBackend;
    request.profile.styleId = QStringLiteral("anime");
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-ai-manifest-mask"));
    CHECK(makeskin::StyleTextureProcessor::process(request, &result, &manifestMaskBackend));
    CHECK(manifestMaskBackend.receivedRegionMask);
    request.profile = profile;

    // The processor, not an optional AI workflow, enforces mask coverage.
    // Black is protected, white is fully transformed, and gray is blended.
    QImage compositeMask(32, 32, QImage::Format_Grayscale8);
    compositeMask.fill(0);
    for (int y = 0; y < compositeMask.height(); ++y) {
        for (int x = 16; x < 24; ++x)
            compositeMask.setPixelColor(x, y, QColor(128, 128, 128));
        for (int x = 24; x < compositeMask.width(); ++x)
            compositeMask.setPixelColor(x, y, QColor(255, 255, 255));
    }
    const QString compositeMaskPath = QDir(root).filePath(QStringLiteral("composite-mask.png"));
    CHECK(compositeMask.save(compositeMaskPath));
    request.input = input;
    request.profile.styleId = QStringLiteral("anime");
    request.regionMaskPath = compositeMaskPath;
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-mask-composite"));
    PassThroughTestBackend compositeBackend;
    CHECK(makeskin::StyleTextureProcessor::process(request, &result, &compositeBackend));
    const QImage compositeOutput(result.outputBaseColorPath);
    CHECK(compositeOutput.pixelColor(0, 0).red() == base.pixelColor(0, 0).red());
    CHECK(compositeOutput.pixelColor(31, 0).red() == 200);
    CHECK(qAbs(compositeOutput.pixelColor(20, 0).red() - 190) <= 1);
    CHECK(qAbs(compositeOutput.pixelColor(20, 0).green() - 150) <= 1);
    CHECK(qAbs(compositeOutput.pixelColor(20, 0).blue() - 125) <= 1);

    request.profile = profile;
    request.input = maskedInput;
    request.regionMaskPath.clear();
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-tampered-mask"));
    validatedMask.fill(255);
    CHECK(validatedMask.save(validatedMaskPath));
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-tampered-mask"));
    CHECK(!makeskin::StyleTextureProcessor::process(request, &result));
    CHECK(result.error.contains(QStringLiteral("Region mask changed")));

    request.input = input;

    request.profile.styleId = QStringLiteral("anime");
    CHECK(!makeskin::StyleTextureProcessor::process(request, &result));

    // Provider injection allows a future AI/image-to-image backend without
    // coupling orchestration, source validation or provenance to that vendor.
    PassThroughTestBackend testBackend;
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-injected"));
    CHECK(makeskin::StyleTextureProcessor::process(request, &result, &testBackend));
    CHECK(result.algorithmId == QStringLiteral("test.pass-through.v1"));
    const QImage injectedOutput(result.outputBaseColorPath);
    CHECK(injectedOutput.size() == base.size());
    CHECK(injectedOutput.pixelColor(0, 0).alpha() == base.pixelColor(0, 0).alpha());
    QFile injectedManifestFile(result.outputManifestPath);
    CHECK(injectedManifestFile.open(QIODevice::ReadOnly));
    const QJsonDocument injectedManifest = QJsonDocument::fromJson(injectedManifestFile.readAll());
    CHECK(injectedManifest.object().value(QStringLiteral("algorithm")).toString()
          == QStringLiteral("test.pass-through.v1"));

    request.profile = profile;
    request.input.assetId = QStringLiteral("../escape");
    CHECK(!makeskin::StyleTextureProcessor::process(request, &result));

    // A map modified after manifest validation must never be published as a
    // variant whose provenance claims the previous source fingerprint.
    request.input = input;
    request.profile = profile;
    request.category = makeskin::StyleAssetCategory::Skin;
    request.regionMaskPath.clear();
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants-tampered"));
    QFile tamperedNormal(QDir(root).filePath(QStringLiteral("normal.png")));
    CHECK(tamperedNormal.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(tamperedNormal.write("changed-after-validation") > 0);
    tamperedNormal.close();
    CHECK(!makeskin::StyleTextureProcessor::process(request, &result));

    // Exercise the interactive region mask canvas: paint, erase, undo and redo.
    QImage maskEditorSource(64, 64, QImage::Format_RGB32);
    maskEditorSource.fill(Qt::gray);
    RegionMaskCanvas maskCanvas(maskEditorSource, QImage());
    maskCanvas.resize(520, 360);
    maskCanvas.setBrushSize(8);
    maskCanvas.setPaintWhite(true);
    maskCanvas.show();
    QApplication::processEvents();
    const QPointF maskCenter(260.0, 180.0);
    QMouseEvent paintPress(QEvent::MouseButtonPress, maskCenter,
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&maskCanvas, &paintPress);
    QMouseEvent paintRelease(QEvent::MouseButtonRelease, maskCenter,
                             Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&maskCanvas, &paintRelease);
    CHECK(qGray(maskCanvas.maskImage().pixel(32, 32)) > 200);
    CHECK(maskCanvas.canUndo());
    maskCanvas.undo();
    CHECK(qGray(maskCanvas.maskImage().pixel(32, 32)) == 0);
    CHECK(maskCanvas.canRedo());
    maskCanvas.redo();
    CHECK(qGray(maskCanvas.maskImage().pixel(32, 32)) > 200);
    maskCanvas.setPaintWhite(false);
    const QPointF erasePoint(300.0, 180.0);
    QMouseEvent erasePress(QEvent::MouseButtonPress, erasePoint,
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&maskCanvas, &erasePress);
    QMouseEvent eraseRelease(QEvent::MouseButtonRelease, erasePoint,
                             Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&maskCanvas, &eraseRelease);
    CHECK(qGray(maskCanvas.maskImage().pixel(39, 32)) < 30);
    CHECK(maskCanvas.maskImage().size() == maskEditorSource.size());

    // Soft-edge brush: hardness 0 creates a feathered edge and 50% opacity
    // produces a partially covered center pixel.
    RegionMaskCanvas softCanvas(maskEditorSource, QImage());
    softCanvas.resize(520, 360);
    softCanvas.setBrushSize(20);
    softCanvas.setBrushHardness(0);
    softCanvas.setBrushOpacity(50);
    softCanvas.setPaintWhite(true);
    softCanvas.show();
    QApplication::processEvents();
    QMouseEvent softPress(QEvent::MouseButtonPress, maskCenter,
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&softCanvas, &softPress);
    QMouseEvent softRelease(QEvent::MouseButtonRelease, maskCenter,
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&softCanvas, &softRelease);
    const QImage softMask = softCanvas.maskImage();
    CHECK(qGray(softMask.pixel(32, 32)) >= 100 && qGray(softMask.pixel(32, 32)) <= 155);
    CHECK(qGray(softMask.pixel(42, 32)) < 10);

    softCanvas.fillMask(true);
    CHECK(qGray(softCanvas.maskImage().pixel(0, 0)) == 255);
    softCanvas.undo();
    CHECK(qGray(softCanvas.maskImage().pixel(32, 32)) >= 100);
    softCanvas.fillMask(false);
    CHECK(qGray(softCanvas.maskImage().pixel(32, 32)) == 0);
    softCanvas.undo();
    CHECK(qGray(softCanvas.maskImage().pixel(32, 32)) >= 100);

    return 0;
}
