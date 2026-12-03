#pragma once

#include <QImage>
#include <QRectF>
#include <QString>

namespace makeskin::headtexture {

struct ComposeSettings {
    // Feather width as a fraction of the destination patch's shorter side.
    double featherFraction = 0.08;
    // 0 keeps the template unchanged; 1 fully replaces the patch interior.
    double opacity = 1.0;
    // Boundary-only perceptual color adaptation; 0 disables it.
    double colorMatchStrength = 0.65;
    double colorMatchBandFraction = 0.18;
    // Correct small camera roll in the selected frontal photo crop.
    double rotationDegrees = 0.0;
    // Preserve source aspect ratio by fitting it inside the destination rectangle.
    bool preserveAspectRatio = true;
};

struct ComposeResult {
    QImage image;
    QRect destinationPixels;
    bool ok = false;
    QString error;
};

class FacePatchComposer
{
public:
    // sourceRect and destinationRect use normalized [0,1] image coordinates.
    // Only the selected central face patch is copied; pixels outside its
    // feathered destination mask remain from the original template.
    static ComposeResult compose(const QImage &templateImage,
                                 const QImage &photo,
                                 const QRectF &sourceRect,
                                 const QRectF &destinationRect,
                                 const ComposeSettings &settings = {});
};

} // namespace makeskin::headtexture
