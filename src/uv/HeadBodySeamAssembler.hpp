#pragma once

#include "HeadBodySeamVertexRegistry.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace makeskin::uv {

struct AssembledSeamMesh {
    std::vector<IndexedSeamVertex> vertices;
    std::vector<IndexedSeamTriangle> triangles;
};

struct SeamAssemblyReport {
    bool valid = false;
    std::size_t inputHeadTriangles = 0;
    std::size_t inputBodyTriangles = 0;
    std::size_t outputTriangles = 0;
    std::size_t outputVertices = 0;
    std::size_t seamBoundaryEdgeCount = 0;
    std::size_t seamNonManifoldEdgeCount = 0;
    std::size_t duplicateFaceCount = 0;
    std::size_t degenerateTriangleCount = 0;
};

class HeadBodySeamAssembler final {
public:
    // Recombines indexed Head/Body parts. UV-split render vertices are kept
    // separate, while matching position+UV vertices are shared. Topology is
    // audited geometrically so UV seams do not create false open-edge reports.
    static bool assemble(const SeamVertexRegistryResult& parts,
                         double tolerance,
                         AssembledSeamMesh& output,
                         SeamAssemblyReport& report,
                         std::string* error = nullptr);
};

} // namespace makeskin::uv
