#include "FacePatchComposer.h"

#include <QColor>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace makeskin::headtexture {
namespace {
bool validNormalizedRect(const QRectF &r)
{
    return r.isValid() && r.width() > 0.0 && r.height() > 0.0 &&
           r.left() >= 0.0 && r.top() >= 0.0 &&
           r.right() <= 1.0 && r.bottom() <= 1.0;
}

double smoothStep(double edge0, double edge1, double x)
{
    if (edge1 <= edge0) return x >= edge1 ? 1.0 : 0.0;
    const double t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
}

ComposeResult FacePatchComposer::compose(const QImage &templateImage,
                                         const QImage &photo,
                                         const QRectF &sourceRect,
                                         const QRectF &destinationRect,
                                         const ComposeSettings &settings)
{
    ComposeResult result;
    if (templateImage.isNull() || photo.isNull()) {
        result.error = QStringLiteral("Template and photo must both be valid images.");
        return result;
    }
    if (!validNormalizedRect(sourceRect) || !validNormalizedRect(destinationRect)) {
        result.error = QStringLiteral("Source and destination rectangles must be inside [0,1].");
        return result;
    }
    if (!std::isfinite(settings.featherFraction) ||
        settings.featherFraction < 0.0 || settings.featherFraction > 0.5 ||
        !std::isfinite(settings.opacity) || settings.opacity < 0.0 ||
        settings.opacity > 1.0) {
        result.error = QStringLiteral("Feather and opacity settings are out of range.");
        return result;
    }

    const QRect sourcePixels(
        qRound(sourceRect.x() * photo.width()),
        qRound(sourceRect.y() * photo.height()),
        qRound(sourceRect.width() * photo.width()),
        qRound(sourceRect.height() * photo.height()));
    const QRect boundedSource = sourcePixels.intersected(photo.rect());
    if (boundedSource.width() < 2 || boundedSource.height() < 2) {
        result.error = QStringLiteral("The selected photo crop is too small.");
        return result;
    }

    const QRect destPixels(
        qRound(destinationRect.x() * templateImage.width()),
        qRound(destinationRect.y() * templateImage.height()),
        qRound(destinationRect.width() * templateImage.width()),
        qRound(destinationRect.height() * templateImage.height()));
    const QRect boundedDest = destPixels.intersected(templateImage.rect());
    if (boundedDest.width() < 2 || boundedDest.height() < 2) {
        result.error = QStringLiteral("The destination patch is too small.");
        return result;
    }

    QImage output = templateImage.convertToFormat(QImage::Format_ARGB32);
    QImage patch = photo.copy(boundedSource).convertToFormat(QImage::Format_ARGB32);
    if (settings.preserveAspectRatio) {
        patch = patch.scaled(boundedDest.size(), Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    } else {
        patch = patch.scaled(boundedDest.size(), Qt::IgnoreAspectRatio,
                             Qt::SmoothTransformation);
    }

    const int offsetX = boundedDest.x() + (boundedDest.width() - patch.width()) / 2;
    const int offsetY = boundedDest.y() + (boundedDest.height() - patch.height()) / 2;
    const double featherPx = settings.featherFraction *
        std::min(patch.width(), patch.height());

    for (int y = 0; y < patch.height(); ++y) {
        const auto *src = reinterpret_cast<const QRgb *>(patch.constScanLine(y));
        auto *dst = reinterpret_cast<QRgb *>(output.scanLine(offsetY + y));
        for (int x = 0; x < patch.width(); ++x) {
            const double edgeDistance = std::min(
                {double(x), double(y), double(patch.width() - 1 - x),
                 double(patch.height() - 1 - y)});
            const double edgeAlpha = featherPx <= 0.0
                ? 1.0 : smoothStep(0.0, featherPx, edgeDistance);
            const double alpha = edgeAlpha * settings.opacity *
                                 (qAlpha(src[x]) / 255.0);
            if (alpha <= 0.0) continue;
            const QRgb under = dst[offsetX + x];
            const double inverse = 1.0 - alpha;
            dst[offsetX + x] = qRgb(
                qRound(qRed(src[x]) * alpha + qRed(under) * inverse),
                qRound(qGreen(src[x]) * alpha + qGreen(under) * inverse),
                qRound(qBlue(src[x]) * alpha + qBlue(under) * inverse));
        }
    }

    result.image = output;
    result.destinationPixels = boundedDest;
    result.ok = true;
    return result;
}

} // namespace makeskin::headtexture
