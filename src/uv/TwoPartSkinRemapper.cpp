#include "TwoPartSkinRemapper.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace makeskin::uv {

namespace {

void sampleBilinear(const RgbaImage& img, float u, float v, std::uint8_t outPx[4]) noexcept {
    const float cu = std::clamp(u, 0.0f, 1.0f);
    const float cv = std::clamp(v, 0.0f, 1.0f);
    const float fx = cu * static_cast<float>(img.width - 1u);
    const float fy = (1.0f - cv) * static_cast<float>(img.height - 1u);

    const std::uint32_t x0 = static_cast<std::uint32_t>(std::floor(fx));
    const std::uint32_t y0 = static_cast<std::uint32_t>(std::floor(fy));
    const std::uint32_t x1 = std::min(x0 + 1u, img.width - 1u);
    const std::uint32_t y1 = std::min(y0 + 1u, img.height - 1u);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);

    const auto at = [&](std::uint32_t x, std::uint32_t y, int c) -> float {
        const std::size_t idx = (static_cast<std::size_t>(y) * img.width + x) * 4u + static_cast<std::size_t>(c);
        return static_cast<float>(img.rgba[idx]);
    };

    for (int c = 0; c < 4; ++c) {
        const float top = at(x0, y0, c) * (1.0f - tx) + at(x1, y0, c) * tx;
        const float bot = at(x0, y1, c) * (1.0f - tx) + at(x1, y1, c) * tx;
        const float val = top * (1.0f - ty) + bot * ty;
        outPx[c] = static_cast<std::uint8_t>(std::clamp(std::round(val), 0.0f, 255.0f));
    }
}

float edgeFunc(const UvVec2& a, const UvVec2& b, const UvVec2& p) noexcept {
    return (p.x - a.x) * (b.y - a.y) - (p.y - a.y) * (b.x - a.x);
}

void rasterizeTriangle(
    const RgbaImage& src,
    const RemapTriangle& tri,
    RgbaImage& dst,
    std::vector<std::uint8_t>& mask) {
    const float w = static_cast<float>(dst.width);
    const float h = static_cast<float>(dst.height);

    const UvVec2 p0{tri.dstUv[0].x * (w - 1.0f), (1.0f - tri.dstUv[0].y) * (h - 1.0f)};
    const UvVec2 p1{tri.dstUv[1].x * (w - 1.0f), (1.0f - tri.dstUv[1].y) * (h - 1.0f)};
    const UvVec2 p2{tri.dstUv[2].x * (w - 1.0f), (1.0f - tri.dstUv[2].y) * (h - 1.0f)};

    const float area = edgeFunc(p0, p1, p2);
    if (std::abs(area) <= 1e-6f) {
        return;
    }

    const int minX = std::max(0, static_cast<int>(std::floor(std::min({p0.x, p1.x, p2.x}))));
    const int maxX = std::min(static_cast<int>(dst.width) - 1, static_cast<int>(std::ceil(std::max({p0.x, p1.x, p2.x}))));
    const int minY = std::max(0, static_cast<int>(std::floor(std::min({p0.y, p1.y, p2.y}))));
    const int maxY = std::min(static_cast<int>(dst.height) - 1, static_cast<int>(std::ceil(std::max({p0.y, p1.y, p2.y}))));

    const float invArea = 1.0f / area;
    const float sign = (area > 0.0f) ? 1.0f : -1.0f;

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const UvVec2 p{static_cast<float>(x), static_cast<float>(y)};
            const float w0 = edgeFunc(p1, p2, p);
            const float w1 = edgeFunc(p2, p0, p);
            const float w2 = edgeFunc(p0, p1, p);
            if (w0 * sign >= -1e-4f && w1 * sign >= -1e-4f && w2 * sign >= -1e-4f) {
                const float b0 = w0 * invArea;
                const float b1 = w1 * invArea;
                const float b2 = w2 * invArea;
                const UvVec2 srcUv{
                    b0 * tri.srcUv[0].x + b1 * tri.srcUv[1].x + b2 * tri.srcUv[2].x,
                    b0 * tri.srcUv[0].y + b1 * tri.srcUv[1].y + b2 * tri.srcUv[2].y,
                };

                std::uint8_t px[4]{};
                sampleBilinear(src, srcUv.x, srcUv.y, px);

                const std::size_t idx = static_cast<std::size_t>(y) * dst.width + static_cast<std::size_t>(x);
                mask[idx] = 1u;
                for (int c = 0; c < 4; ++c) {
                    dst.rgba[idx * 4u + static_cast<std::size_t>(c)] = px[c];
                }
            }
        }
    }
}

void dilateImage(RgbaImage& img, std::vector<std::uint8_t>& mask, std::uint32_t passes) {
    if (passes == 0 || !img.isValid()) {
        return;
    }
    const int w = static_cast<int>(img.width);
    const int h = static_cast<int>(img.height);
    std::vector<std::uint8_t> nextMask = mask;
    std::vector<std::uint8_t> nextRgba = img.rgba;

    for (std::uint32_t pass = 0; pass < passes; ++pass) {
        bool anyChanged = false;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const std::size_t idx = static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x);
                if (mask[idx] != 0u) {
                    continue;
                }
                int sum[4] = {0, 0, 0, 0};
                int count = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        const int nx = x + dx;
                        const int ny = y + dy;
                        if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                            const std::size_t nIdx = static_cast<std::size_t>(ny) * w + static_cast<std::size_t>(nx);
                            if (mask[nIdx] != 0u) {
                                for (int c = 0; c < 4; ++c) {
                                    sum[c] += img.rgba[nIdx * 4u + static_cast<std::size_t>(c)];
                                }
                                ++count;
                            }
                        }
                    }
                }
                if (count > 0) {
                    nextMask[idx] = 1u;
                    for (int c = 0; c < 4; ++c) {
                        nextRgba[idx * 4u + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(sum[c] / count);
                    }
                    anyChanged = true;
                }
            }
        }
        mask = nextMask;
        img.rgba = nextRgba;
        if (!anyChanged) {
            break;
        }
    }
}

} // namespace

bool TwoPartSkinRemapper::remap(
    const RgbaImage& singleAtlas,
    const std::vector<RemapTriangle>& triangles,
    const TwoPartExportConfig& config,
    TwoPartExportResult& outResult) {
    if (!singleAtlas.isValid() || triangles.empty() ||
        config.headWidth == 0 || config.headHeight == 0 ||
        config.bodyWidth == 0 || config.bodyHeight == 0) {
        return false;
    }

    outResult.headImage.allocate(config.headWidth, config.headHeight);
    outResult.bodyImage.allocate(config.bodyWidth, config.bodyHeight);

    std::vector<std::uint8_t> headMask(static_cast<std::size_t>(config.headWidth) * config.headHeight, 0u);
    std::vector<std::uint8_t> bodyMask(static_cast<std::size_t>(config.bodyWidth) * config.bodyHeight, 0u);

    for (const auto& tri : triangles) {
        if (tri.isHead) {
            rasterizeTriangle(singleAtlas, tri, outResult.headImage, headMask);
        } else {
            rasterizeTriangle(singleAtlas, tri, outResult.bodyImage, bodyMask);
        }
    }

    dilateImage(outResult.headImage, headMask, config.dilationPixels);
    dilateImage(outResult.bodyImage, bodyMask, config.dilationPixels);
    return true;
}

namespace {

std::string escapeJsonStr(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    return out;
}

} // namespace

std::string TwoPartSkinRemapper::buildSkinOverrideMetadataJson(
    const std::string& headTexturePath,
    const std::string& bodyTexturePath,
    const std::string& headSha256,
    const std::string& bodySha256) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"format\": \"uvw-skin-override-v1\",\n"
        << "  \"layout\": \"two-part\",\n"
        << "  \"zones\": {\n"
        << "    \"HeadSkin\": { \"baseColorUri\": \"" << escapeJsonStr(headTexturePath) << "\", \"sha256\": \"" << escapeJsonStr(headSha256) << "\" },\n"
        << "    \"BodySkin\": { \"baseColorUri\": \"" << escapeJsonStr(bodyTexturePath) << "\", \"sha256\": \"" << escapeJsonStr(bodySha256) << "\" }\n"
        << "  }\n"
        << "}\n";
    return oss.str();
}

} // namespace makeskin::uv
