#pragma once

#include "TwoPartSkinRemapper.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace makeskin::uv {

enum class SkinRegion { Head, Body };
enum class SeamAxis { X, Y, Z };

struct SourceUvTriangle {
    std::uint64_t sourceFaceId = 0;
    UvVec2 atlasUv[3]{};
};

struct FaceRegionAssignment {
    std::uint64_t sourceFaceId = 0;
    SkinRegion region = SkinRegion::Body;
};

struct UvPartitionConfig {
    // Fractional padding on each side of the destination atlas.
    float padding = 0.02f;
};

struct UvPartitionResult {
    std::vector<RemapTriangle> remapTriangles;
    std::size_t headTriangleCount = 0;
    std::size_t bodyTriangleCount = 0;
};

// Builds independent normalized UV domains from explicit, reviewed face ownership.
// This class does not guess anatomy, parse OBJ files, clip seam-crossing faces,
// or create material ranges; callers must supply one assignment per source face.
class HeadBodyUvPartitioner final {
public:
    static bool build(const std::vector<SourceUvTriangle>& sourceTriangles,
                      const std::vector<FaceRegionAssignment>& assignments,
                      const UvPartitionConfig& config,
                      UvPartitionResult& output,
                      std::string* error = nullptr);
};

} // namespace makeskin::uv
