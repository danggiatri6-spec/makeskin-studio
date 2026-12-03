#include "ui/UVEditor.h"

#include <QApplication>
#include <QDir>
#include <QImage>
#include <QMouseEvent>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QPointF>
#include <QTemporaryDir>

#include <iostream>
#include <cmath>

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
    QImage photo(64, 64, QImage::Format_ARGB32);
    photo.fill(QColor(230, 180, 140));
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

    editor.resize(400, 400);
    editor.show();
    QApplication::processEvents();
    QRectF pickedUvRegion;
    QObject::connect(&editor, &UVEditor::featureRegionSelected,
                     [&pickedUvRegion](const QRectF &rect) { pickedUvRegion = rect; });
    if (!editor.beginFeatureRegionSelection()) {
        std::cerr << "Could not begin UV region selection\n";
        return 1;
    }
    const QPoint uvStart = editor.mapFromScene(QPointF(8.0, 8.0));
    const QPoint uvEnd = editor.mapFromScene(QPointF(24.0, 24.0));
    QMouseEvent uvPress(QEvent::MouseButtonPress, QPointF(uvStart), Qt::LeftButton,
                        Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &uvPress);
    QMouseEvent uvMove(QEvent::MouseMove, QPointF(uvEnd), Qt::NoButton,
                       Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &uvMove);
    QMouseEvent uvRelease(QEvent::MouseButtonRelease, QPointF(uvEnd), Qt::LeftButton,
                          Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &uvRelease);
    if (std::abs(pickedUvRegion.x() - 0.25) > 0.03 ||
        std::abs(pickedUvRegion.y() - 0.25) > 0.03 ||
        std::abs(pickedUvRegion.width() - 0.5) > 0.04 ||
        std::abs(pickedUvRegion.height() - 0.5) > 0.04) {
        std::cerr << "Drag selection did not return normalized UV coordinates\n";
        return 1;
    }

    if (!editor.addPhotoLayer(photoPath) || !editor.beginPhotoCropSelection()) {
        std::cerr << "Could not begin photo crop selection\n";
        return 1;
    }
    const auto selectedItems = editor.scene()->selectedItems();
    auto *photoItem = selectedItems.isEmpty() ? nullptr
        : qgraphicsitem_cast<QGraphicsPixmapItem *>(selectedItems.first());
    if (!photoItem) {
        std::cerr << "Selected photo layer item was not available\n";
        return 1;
    }
    const QPoint photoStart = editor.mapFromScene(photoItem->mapToScene(
        QPointF(photoItem->boundingRect().width() * 0.2, photoItem->boundingRect().height() * 0.2)));
    const QPoint photoEnd = editor.mapFromScene(photoItem->mapToScene(
        QPointF(photoItem->boundingRect().width() * 0.8, photoItem->boundingRect().height() * 0.8)));
    QRectF pickedPhotoCrop;
    QObject::connect(&editor, &UVEditor::photoCropSelected,
                     [&pickedPhotoCrop](const QRectF &rect) { pickedPhotoCrop = rect; });
    QMouseEvent photoPress(QEvent::MouseButtonPress, QPointF(photoStart), Qt::LeftButton,
                           Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &photoPress);
    QMouseEvent photoMove(QEvent::MouseMove, QPointF(photoEnd), Qt::NoButton,
                          Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &photoMove);
    QMouseEvent photoRelease(QEvent::MouseButtonRelease, QPointF(photoEnd), Qt::LeftButton,
                             Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &photoRelease);
    if (std::abs(pickedPhotoCrop.x() - 0.2) > 0.05 ||
        std::abs(pickedPhotoCrop.y() - 0.2) > 0.05 ||
        std::abs(pickedPhotoCrop.width() - 0.6) > 0.06 ||
        std::abs(pickedPhotoCrop.height() - 0.6) > 0.06) {
        std::cerr << "Photo drag selection did not return normalized source coordinates\n";
        return 1;
    }


    const QImage baselineWithPhoto = editor.compositeImage();
    if (!editor.setUvGuideImage(guidePath)) {
        std::cerr << "Could not load transparent UV guide\n";
        return 1;
    }
    if (editor.compositeImage() != baselineWithPhoto) {
        std::cerr << "UV guide pixels leaked into the skin composite\n";
        return 1;
    }

    editor.setUvGuideVisible(false);
    if (editor.uvGuideVisible() || editor.compositeImage() != baselineWithPhoto) {
        std::cerr << "Hiding the UV guide changed the skin composite\n";
        return 1;
    }

    editor.setUvGuideVisible(true);
    if (!editor.uvGuideVisible() || editor.compositeImage() != baselineWithPhoto) {
        std::cerr << "Showing the UV guide changed the skin composite\n";
        return 1;
    }

    QImage featureComposite(32, 32, QImage::Format_ARGB32);
    featureComposite.fill(QColor(220, 40, 30));
    editor.setFeatureCompositeImage(featureComposite);
    if (editor.compositeImage() != featureComposite ||
        editor.featureMappingBaseImage() != featureComposite) {
        std::cerr << "Applied feature patch was not retained in the export composite\n";
        return 1;
    }
    editor.clearFeatureComposite();
    if (editor.compositeImage() != baselineWithPhoto) {
        std::cerr << "Clearing feature patch did not restore the editable composite\n";
        return 1;
    }

    if (!editor.setBaseTexture(replacementBasePath) ||
        editor.compositeImage() == baseline) {
        std::cerr << "Replacing the base texture failed after loading a UV guide\n";
        return 1;
    }

    std::cout << "UV guide and feature composite isolation tests passed\n";
    return 0;
}
