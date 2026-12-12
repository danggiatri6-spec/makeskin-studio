#include "ui/Preview3D.h"

#include <QApplication>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QStringList>

#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    if (!directory.isValid()) {
        std::cerr << "Could not create temporary fixture directory.\n";
        return 1;
    }

    QImage albedo(4, 4, QImage::Format_RGBA8888);
    albedo.fill(Qt::red);
    if (!albedo.save(directory.filePath("skin albedo.png"))) {
        std::cerr << "Could not create temporary material texture.\n";
        return 1;
    }

    QFile mtl(directory.filePath("avatar.mtl"));
    if (!mtl.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray materialData =
        "newmtl head_skin\n"
        "Kd 0.8 0.7 0.6\n"
        "map_Kd -clamp on -o 1 0 0 \"skin albedo.png\"\n"
        "newmtl body_skin\n"
        "Kd 0.7 0.6 0.5\n";
    if (mtl.write(materialData) != materialData.size()) return 1;
    mtl.close();

    QFile obj(directory.filePath("avatar.obj"));
    if (!obj.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray meshData =
        "mtllib avatar.mtl\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 1 1\n"
        "vt 0 1\n"
        "usemtl head_skin\n"
        "f 1/1 2/2 3/3\n"
        "usemtl body_skin\n"
        "f 1/1 3/3 4/4\n";
    if (obj.write(meshData) != meshData.size() || !obj.flush()) return 1;
    const QString objPath = obj.fileName();
    obj.close();

    Preview3D preview;
    QString error;
    if (!preview.loadObjMesh(objPath, &error)) {
        std::cerr << error.toStdString() << "\n";
        return 1;
    }

    const QString referencePath = directory.filePath("hm08-reference.obj");
    QFile reference(referencePath);
    if (!reference.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray referenceData =
        "# basemesh hm08\\n"
        "v 0 0 0\\n"
        "v 1 0 0\\n"
        "v 1 1 0\\n"
        "v 0 1 0\\n";
    if (reference.write(referenceData) != referenceData.size()) return 1;
    reference.close();
    if (!preview.validateAgainstBaseMesh(referencePath, &error)) {
        std::cerr << "Matching hm08 reference was rejected: " << error.toStdString() << "\\n";
        return 1;
    }

    const QString reorderedPath = directory.filePath("hm08-reordered.obj");
    QFile reordered(reorderedPath);
    if (!reordered.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray reorderedData =
        "# basemesh hm08\\n"
        "v 1 0 0\\n"
        "v 0 0 0\\n"
        "v 1 1 0\\n"
        "v 0 1 0\\n";
    if (reordered.write(reorderedData) != reorderedData.size()) return 1;
    reordered.close();
    if (preview.validateAgainstBaseMesh(reorderedPath, &error)) {
        std::cerr << "hm08 reference validator accepted a reordered vertex array.\\n";
        return 1;
    }

    const QStringList expectedSlots = {QStringLiteral("head_skin"), QStringLiteral("body_skin")};
    if (preview.materialSlotNames() != expectedSlots) {
        std::cerr << "Unexpected OBJ material groups discovered.\n";
        return 1;
    }
    if (preview.importedMaterialTextureNames() != QStringList{QStringLiteral("head_skin")}) {
        std::cerr << "MTL diffuse texture was not resolved and loaded for its material.\n";
        return 1;
    }
    return 0;
}
