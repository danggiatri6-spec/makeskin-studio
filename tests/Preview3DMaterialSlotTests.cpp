#include "ui/Preview3D.h"

#include <QApplication>
#include <QTemporaryFile>
#include <QByteArray>
#include <QStringList>

#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryFile obj;
    if (!obj.open()) {
        std::cerr << "Could not create temporary OBJ file.\n";
        return 1;
    }

    const QByteArray data =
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
    if (obj.write(data) != data.size() || !obj.flush()) {
        std::cerr << "Could not write temporary OBJ fixture.\n";
        return 1;
    }
    const QString path = obj.fileName();
    obj.close();

    Preview3D preview;
    QString error;
    if (!preview.loadObjMesh(path, &error)) {
        std::cerr << error.toStdString() << "\n";
        return 1;
    }

    const QStringList expected = {QStringLiteral("head_skin"), QStringLiteral("body_skin")};
    if (preview.materialSlotNames() != expected) {
        std::cerr << "Unexpected OBJ material groups discovered.\n";
        return 1;
    }
    return 0;
}
