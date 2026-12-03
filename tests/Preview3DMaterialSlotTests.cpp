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
        "# basemesh hm08\n"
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

    // A full hm08 OBJ embeds body and helper geometry in separate groups.
    QByteArray helperMeshData = "# basemesh hm08\n";
    for (int i = 0; i < 19158; ++i)
        helperMeshData += QByteArray("v ") + QByteArray::number(i) + " 0 0\n";
    helperMeshData +=
        "g body\nf 1 2 3\n"
        "g helper-hair\nf 18723 18724 18725\n"
        "g helper-skirt\nf 18003 18004 18005\n"
        "g helper-genital\nf 15129 15130 15131\n"
        "g helper-upper-teeth\nf 15061 15062 15063\n"
        "g helper-tongue\nf 13381 13382 13383\n";
    QFile helperObj(directory.filePath("hm08_helpers.obj"));
    if (!helperObj.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    if (helperObj.write(helperMeshData) != helperMeshData.size()) return 1;
    helperObj.close();

    Preview3D cleanPreview;
    if (!cleanPreview.loadObjMesh(helperObj.fileName(), &error) ||
        cleanPreview.renderedTriangleCount() != 3) {
        std::cerr << "Default hm08 preview must hide hair, skirt and genital helpers while retaining body, teeth and tongue.\n";
        return 1;
    }
    Preview3D optionalPreview;
    optionalPreview.setHm08ComponentVisible("hair", true);
    optionalPreview.setHm08ComponentVisible("clothing", true);
    optionalPreview.setHm08ComponentVisible("genital", true);
    if (!optionalPreview.loadObjMesh(helperObj.fileName(), &error) ||
        optionalPreview.renderedTriangleCount() != 6) {
        std::cerr << "Opt-in hm08 hair, clothing and genital helpers were not enabled.\n";
        return 1;
    }

    QFile componentObj(directory.filePath("teeth_component.obj"));
    if (!componentObj.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray componentMesh =
        "v 0 0 0\n"
        "v 0.5 0 0\n"
        "v 0 0.5 0\n"
        "f 1 2 3\n";
    if (componentObj.write(componentMesh) != componentMesh.size()) return 1;
    componentObj.close();

    QFile proxyFile(directory.filePath("teeth.proxy"));
    if (!proxyFile.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray proxyData =
        "name Test Teeth\n"
        "basemesh hm08\n"
        "obj_file teeth_component\n"
        "verts 0\n"
        "\n"
        "0\n"
        "1\n"
        "2\n";
    if (proxyFile.write(proxyData) != proxyData.size()) return 1;
    const QString proxyPath = proxyFile.fileName();
    proxyFile.close();

    QVector<QVector3D> fittedPositions;
    if (!preview.fitProxyComponent(proxyPath, &fittedPositions, &error)) {
        std::cerr << "Proxy fitting against current avatar failed: " << error.toStdString() << "\n";
        return 1;
    }
    if (fittedPositions.size() != 3 ||
        fittedPositions[0] != QVector3D(0, 0, 0) ||
        fittedPositions[1] != QVector3D(1, 0, 0) ||
        fittedPositions[2] != QVector3D(1, 1, 0)) {
        std::cerr << "Proxy coordinates were not fitted to the active basemesh.\n";
        return 1;
    }
    return 0;
}
