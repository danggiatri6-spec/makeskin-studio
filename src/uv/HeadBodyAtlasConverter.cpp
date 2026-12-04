#include "HeadBodyAtlasConverter.hpp"

#include <algorithm>
#include <cmath>

namespace makeskin::uv {

namespace {
bool finiteAtlasUv(const UvVec2& uv) {
    return std::isfinite(uv.x) && std::isfinite(uv.y);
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

    for (const auto& triangle : clipped.triangles) {
        for (const auto& uv : triangle.atlasUv) {
            if (!finiteAtlasUv(uv))
                return fail("Clipped geometry contains non-finite atlas UV coordinates.");
        }
    }

    std::vector<RemapTriangle> remapTriangles;
    remapTriangles.reserve(clipped.triangles.size());
    for (const auto& triangle : clipped.triangles) {
        const bool isHead = triangle.region == SkinRegion::Head;
        RemapTriangle remap;
        remap.isHead = isHead;
        for (int i = 0; i < 3; ++i) {
            // Keep the source atlas UVs unchanged so the split images remain
            // aligned with the clipped meshes, which retain these UV coordinates.
            remap.srcUv[i] = triangle.atlasUv[i];
            remap.dstUv[i] = triangle.atlasUv[i];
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
