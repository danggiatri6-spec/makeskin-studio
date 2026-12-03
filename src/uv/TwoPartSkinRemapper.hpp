#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace makeskin::uv {

struct UvVec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct RgbaImage {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> rgba;

    void allocate(std::uint32_t w, std::uint32_t h) {
        width = w;
        height = h;
        rgba.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u, 0u);
    }

    [[nodiscard]] bool isValid() const noexcept {
        return width > 0 && height > 0 &&
               rgba.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    }
};

struct RemapTriangle {
    UvVec2 srcUv[3]{};
    UvVec2 dstUv[3]{};
    bool isHead = false;
};

struct TwoPartExportConfig {
    std::uint32_t headWidth = 2048;
    std::uint32_t headHeight = 2048;
    std::uint32_t bodyWidth = 2048;
    std::uint32_t bodyHeight = 2048;
    std::uint32_t dilationPixels = 4;
};

struct TwoPartExportResult {
    RgbaImage headImage;
    RgbaImage bodyImage;
};

/// Automatically remaps a single-atlas MakeHuman skin texture into UVW's two-part
/// HeadSkin + BodySkin textures using barycentric triangle rasterization and edge dilation.
class TwoPartSkinRemapper {
public:
    [[nodiscard]] static bool remap(
        const RgbaImage& singleAtlas,
        const std::vector<RemapTriangle>& triangles,
        const TwoPartExportConfig& config,
        TwoPartExportResult& outResult);

    [[nodiscard]] static std::string buildSkinOverrideMetadataJson(
        const std::string& headTexturePath,
        const std::string& bodyTexturePath,
        const std::string& headSha256 = "",
        const std::string& bodySha256 = "");
};

} // namespace makeskin::uv
