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

    const QStringList expectedSlots = {QStringLiteral("head_skin"), QStringLiteral("body_skin")};
    if (preview.materialSlotNames() != expectedSlots) {
        std::cerr << "Unexpected OBJ material groups discovered.\n";
        return 1;
    }
    if (preview.importedMaterialTextureNames() != QStringList{QStringLiteral("head_skin")}) {
        std::cerr << "MTL diffuse texture was not resolved and loaded for its material.\n";
        return 1;
    }
    const auto rejectsInvalidObj = [&](const QString& fileName, const QByteArray& contents) {
        QFile invalid(directory.filePath(fileName));
        if (!invalid.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
        if (invalid.write(contents) != contents.size()) return false;
        invalid.close();
        QString invalidError;
        return !preview.loadObjMesh(invalid.fileName(), &invalidError) &&
               !invalidError.isEmpty();
    };
    if (!rejectsInvalidObj("nan-vertex.obj",
            "v nan 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n")) {
        std::cerr << "OBJ parser accepted a non-finite vertex coordinate.\n";
        return 1;
    }
    if (!rejectsInvalidObj("invalid-uv.obj",
            "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 inf\nf 1/1 2 3\n")) {
        std::cerr << "OBJ parser accepted a non-finite texture coordinate.\n";
        return 1;
    }
    if (!rejectsInvalidObj("invalid-normal.obj",
            "v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 -inf\nf 1//1 2//1 3//1\n")) {
        std::cerr << "OBJ parser accepted a non-finite normal.\n";
        return 1;
    }
    QFile oneDimensionalUv(directory.filePath("one-dimensional-vt.obj"));
    const QByteArray oneDimensionalMesh =
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0.25\nf 1/1 2/1 3/1\n";
    if (!oneDimensionalUv.open(QIODevice::WriteOnly | QIODevice::Text) ||
        oneDimensionalUv.write(oneDimensionalMesh) != oneDimensionalMesh.size()) {
        std::cerr << "Could not write one-dimensional UV fixture.\n";
        return 1;
    }
    oneDimensionalUv.close();
    QString oneDimensionalError;
    if (!preview.loadObjMesh(oneDimensionalUv.fileName(), &oneDimensionalError)) {
        std::cerr << "Valid one-dimensional OBJ texture coordinate was rejected: "
                  << oneDimensionalError.toStdString() << "\n";
        return 1;
    }
    return 0;
}
