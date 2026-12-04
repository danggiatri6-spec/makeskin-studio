#pragma once

#include "HeadBodyUvPartitioner.hpp"
#include "HeadBodySeamClipper.hpp"
#include "ObjUvTriangleReader.hpp"
#include "TwoPartSkinRemapper.hpp"

namespace makeskin::uv {

struct HeadBodyConversionConfig {
    ObjUvReadOptions obj;
    UvPartitionConfig partition;
    TwoPartExportConfig exportTextures;
};

struct HeadBodyConversionResult {
    TwoPartExportResult textures;
    UvPartitionResult uvPartition;
};

// End-to-end atlas conversion for a supplied, reviewed per-triangle ownership
// map. It does not infer anatomy or create a mesh/material split.
class HeadBodyAtlasConverter final {
public:
    static bool convertClipped(const SeamClipResult& clipped,
                               const RgbaImage& sourceAtlas,
                               const TwoPartExportConfig& config,
                               TwoPartExportResult& output,
                               std::string* error = nullptr);

    static bool convert(const std::string& objText,
                        const RgbaImage& sourceAtlas,
                        const std::vector<FaceRegionAssignment>& ownership,
                        const HeadBodyConversionConfig& config,
                        HeadBodyConversionResult& output,
                        std::string* error = nullptr);
};

} // namespace makeskin::uv
