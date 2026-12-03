#include "HeadBodyAtlasConverter.hpp"

namespace makeskin::uv {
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
