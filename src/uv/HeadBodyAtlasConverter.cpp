#include "HeadBodyAtlasConverter.hpp"

#include <algorithm>
#include <cmath>

namespace makeskin::uv {

namespace {
struct AtlasUvBounds {
    float minX = 0.0f, minY = 0.0f, maxX = 0.0f, maxY = 0.0f;
    bool initialized = false;
    void include(const UvVec2& uv) {
        if (!initialized) {
            minX = maxX = uv.x;
            minY = maxY = uv.y;
            initialized = true;
            return;
        }
        minX = std::min(minX, uv.x);
        minY = std::min(minY, uv.y);
        maxX = std::max(maxX, uv.x);
        maxY = std::max(maxY, uv.y);
    }
};
bool validAtlasBounds(const AtlasUvBounds& b) {
    return b.initialized && std::isfinite(b.minX) && std::isfinite(b.minY) &&
        std::isfinite(b.maxX) && std::isfinite(b.maxY) &&
        b.maxX - b.minX > 1e-7f && b.maxY - b.minY > 1e-7f;
}
UvVec2 mapAtlasUv(const UvVec2& uv, const AtlasUvBounds& b, float padding) {
    const float usable = 1.0f - 2.0f * padding;
    const float width = b.maxX - b.minX;
    const float height = b.maxY - b.minY;
    const float scale = usable / std::max(width, height);
    const float usedW = width * scale;
    const float usedH = height * scale;
    const float offsetX = (1.0f - usedW) * 0.5f;
    const float offsetY = (1.0f - usedH) * 0.5f;
    return {offsetX + (uv.x - b.minX) * scale,
            offsetY + (uv.y - b.minY) * scale};
}
} // namespace

bool HeadBodyAtlasConverter::convertClipped(
    const SeamClipResult& clipped,
    const RgbaImage& sourceAtlas,
    const TwoPartExportConfig& config,
    TwoPartExportResult& output,
    std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (!sourceAtlas.isValid())
        return fail("Source atlas image is invalid.");
    if (clipped.triangles.empty())
        return fail("No clipped Head/Body triangles were supplied.");

    AtlasUvBounds headBounds, bodyBounds;
    for (const auto& triangle : clipped.triangles) {
        AtlasUvBounds& bounds = triangle.region == SkinRegion::Head ? headBounds : bodyBounds;
        for (const auto& uv : triangle.atlasUv) {
            if (!std::isfinite(uv.x) || !std::isfinite(uv.y))
                return fail("Clipped geometry contains non-finite atlas UV coordinates.");
            bounds.include(uv);
        }
    }
    if (!validAtlasBounds(headBounds) || !validAtlasBounds(bodyBounds))
        return fail("Both clipped regions need non-degenerate atlas UV bounds.");

    std::vector<RemapTriangle> remapTriangles;
    remapTriangles.reserve(clipped.triangles.size());
    for (const auto& triangle : clipped.triangles) {
        const bool isHead = triangle.region == SkinRegion::Head;
        const AtlasUvBounds& bounds = isHead ? headBounds : bodyBounds;
        RemapTriangle remap;
        remap.isHead = isHead;
        for (int i = 0; i < 3; ++i) {
            remap.srcUv[i] = triangle.atlasUv[i];
            remap.dstUv[i] = mapAtlasUv(triangle.atlasUv[i], bounds, 0.02f);
        }
        remapTriangles.push_back(remap);
    }

    TwoPartExportResult result;
    if (!TwoPartSkinRemapper::remap(sourceAtlas, remapTriangles, config, result))
        return fail("Clipped Head/Body triangles could not be rasterized into target textures.");
    output = std::move(result);
    if (error) error->clear();
    return true;
}
bool HeadBodyAtlasConverter::convert(
    const std::string& objText,
    const RgbaImage& sourceAtlas,
    const std::vector<FaceRegionAssignment>& ownership,
    const HeadBodyConversionConfig& config,
    HeadBodyConversionResult& output,
    std::string* error) {
    if (!sourceAtlas.isValid()) {
        if (error) *error = "Source atlas image is invalid.";
        return false;
    }
    std::vector<SourceUvTriangle> sourceTriangles;
    std::string stageError;
    if (!ObjUvTriangleReader::parse(objText, config.obj, sourceTriangles, &stageError)) {
        if (error) *error = "OBJ UV read failed: " + stageError;
        return false;
    }
    HeadBodyConversionResult result;
    if (!HeadBodyUvPartitioner::build(sourceTriangles, ownership, config.partition,
                                      result.uvPartition, &stageError)) {
        if (error) *error = "Head/Body UV partition failed: " + stageError;
        return false;
    }
    if (!TwoPartSkinRemapper::remap(sourceAtlas, result.uvPartition.remapTriangles,
                                    config.exportTextures, result.textures)) {
        if (error) *error = "Source atlas could not be rasterized into Head/Body targets.";
        return false;
    }
    output = std::move(result);
    if (error) error->clear();
    return true;
}
} // namespace makeskin::uv
