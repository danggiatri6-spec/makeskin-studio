#include "material/StyleTextureBatchProcessor.h"

#include <QCoreApplication>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QStringList>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

static makeskin::StyleTextureProcessRequest makeSlot(const QString &root,
                                                       const QString &slot,
                                                       const QString &baseFile)
{
    QJsonObject maps;
    maps.insert(QStringLiteral("base_color"), baseFile);
    QJsonObject manifest;
    manifest.insert(QStringLiteral("asset_id"), QStringLiteral("jacket-01"));
    manifest.insert(QStringLiteral("uv_layout_id"), QStringLiteral("jacket-uv-v2"));
    manifest.insert(QStringLiteral("material_slot"), slot);
    manifest.insert(QStringLiteral("maps"), maps);

    makeskin::StyleTextureProcessRequest request;
    QString error;
    const bool valid = makeskin::StyleTextureInput::fromJson(
        QJsonDocument(manifest).toJson(QJsonDocument::Compact), root,
        &request.input, &error);
    if (!valid) qCritical() << error;
    request.profile = makeskin::StyleConversionProfile::defaults();
    request.category = makeskin::StyleAssetCategory::Cloth;
    request.outputRoot = QDir(root).filePath(QStringLiteral("variants"));
    return request;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());

    QImage fabric(32, 32, QImage::Format_ARGB32);
    fabric.fill(QColor(90, 100, 120, 255));
    CHECK(fabric.save(QDir(temp.path()).filePath(QStringLiteral("fabric.png"))));
    QImage lining(32, 32, QImage::Format_ARGB32);
    lining.fill(QColor(180, 170, 150, 255));
    CHECK(lining.save(QDir(temp.path()).filePath(QStringLiteral("lining.png"))));

    makeskin::StyleTextureBatchRequest batch;
    batch.materials.append(makeSlot(temp.path(), QStringLiteral("outer_fabric"), QStringLiteral("fabric.png")));
    batch.materials.append(makeSlot(temp.path(), QStringLiteral("inner_lining"), QStringLiteral("lining.png")));

    makeskin::StyleTextureBatchResult result;
    QStringList progressEvents;
    const auto progress = [&progressEvents](const QString &slot, const QString &state, int, int) {
        progressEvents.append(slot + QLatin1Char(':') + state);
    };
    CHECK(makeskin::StyleTextureBatchProcessor::process(batch, &result, nullptr, progress));
    CHECK(progressEvents == QStringList({
        QStringLiteral("outer_fabric:processing"),
        QStringLiteral("outer_fabric:completed"),
        QStringLiteral("inner_lining:processing"),
        QStringLiteral("inner_lining:completed")
    }));
    CHECK(result.success);
    CHECK(result.completedCount == 2);
    CHECK(result.items.size() == 2);
    CHECK(QFileInfo::exists(QDir(result.items.at(0).result.outputDirectory).filePath(QStringLiteral("base_color.png"))));
    CHECK(QFileInfo::exists(QDir(result.items.at(1).result.outputDirectory).filePath(QStringLiteral("base_color.png"))));

    makeskin::StyleTextureBatchResult resumedResult;
    QStringList resumedEvents;
    const auto resumedProgress = [&resumedEvents](const QString &slot, const QString &state, int, int) {
        resumedEvents.append(slot + QLatin1Char(':') + state);
    };
    CHECK(makeskin::StyleTextureBatchProcessor::process(batch, &resumedResult, nullptr, resumedProgress));
    CHECK(resumedEvents == QStringList({
        QStringLiteral("outer_fabric:processing"),
        QStringLiteral("outer_fabric:skipped"),
        QStringLiteral("inner_lining:processing"),
        QStringLiteral("inner_lining:skipped")
    }));
    CHECK(resumedResult.success);
    CHECK(resumedResult.completedCount == 0);
    CHECK(resumedResult.skippedCount == 2);
    CHECK(resumedResult.items.at(0).skipped);
    CHECK(resumedResult.items.at(1).skipped);

    makeskin::StyleTextureBatchRequest cancellable = batch;
    for (auto &slot : cancellable.materials)
        slot.outputRoot = QDir(temp.path()).filePath(QStringLiteral("cancelled-variants"));
    int cancelChecks = 0;
    makeskin::StyleTextureBatchResult cancelledResult;
    const bool cancelledOk = makeskin::StyleTextureBatchProcessor::process(
        cancellable, &cancelledResult, nullptr, {},
        [&cancelChecks] { return ++cancelChecks > 1; });
    CHECK(!cancelledOk);
    CHECK(cancelledResult.cancelled);
    CHECK(cancelledResult.completedCount == 1);
    CHECK(cancelledResult.items.size() == 1);
    CHECK(QFileInfo::exists(QDir(cancelledResult.items.first().result.outputDirectory)
                            .filePath(QStringLiteral("variant.json"))));

    fabric.fill(QColor(12, 34, 56, 255));
    CHECK(fabric.save(QDir(temp.path()).filePath(QStringLiteral("fabric.png"))));
    makeskin::StyleTextureBatchResult changedSourceResult;
    CHECK(!makeskin::StyleTextureBatchProcessor::process(batch, &changedSourceResult));
    CHECK(changedSourceResult.skippedCount == 0);
    CHECK(changedSourceResult.error.contains(QStringLiteral("source map changed")));

    makeskin::StyleTextureBatchRequest duplicate = batch;
    duplicate.materials[1].input.materialSlot = QStringLiteral("outer_fabric");
    makeskin::StyleTextureBatchResult duplicateResult;
    CHECK(!makeskin::StyleTextureBatchProcessor::process(duplicate, &duplicateResult));
    CHECK(duplicateResult.completedCount == 0);
    CHECK(duplicateResult.error.contains(QStringLiteral("Duplicate material slot")));

    makeskin::StyleTextureBatchRequest mismatched = batch;
    mismatched.materials[1].input.uvLayoutId = QStringLiteral("different-uv");
    makeskin::StyleTextureBatchResult mismatchResult;
    CHECK(!makeskin::StyleTextureBatchProcessor::process(mismatched, &mismatchResult));
    CHECK(mismatchResult.completedCount == 0);

    makeskin::StyleTextureBatchRequest empty;
    makeskin::StyleTextureBatchResult emptyResult;
    CHECK(!makeskin::StyleTextureBatchProcessor::process(empty, &emptyResult));

    return 0;
}
