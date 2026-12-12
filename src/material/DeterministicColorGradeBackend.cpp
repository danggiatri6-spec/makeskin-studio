#include "DeterministicColorGradeBackend.h"

#include <algorithm>
#include <QColorSpace>
#include <cmath>

namespace makeskin {
namespace {

struct LookParameters {
    double saturation = 1.0;
    double contrast = 1.0;
    double warmth = 0.0;
    double lift = 0.0;
};

LookParameters parametersFor(StyleAssetCategory category)
{
    switch (category) {
    case StyleAssetCategory::Shape: return {1.015, 1.025, 0.008, 0.004};
    case StyleAssetCategory::Skin: return {0.965, 0.985, 0.018, 0.006};
    case StyleAssetCategory::Cloth: return {0.975, 1.025, 0.002, 0.0};
    case StyleAssetCategory::Hair: return {0.955, 1.045, 0.004, 0.0};
    case StyleAssetCategory::Shoes: return {0.965, 1.035, 0.0, 0.0};
    case StyleAssetCategory::Accessories: return {0.985, 1.035, 0.0, 0.0};
    }
    return {};
}

double clamp01(double value)
{
    return std::max(0.0, std::min(1.0, value));
}

double blend(double original, double styled, double amount)
{
    return original + (styled - original) * amount;
}

} // namespace

QString DeterministicColorGradeBackend::backendId() const
{
    return QStringLiteral("makeskin.semi-realistic-color-grade.v1");
}

bool DeterministicColorGradeBackend::supports(const QString &styleId,
                                               StyleAssetCategory) const
{
    return styleId == QStringLiteral("semi_realistic");
}

bool DeterministicColorGradeBackend::transform(
    const StyleTextureTransformRequest &request,
    StyleTextureTransformResult *result) const
{
    if (!result) return false;
    *result = StyleTextureTransformResult{};

    if (!supports(request.styleId, request.category)) {
        result->error = QStringLiteral("Deterministic color-grade backend supports semi_realistic only.");
        return false;
    }
    if (request.sourceBaseColor.isNull()) {
        result->error = QStringLiteral("A decoded Base Color image is required.");
        return false;
    }
    if (request.strength < 0 || request.strength > 100) {
        result->error = QStringLiteral("Transform strength must be between 0 and 100.");
        return false;
    }
    if (request.hasRegionMask &&
        (request.regionMask.isNull() ||
         request.regionMask.size() != request.sourceBaseColor.size())) {
        result->error = QStringLiteral("Region mask must match the Base Color dimensions.");
        return false;
    }

    QImage output = request.sourceBaseColor.convertToFormat(QImage::Format_RGBA8888);
    const LookParameters parameters = parametersFor(request.category);
    const double amount = static_cast<double>(request.strength) / 100.0;

    for (int y = 0; y < output.height(); ++y) {
        auto *line = output.scanLine(y);
        const auto *maskLine = request.hasRegionMask
            ? request.regionMask.constScanLine(y) : nullptr;
        for (int x = 0; x < output.width(); ++x) {
            uchar *pixel = line + x * 4;
            const double region = maskLine
                ? static_cast<double>(maskLine[x]) / 255.0 : 1.0;
            const double a = amount * region;
            if (a <= 0.0) continue;

            const double red = pixel[0] / 255.0;
            const double green = pixel[1] / 255.0;
            const double blue = pixel[2] / 255.0;
            const double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
            const double targetR = clamp01((luminance + (red - luminance) * parameters.saturation - 0.5)
                * parameters.contrast + 0.5 + parameters.warmth + parameters.lift);
            const double targetG = clamp01((luminance + (green - luminance) * parameters.saturation - 0.5)
                * parameters.contrast + 0.5 + parameters.lift * 0.35);
            const double targetB = clamp01((luminance + (blue - luminance) * parameters.saturation - 0.5)
                * parameters.contrast + 0.5 - parameters.warmth * 0.45 + parameters.lift * 0.15);

            pixel[0] = static_cast<uchar>(std::lround(blend(red, targetR, a) * 255.0));
            pixel[1] = static_cast<uchar>(std::lround(blend(green, targetG, a) * 255.0));
            pixel[2] = static_cast<uchar>(std::lround(blend(blue, targetB, a) * 255.0));
            // Preserve source alpha for hair cards and transparent accessories.
        }
    }

    output.setColorSpace(request.sourceBaseColor.colorSpace());
    result->success = true;
    result->image = output;
    result->algorithmId = backendId();
    result->warnings.append(QStringLiteral(
        "Deterministic color grading is a baseline, not generative image repainting."));
    return true;
}

} // namespace makeskin
