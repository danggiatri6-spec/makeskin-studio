#pragma once

#include "HeadBodyUvPartitioner.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace makeskin::uv {

struct SeamVec3 { double x=0.0, y=0.0, z=0.0; };

struct GeometricUvTriangle {
    std::uint64_t sourceFaceId = 0;
    SeamVec3 position[3]{};
    UvVec2 atlasUv[3]{};
};

struct ClippedUvTriangle {
    std::uint64_t sourceFaceId = 0;
    SkinRegion region = SkinRegion::Body;
    SeamVec3 position[3]{};
    UvVec2 atlasUv[3]{};
};

struct SeamClipConfig {
    SeamAxis axis = SeamAxis::Y;
    double coordinate = 0.0;
    double tolerance = 1e-8;
    // The side with signed distance >= 0 is Head when true, Body otherwise.
    bool positiveSideIsHead = true;
};

struct SeamClipResult {
    std::vector<ClippedUvTriangle> triangles;
    std::size_t inputTriangleCount = 0;
    std::size_t outputTriangleCount = 0;
    std::size_t splitSourceTriangleCount = 0;
    std::size_t headTriangleCount = 0;
    std::size_t bodyTriangleCount = 0;
};

class HeadBodySeamClipper final {
public:
    // Clips each source triangle against both half-spaces, interpolating XYZ
    // and atlas UV at seam intersections. Does not choose/approve anatomy.
    static bool clip(const std::vector<GeometricUvTriangle>& source,
                     const SeamClipConfig& config,
                     SeamClipResult& output,
                     std::string* error = nullptr);
};

} // namespace makeskin::uv
