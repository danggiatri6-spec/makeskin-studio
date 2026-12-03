#include "uv/TwoPartSkinRemapper.hpp"

#include <cassert>
#include <iostream>

using namespace makeskin::uv;

int main() {
    // 16x16 single atlas: top half (v > 0.5) is red (Head), bottom half (v < 0.5) is blue (Body)
    RgbaImage atlas;
    atlas.allocate(16, 16);
    for (std::uint32_t y = 0; y < 16; ++y) {
        const bool topHalf = (y < 8);
        for (std::uint32_t x = 0; x < 16; ++x) {
            const std::size_t idx = (static_cast<std::size_t>(y) * 16u + x) * 4u;
            atlas.rgba[idx + 0] = topHalf ? 240u : 20u;
            atlas.rgba[idx + 1] = 30u;
            atlas.rgba[idx + 2] = topHalf ? 20u : 240u;
            atlas.rgba[idx + 3] = 255u;
        }
    }

    // Two triangles: one in Head region (src v in [0.6, 0.9]), one in Body region (src v in [0.1, 0.4])
    const std::vector<RemapTriangle> tris = {
        RemapTriangle{
            {UvVec2{0.1f, 0.6f}, UvVec2{0.9f, 0.6f}, UvVec2{0.5f, 0.9f}},
            {UvVec2{0.1f, 0.1f}, UvVec2{0.9f, 0.1f}, UvVec2{0.5f, 0.9f}},
            true,
        },
        RemapTriangle{
            {UvVec2{0.1f, 0.1f}, UvVec2{0.9f, 0.1f}, UvVec2{0.5f, 0.4f}},
            {UvVec2{0.1f, 0.1f}, UvVec2{0.9f, 0.1f}, UvVec2{0.5f, 0.9f}},
            false,
        },
    };

    TwoPartExportConfig cfg;
    cfg.headWidth = 32;
    cfg.headHeight = 32;
    cfg.bodyWidth = 32;
    cfg.bodyHeight = 32;
    cfg.dilationPixels = 2;

    TwoPartExportResult result;
    assert(TwoPartSkinRemapper::remap(atlas, tris, cfg, result));
    assert(result.headImage.isValid());
    assert(result.bodyImage.isValid());

    // Sample center of remapped head triangle (x=16, y=16) -> should be red
    const std::size_t centerIdx = (16u * 32u + 16u) * 4u;
    assert(result.headImage.rgba[centerIdx + 0] > 200u);
    assert(result.headImage.rgba[centerIdx + 2] < 50u);

    // Sample center of remapped body triangle (x=16, y=16) -> should be blue
    assert(result.bodyImage.rgba[centerIdx + 2] > 200u);
    assert(result.bodyImage.rgba[centerIdx + 0] < 50u);

    const std::string meta = TwoPartSkinRemapper::buildSkinOverrideMetadataJson(
        "skin_head_2048.png", "skin_body_2048.png", "abc", "def");
    assert(meta.find("\"HeadSkin\"") != std::string::npos);
    assert(meta.find("\"BodySkin\"") != std::string::npos);

    std::cout << "TwoPartSkinRemapperTests passed.\n";
    return 0;
}
