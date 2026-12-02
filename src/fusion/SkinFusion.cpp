#include "SkinFusion.h"
#include <QPainter>

namespace SkinFusion {
QImage blend(const QImage &base, const QImage &photo,
             const QImage &alphaMask, const Settings &settings)
{
    Q_UNUSED(settings);
    if (base.isNull() || photo.isNull() || alphaMask.isNull())
        return base;

    QImage result = base.convertToFormat(QImage::Format_ARGB32);
    const QImage overlay = photo.scaled(base.size(), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_ARGB32);
    const QImage mask = alphaMask.scaled(base.size(), Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_Grayscale8);

    // Baseline masked alpha blend only. Lab color matching, illumination
    // adaptation and multiscale blending are not falsely simulated here.
    for (int y = 0; y < result.height(); ++y) {
        auto *dst = reinterpret_cast<QRgb *>(result.scanLine(y));
        const auto *src = reinterpret_cast<const QRgb *>(overlay.constScanLine(y));
        const auto *maskLine = mask.constScanLine(y);
        for (int x = 0; x < result.width(); ++x) {
            const int a = maskLine[x] * qAlpha(src[x]) / 255;
            const int inv = 255 - a;
            dst[x] = qRgb(
                (qRed(src[x]) * a + qRed(dst[x]) * inv) / 255,
                (qGreen(src[x]) * a + qGreen(dst[x]) * inv) / 255,
                (qBlue(src[x]) * a + qBlue(dst[x]) * inv) / 255);
        }
    }
    return result;
}
}
