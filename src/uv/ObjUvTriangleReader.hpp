#pragma once

#include "HeadBodyUvPartitioner.hpp"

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
    // Reads OBJ text and emits one record per triangulated face. sourceFaceId
    // is a stable zero-based ID in the emitted triangle stream, not the OBJ
    // polygon line number. OBJ vertices and UV indices (including negative
    // relative indices) are resolved before the UV triangle is returned.
    static bool parse(const std::string& objText,
                      const ObjUvReadOptions& options,
                      std::vector<SourceUvTriangle>& output,
                      std::string* error = nullptr);
};

} // namespace makeskin::uv
