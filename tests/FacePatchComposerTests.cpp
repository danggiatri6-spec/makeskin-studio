#include "headtexture/FacePatchComposer.h"

#include <QCoreApplication>
#include <QColor>
#include <cassert>

using makeskin::headtexture::ComposeSettings;
using makeskin::headtexture::FacePatchComposer;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QImage base(100, 100, QImage::Format_ARGB32);
    base.fill(Qt::blue);
    QImage photo(100, 100, QImage::Format_ARGB32);
    photo.fill(Qt::red);

    ComposeSettings settings;
    settings.featherFraction = 0.0;
    const auto hard = FacePatchComposer::compose(
        base, photo, QRectF(0.2, 0.2, 0.6, 0.6),
        QRectF(0.2, 0.2, 0.6, 0.6), settings);
    assert(hard.ok);
    assert(hard.image.pixelColor(50, 50) == QColor(Qt::red));
    assert(hard.image.pixelColor(5, 5) == QColor(Qt::blue));

    settings.featherFraction = 0.15;
    settings.colorMatchStrength = 0.0;
    const auto feathered = FacePatchComposer::compose(
        base, photo, QRectF(0.2, 0.2, 0.6, 0.6),
        QRectF(0.2, 0.2, 0.6, 0.6), settings);
    assert(feathered.ok);
    assert(feathered.image.pixelColor(50, 50) == QColor(Qt::red));
    assert(feathered.image.pixelColor(20, 50) == QColor(Qt::blue));
    const QColor transition = feathered.image.pixelColor(23, 50);
    assert(transition.blue() > 0 && transition.red() > 0);

    settings.colorMatchStrength = 0.8;
    const auto matched = FacePatchComposer::compose(
        base, photo, QRectF(0.2, 0.2, 0.6, 0.6),
        QRectF(0.2, 0.2, 0.6, 0.6), settings);
    assert(matched.ok);
    // Boundary color adaptation should move a red source pixel toward the
    // blue template, without changing the red interior.
    const QColor matchedEdge = matched.image.pixelColor(23, 50);
    assert(matchedEdge.blue() >= feathered.image.pixelColor(23, 50).blue());
    assert(matched.image.pixelColor(50, 50) == QColor(Qt::red));

    settings.rotationDegrees = 8.0;
    const auto rotated = FacePatchComposer::compose(
        base, photo, QRectF(0.2, 0.2, 0.6, 0.6),
        QRectF(0.2, 0.2, 0.6, 0.6), settings);
    assert(rotated.ok);
    assert(rotated.image.size() == base.size());
    settings.rotationDegrees = 31.0;
    const auto invalidRotation = FacePatchComposer::compose(
        base, photo, QRectF(0.2, 0.2, 0.6, 0.6),
        QRectF(0.2, 0.2, 0.6, 0.6), settings);
    assert(!invalidRotation.ok);
    settings.rotationDegrees = 0.0;

    const auto invalid = FacePatchComposer::compose(
        base, photo, QRectF(-0.1, 0.2, 0.5, 0.5),
        QRectF(0.2, 0.2, 0.5, 0.5));
    assert(!invalid.ok);
    assert(!invalid.error.isEmpty());
    return 0;
}
