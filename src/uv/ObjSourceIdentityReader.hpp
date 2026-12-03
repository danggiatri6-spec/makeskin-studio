#pragma once

#include "HeadBodySeamProfile.hpp"

#include <string>

namespace makeskin::uv {

struct ObjSourceIdentityOptions {
    // Empty counts all OBJ polygon face records; "body" counts only faces
    // while the active OBJ group is exactly "body".
    std::string requiredGroup;
};

class ObjSourceIdentityReader final {
public:
    // Compute SHA-256 over the exact supplied byte string.
    static std::string computeSha256(const std::string& exactBytes);

    // SHA-256 is computed over the exact supplied byte string. Counts are
    // independent metadata: vertices are all valid v records; faces are raw
    // polygon f records in the selected group (not fan-triangulated triangles).
    static bool inspect(const std::string& objBytes,
                        const ObjSourceIdentityOptions& options,
                        SeamSourceIdentity& output,
                        std::string* error = nullptr);
};

} // namespace makeskin::uv
