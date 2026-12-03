#include "uv/UVGuideGenerator.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QColor>

#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    const QString objPath = temp.filePath("triangle.obj");
    QFile file(objPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    file.write("v 0 0 0\nv 1 0 0\nv 0 1 0\n"
               "vt 0.1 0.2\nvt 0.9 0.2\nvt 0.5 0.8\n"
               "f 1/1 2/2 3/3\n");
    file.close();

    QString error;
    const QImage image = UVGuideGenerator::fromObj(
        objPath, QSize(128, 128), QColor(0, 255, 255, 255), 1.0, true, &error);
    if (image.isNull()) {
        std::cerr << error.toStdString() << "\n";
        return 1;
    }
    if (image.format() != QImage::Format_ARGB32 ||
        image.pixelColor(0, 0).alpha() != 0) {
        std::cerr << "Guide must be transparent RGBA outside UV geometry\n";
        return 1;
    }
    int opaquePixels = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (image.pixelColor(x, y).alpha() > 0) ++opaquePixels;
    if (opaquePixels < 20) {
        std::cerr << "Expected UV triangle edges were not rendered\n";
        return 1;
    }

    // Negative OBJ indices are relative to the number of vt entries already read.
    QFile negative(temp.filePath("negative.obj"));
    if (!negative.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    negative.write("vt 0 0\nvt 1 0\nvt 0.5 1\nf 1/-3 2/-2 3/-1\n");
    negative.close();
    if (UVGuideGenerator::fromObj(negative.fileName(), QSize(64,64), Qt::white).isNull()) {
        std::cerr << "Negative OBJ texture indices were not handled\n";
        return 1;
    }
    std::cout << "UVGuideGenerator OBJ tests passed\n";
    return 0;
}
