#pragma once

#include "HeadBodySeamClipper.hpp"

#include <cstddef>
#include <string>

namespace makeskin::uv {

struct SeamBoundaryMatchReport {
    bool valid = false;
    std::size_t headBoundaryEdgeCount = 0;
    std::size_t bodyBoundaryEdgeCount = 0;
    std::size_t matchedEdgeCount = 0;
    std::size_t unmatchedHeadEdgeCount = 0;
    std::size_t unmatchedBodyEdgeCount = 0;
    double maximumEndpointGap = 0.0;
    std::string error;
};

// Verifies that the clipped Head and Body outputs expose the same seam-plane
// boundary edges. This is a diagnostic only: it does not weld vertices,
// generate caps, smooth normals, or approve the anatomical seam.
class HeadBodySeamBoundaryMatcher final {
public:
    static bool analyze(const SeamClipResult& clipped,
                        SeamAxis axis,
                        double coordinate,
                        double tolerance,
                        SeamBoundaryMatchReport& output,
                        std::string* error = nullptr);
};

} // namespace makeskin::uv
