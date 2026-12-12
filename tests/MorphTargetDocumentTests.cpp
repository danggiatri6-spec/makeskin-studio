#include "material/MorphTargetDocument.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QStringList>
#include <cmath>
#include <zlib.h>

static bool check(bool condition, const char *message)
{
    if (!condition) qCritical() << "FAILED:" << message;
    return condition;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!check(dir.isValid(), "temporary directory")) return 1;

    const QString path = dir.filePath("shape.target");
    {
        QFile file(path);
        if (!check(file.open(QIODevice::WriteOnly | QIODevice::Text), "open parser fixture")) return 1;
        file.write("# basemesh hm08\n12 0.1 0.25 -0.3\n18 -0.2 0 0.4\n");
    }

    makeskin::MorphTargetDocument document;
    std::string error;
    if (!check(document.loadFromFile(path.toStdString(), &error), "parse target fixture")) return 1;
    if (!check(document.deltas().size() == 2, "fixture delta count")) return 1;
    if (!check(document.baseMesh() == "hm08", "fixture basemesh")) return 1;
    if (!check(document.maximumVertexIndex() == 18, "fixture maximum index")) return 1;
    const QVector3D first = document.deltas()[0].offset;
    if (!check(std::abs(first.x() - 0.1f) < 0.0001f, "X coordinate")) return 1;
    if (!check(std::abs(first.y() - 0.3f) < 0.0001f, "inverted Y coordinate")) return 1;
    if (!check(std::abs(first.z() - 0.25f) < 0.0001f, "Z coordinate")) return 1;

    const QString gzipPath = dir.filePath("shape.target.gz");
    {
        const QByteArray payload("# basemesh hm08\\n7 0.25 0.5 -0.75\\n");
        gzFile gzip = gzopen(gzipPath.toLocal8Bit().constData(), "wb");
        if (!check(gzip != nullptr, "create gzip morph fixture")) return 1;
        const int written = gzwrite(gzip, payload.constData(), unsigned(payload.size()));
        const int closeStatus = gzclose(gzip);
        if (!check(written == payload.size() && closeStatus == Z_OK, "write gzip morph fixture")) return 1;
    }
    if (!check(document.loadFromFile(gzipPath.toStdString(), &error), "parse native .target.gz fixture")) {
        qCritical() << QString::fromStdString(error);
        return 1;
    }
    if (!check(document.baseMesh() == "hm08" && document.deltas().size() == 1,
               "gzip morph metadata and delta")) return 1;
    if (!check(document.maximumVertexIndex() == 7, "gzip morph maximum index")) return 1;

    const QString duplicatePath = dir.filePath("duplicate.target");
    {
        QFile file(duplicatePath);
        if (!check(file.open(QIODevice::WriteOnly | QIODevice::Text), "open duplicate fixture")) return 1;
        file.write("1 0 0 0\n1 0 0 0\n");
    }
    if (!check(!document.loadFromFile(duplicatePath.toStdString(), &error), "reject duplicate vertex index")) return 1;

    const QStringList muscleTargets = {
        "assets/makehuman/morphs/muscle/male-young-averageweight/minmuscle.target",
        "assets/makehuman/morphs/muscle/male-young-averageweight/maxmuscle.target",
        "assets/makehuman/morphs/muscle/female-young-averageweight/minmuscle.target",
        "assets/makehuman/morphs/muscle/female-young-averageweight/maxmuscle.target"
    };
    for (const QString &assetPath : muscleTargets) {
        if (!check(QFileInfo::exists(assetPath), "bundled muscle target exists")) return 1;
        if (!check(document.loadFromFile(assetPath.toStdString(), &error), "parse bundled muscle target")) {
            qCritical() << QString::fromStdString(error) << assetPath;
            return 1;
        }
        if (!check(document.baseMesh() == "hm08", "bundled muscle target declares hm08")) return 1;
        if (!check(document.maximumVertexIndex() < 19158, "bundled muscle target indices fit hm08 reference mesh")) return 1;
        if (!check(document.deltas().size() > 5000, "bundled muscle target has meaningful sparse data")) return 1;
    }

    const QStringList regionalTargets = {
        "assets/makehuman/morphs/muscle/regions/chest/decrease.target",
        "assets/makehuman/morphs/muscle/regions/chest/increase.target",
        "assets/makehuman/morphs/muscle/regions/back/decrease.target",
        "assets/makehuman/morphs/muscle/regions/back/increase.target"
    };
    for (const QString &assetPath : regionalTargets) {
        if (!check(QFileInfo::exists(assetPath), "bundled regional target exists")) return 1;
        if (!check(document.loadFromFile(assetPath.toStdString(), &error), "parse bundled regional target")) {
            qCritical() << QString::fromStdString(error) << assetPath;
            return 1;
        }
        if (!check(document.baseMesh() == "hm08", "regional target declares hm08")) return 1;
        if (!check(document.maximumVertexIndex() < 19158, "regional target indices fit hm08 reference mesh")) return 1;
        if (!check(document.deltas().size() >= 400, "regional target has meaningful sparse data")) return 1;
    }
    return 0;
}
