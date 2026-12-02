#pragma once
#include <QImage>

namespace SkinFusion {
struct Settings {
    int colorMatch = 75;
    int luminanceMatch = 65;
    int edgeFeather = 35;
    int detailPreservation = 90;
};

// Returns a new image. Source images are never modified.
// The current baseline is masked alpha compositing; perceptual color transfer
// and multiscale detail preservation are planned for a later milestone.
QImage blend(const QImage &base, const QImage &photo,
             const QImage &alphaMask, const Settings &settings);
}
