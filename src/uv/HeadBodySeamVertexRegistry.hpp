#pragma once

#include "HeadBodySeamClipper.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace makeskin::uv {

struct IndexedSeamVertex {
    SeamVec3 position;
    UvVec2 atlasUv;
    // Non-zero only for vertices on the shared Head/Body seam.
    std::uint64_t sharedSeamVertexId = 0;
};

struct IndexedSeamTriangle {
    std::uint64_t sourceFaceId = 0;
    std::uint32_t indices[3]{};
};

struct IndexedSeamMesh {
    std::vector<IndexedSeamVertex> vertices;
    std::vector<IndexedSeamTriangle> triangles;
};

struct SharedSeamVertex {
    std::uint64_t id = 0;
    SeamVec3 position;
    // Multiple indices are allowed because UV seams may require split vertices.
    std::vector<std::uint32_t> headVertexIndices;
    std::vector<std::uint32_t> bodyVertexIndices;
};

struct SeamVertexRegistryResult {
    IndexedSeamMesh head;
    IndexedSeamMesh body;
    std::vector<SharedSeamVertex> sharedVertices;
};

class HeadBodySeamVertexRegistry final {
public:
    // Builds indexed per-region meshes while assigning one canonical geometric
    // seam ID to matching Head/Body positions. UV discontinuities remain split
    // vertices, but their geometric seam identity is shared.
    static bool build(const SeamClipResult& clipped,
                      SeamAxis axis,
                      double coordinate,
                      double tolerance,
                      SeamVertexRegistryResult& output,
                      std::string* error = nullptr);
};

} // namespace makeskin::uv
