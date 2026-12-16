#include "ui/UVEditor.h"

#include <QApplication>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>

#include <iostream>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) {
        std::cerr << "Could not create temporary test directory\n";
        return 1;
    }

    const QString basePath = temp.filePath("base.png");
    const QString replacementBasePath = temp.filePath("replacement.png");
    const QString guidePath = temp.filePath("uv-guide.png");
    const QString photoPath = temp.filePath("photo.png");

    QImage base(32, 32, QImage::Format_ARGB32);
    base.fill(QColor(180, 120, 90));
    QImage replacement(32, 32, QImage::Format_ARGB32);
    replacement.fill(QColor(90, 120, 180));
    QImage photo(16, 16, QImage::Format_ARGB32);
    photo.fill(QColor(220, 40, 60, 255));
    QImage guide(32, 32, QImage::Format_ARGB32);
    guide.fill(Qt::transparent);
    for (int x = 4; x < 28; ++x)
        guide.setPixelColor(x, 4, QColor(0, 255, 255, 255));

    if (!base.save(basePath) || !replacement.save(replacementBasePath) ||
        !guide.save(guidePath) || !photo.save(photoPath)) {
        std::cerr << "Could not create test images\n";
        return 1;
    }

    UVEditor editor;
    if (!editor.setBaseTexture(basePath)) {
        std::cerr << "Could not load base texture\n";
        return 1;
    }
    const QImage baseline = editor.compositeImage();

    if (!editor.setUvGuideImage(guidePath)) {
        std::cerr << "Could not load transparent UV guide\n";
        return 1;
    }
    if (editor.compositeImage() != baseline) {
        std::cerr << "UV guide pixels leaked into the skin composite\n";
        return 1;
    }

    editor.setUvGuideVisible(false);
    if (editor.uvGuideVisible() || editor.compositeImage() != baseline) {
        std::cerr << "Hiding the UV guide changed the skin composite\n";
        return 1;
    }

    editor.setUvGuideVisible(true);
    if (!editor.uvGuideVisible() || editor.compositeImage() != baseline) {
        std::cerr << "Showing the UV guide changed the skin composite\n";
        return 1;
    }

    if (!editor.setBaseTexture(replacementBasePath) ||
        editor.compositeImage() == baseline) {
        std::cerr << "Replacing the base texture failed after loading a UV guide\n";
        return 1;
    }

    if (!editor.addPhotoLayer(photoPath)) {
        std::cerr << "Could not add photo layer for mask test\n";
        return 1;
    }
    editor.setSelectedLayerMask(1, 0);
    const QImage hardEllipse = editor.compositeImage();
    editor.setSelectedLayerMask(1, 12);
    const QImage featheredEllipse = editor.compositeImage();
    if (hardEllipse.isNull() || featheredEllipse.isNull() ||
        hardEllipse == featheredEllipse) {
        std::cerr << "Changing ellipse feather did not invalidate the cached mask\n";
        return 1;
    }
    editor.setSelectedLayerMask(0, 12);
    const QImage unmasked = editor.compositeImage();
    if (unmasked == featheredEllipse) {
        std::cerr << "Disabling the ellipse mask did not update the composite\n";
        return 1;
    }

    std::cout << "UV guide and ellipse mask cache tests passed\n";
    return 0;
}
