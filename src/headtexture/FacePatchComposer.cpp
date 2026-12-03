#include "FacePatchComposer.h"

#include <algorithm>
#include <cmath>
#include <QTransform>

namespace makeskin::headtexture {
namespace {
struct Lab { double l = 0.0, a = 0.0, b = 0.0; };

double linearize(double value)
{
    value /= 255.0;
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}
double delinearize(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    const double encoded = value <= 0.0031308
        ? 12.92 * value : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
    return encoded * 255.0;
}
double labPivot(double value)
{
    constexpr double delta = 6.0 / 29.0;
    return value > delta * delta * delta
        ? std::cbrt(value) : value / (3.0 * delta * delta) + 4.0 / 29.0;
}
double inverseLabPivot(double value)
{
    constexpr double delta = 6.0 / 29.0;
    return value > delta ? value * value * value
                         : 3.0 * delta * delta * (value - 4.0 / 29.0);
}
Lab toLab(QRgb color)
{
    const double r = linearize(qRed(color));
    const double g = linearize(qGreen(color));
    const double b = linearize(qBlue(color));
    const double x = labPivot((0.4124564*r + 0.3575761*g + 0.1804375*b) / 0.95047);
    const double y = labPivot(0.2126729*r + 0.7151522*g + 0.0721750*b);
    const double z = labPivot((0.0193339*r + 0.1191920*g + 0.9503041*b) / 1.08883);
    return {116.0*y - 16.0, 500.0*(x-y), 200.0*(y-z)};
}
QRgb fromLab(const Lab &lab)
{
    const double fy = (lab.l + 16.0) / 116.0;
    const double fx = fy + lab.a / 500.0;
    const double fz = fy - lab.b / 200.0;
    const double x = 0.95047 * inverseLabPivot(fx);
    const double y = inverseLabPivot(fy);
    const double z = 1.08883 * inverseLabPivot(fz);
    const double r =  3.2404542*x - 1.5371385*y - 0.4985314*z;
    const double g = -0.9692660*x + 1.8760108*y + 0.0415560*z;
    const double b =  0.0556434*x - 0.2040259*y + 1.0572252*z;
    return qRgb(qBound(0, qRound(delinearize(r)), 255),
                qBound(0, qRound(delinearize(g)), 255),
                qBound(0, qRound(delinearize(b)), 255));
}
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
        settings.opacity > 1.0 ||
        !std::isfinite(settings.colorMatchStrength) ||
        settings.colorMatchStrength < 0.0 || settings.colorMatchStrength > 1.0 ||
        !std::isfinite(settings.colorMatchBandFraction) ||
        settings.colorMatchBandFraction < 0.0 || settings.colorMatchBandFraction > 0.5 ||
        !std::isfinite(settings.rotationDegrees) ||
        settings.rotationDegrees < -30.0 || settings.rotationDegrees > 30.0) {
        result.error = QStringLiteral("Blend settings are out of range.");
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
    if (std::abs(settings.rotationDegrees) > 0.001) {
        QTransform roll;
        roll.translate(patch.width() / 2.0, patch.height() / 2.0);
        roll.rotate(settings.rotationDegrees);
        roll.translate(-patch.width() / 2.0, -patch.height() / 2.0);
        patch = patch.transformed(roll, Qt::SmoothTransformation);
    }
    patch = patch.scaled(boundedDest.size(),
        settings.preserveAspectRatio ? Qt::KeepAspectRatio : Qt::IgnoreAspectRatio,
        Qt::SmoothTransformation);

    const int offsetX = boundedDest.x() + (boundedDest.width() - patch.width()) / 2;
    const int offsetY = boundedDest.y() + (boundedDest.height() - patch.height()) / 2;
    const double shortSide = std::min(patch.width(), patch.height());
    const double featherPx = settings.featherFraction * shortSide;
    const double colorBandPx = std::max(1.0, settings.colorMatchBandFraction * shortSide);

    // Estimate a restrained Lab offset from the patch's edge ring and the
    // corresponding template pixels. The correction fades to zero toward the
    // facial-feature interior, so eyes/nose/lips are not globally recolored.
    Lab sourceMean, targetMean;
    int edgeSamples = 0;
    if (settings.colorMatchStrength > 0.0 && settings.colorMatchBandFraction > 0.0) {
        for (int y = 0; y < patch.height(); ++y) {
            const auto *src = reinterpret_cast<const QRgb *>(patch.constScanLine(y));
            const auto *under = reinterpret_cast<const QRgb *>(output.constScanLine(offsetY + y));
            for (int x = 0; x < patch.width(); ++x) {
                const double edgeDistance = std::min(
                    {double(x), double(y), double(patch.width()-1-x), double(patch.height()-1-y)});
                if (edgeDistance > colorBandPx || qAlpha(src[x]) == 0) continue;
                const Lab a = toLab(src[x]);
                const Lab b = toLab(under[offsetX + x]);
                sourceMean.l += a.l; sourceMean.a += a.a; sourceMean.b += a.b;
                targetMean.l += b.l; targetMean.a += b.a; targetMean.b += b.b;
                ++edgeSamples;
            }
        }
    }
    if (edgeSamples > 0) {
        const double count = double(edgeSamples);
        sourceMean.l /= count; sourceMean.a /= count; sourceMean.b /= count;
        targetMean.l /= count; targetMean.a /= count; targetMean.b /= count;
    }

    for (int y = 0; y < patch.height(); ++y) {
        const auto *src = reinterpret_cast<const QRgb *>(patch.constScanLine(y));
        auto *dst = reinterpret_cast<QRgb *>(output.scanLine(offsetY + y));
        for (int x = 0; x < patch.width(); ++x) {
            const double edgeDistance = std::min(
                {double(x), double(y), double(patch.width() - 1 - x),
                 double(patch.height() - 1 - y)});
            const double edgeAlpha = featherPx <= 0.0
                ? 1.0 : smoothStep(0.0, featherPx, edgeDistance);
            QRgb sourceColor = src[x];
            if (edgeSamples > 0) {
                const double edgeWeight = 1.0 - smoothStep(0.0, colorBandPx, edgeDistance);
                const double strength = settings.colorMatchStrength * edgeWeight;
                if (strength > 0.0) {
                    Lab value = toLab(sourceColor);
                    // Limit the mean transfer to avoid strong hue/brightness shifts.
                    const double dl = std::clamp(targetMean.l - sourceMean.l, -18.0, 18.0);
                    const double da = std::clamp(targetMean.a - sourceMean.a, -14.0, 14.0);
                    const double db = std::clamp(targetMean.b - sourceMean.b, -14.0, 14.0);
                    value.l += dl * strength;
                    value.a += da * strength;
                    value.b += db * strength;
                    sourceColor = fromLab(value);
                }
            }
            const double alpha = edgeAlpha * settings.opacity * (qAlpha(sourceColor) / 255.0);
            if (alpha <= 0.0) continue;
            const QRgb under = dst[offsetX + x];
            const double inverse = 1.0 - alpha;
            dst[offsetX + x] = qRgb(
                qRound(qRed(sourceColor) * alpha + qRed(under) * inverse),
                qRound(qGreen(sourceColor) * alpha + qGreen(under) * inverse),
                qRound(qBlue(sourceColor) * alpha + qBlue(under) * inverse));
        }
    }

    result.image = output;
    result.destinationPixels = boundedDest;
    result.ok = true;
    return result;
}

} // namespace makeskin::headtexture
