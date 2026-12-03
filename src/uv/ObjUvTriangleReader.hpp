#pragma once

#include "HeadBodyUvPartitioner.hpp"
#include "HeadBodySeamClipper.hpp"

#include <string>
#include <vector>

namespace makeskin::uv {

struct ObjUvReadOptions {
    // Empty means read every face. For the hm08 visible basemesh, callers
    // should explicitly request "body" to exclude helper/joint guide groups.
    std::string requiredGroup;
};

class ObjUvTriangleReader final {
public:
    // Emits UV-only triangles. sourceFaceId is a zero-based ID in the
    // emitted triangulated stream, not an OBJ polygon line number.
    static bool parse(const std::string& objText,
                      const ObjUvReadOptions& options,
                      std::vector<SourceUvTriangle>& output,
                      std::string* error = nullptr);

    // Emits position + source-atlas-UV triangles directly consumable by
    // HeadBodySeamClipper. IDs use the same emitted-triangle ordering as parse().
    // Textured v/vt and v/vt/vn corners are supported; UVs are mandatory.
    static bool parseGeometric(const std::string& objText,
                               const ObjUvReadOptions& options,
                               std::vector<GeometricUvTriangle>& output,
                               std::string* error = nullptr);
};

} // namespace makeskin::uv
