#include "material/VertexBoneWeights.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <iostream>

namespace {
bool check(bool ok, const char *message)
{
    if (!ok) std::cerr << "FAILED: " << message << "\n";
    return ok;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (!check(dir.isValid(), "temporary directory")) return 1;

    const QString path = dir.filePath("shirt.mhw");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return 1;
    const QByteArray json = R"({
      "name": "Garment weights",
      "version": 110,
      "weights": {
        "upper_arm.L": [[0, 0.8], [1, 0.4]],
        "spine01": [[0, 0.2], [1, 0.6]],
        "mhmask-preserve-volume": []
      }
    })";
    if (file.write(json) != json.size()) return 1;
    file.close();

    makeskin::VertexBoneWeights custom;
    QString error;
    if (!check(custom.loadFromFile(path, 2, &error), "custom MHW file parses")) return 1;
    if (!check(custom.vertexCount() == 2, "expected mesh vertex count retained")) return 1;
    if (!check(custom.hasGroup("mhmask-preserve-volume") &&
               custom.groups().value("mhmask-preserve-volume").isEmpty(),
               "empty mask groups are preserved")) return 1;
    if (!check(std::abs(custom.groups().value("upper_arm.L").value(0) - 0.8f) < 1e-6f,
               "custom bone assignment retained")) return 1;

    QVector<makeskin::ProxyVertexMapping> mappings(2);
    mappings[0].exact = true;
    mappings[0].baseVertex[0] = 0;
    mappings[1].exact = false;
    mappings[1].baseVertex = {{0, 1, 0}};
    mappings[1].weight = {{0.25, 0.75, 0.0}};

    makeskin::VertexBoneWeights inherited;
    if (!check(inherited.remapFromBase(custom.groups(), mappings, &error, 2),
               "base weights remap through proxy mappings")) return 1;
    if (!check(inherited.vertexCount() == 2, "proxy vertex count retained")) return 1;
    if (!check(std::abs(inherited.groups().value("upper_arm.L").value(1) - 0.5f) < 1e-6f,
               "barycentric bone weight interpolation")) return 1;
    if (!check(std::abs(inherited.groups().value("spine01").value(1) - 0.5f) < 1e-6f,
               "second bone weight interpolation")) return 1;

    const QString badPath = dir.filePath("bad.mhw");
    QFile bad(badPath);
    if (!bad.open(QIODevice::WriteOnly)) return 1;
    bad.write(R"({"weights":{"arm.L":[[4,0.5]]}})");
    bad.close();
    makeskin::VertexBoneWeights rejected;
    if (!check(!rejected.loadFromFile(badPath, 2, &error),
               "out-of-range custom weight vertex rejected")) return 1;

    QVector<makeskin::ProxyVertexMapping> invalidMappings(1);
    invalidMappings[0].exact = true;
    invalidMappings[0].baseVertex[0] = 2;
    makeskin::VertexBoneWeights invalidTransfer;
    if (!check(!invalidTransfer.remapFromBase(custom.groups(), invalidMappings, &error, 2),
               "proxy mapping outside source mesh rejected")) return 1;

    std::cout << "VertexBoneWeights tests passed\n";
    return 0;
}
