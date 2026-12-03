#pragma once

#include "HeadBodyUvPartitioner.hpp"

#include <cstddef>
#include <string>

namespace makeskin::uv {

struct SeamDiagnostic {
    double coordinate = 0.0;
    std::size_t sourceFaceCount = 0;
    std::size_t intersectedFaceCount = 0;
    std::size_t segmentCount = 0;
    std::size_t seamVertexCount = 0;
    std::size_t connectedComponentCount = 0;
    std::size_t degreeOneVertexCount = 0;
    std::size_t nonManifoldVertexCount = 0;
    std::size_t ambiguousFaceCount = 0;
    double minFirst = 0.0;
    double maxFirst = 0.0;
    double minSecond = 0.0;
    double maxSecond = 0.0;
    bool hasBounds = false;
    bool isSingleClosedLoop = false;
};

// Diagnostic only: intersects original OBJ polygon boundaries with a candidate
// plane and reports whether the result is one closed contour. It never assigns
// Head/Body ownership or modifies/clips the source mesh.
class HeadBodySeamAnalyzer final {
public:
    static bool analyze(const std::string& objText,
                        const std::string& requiredGroup,
                        SeamAxis axis,
                        double coordinate,
                        double tolerance,
                        SeamDiagnostic& output,
                        std::string* error = nullptr);
};

} // namespace makeskin::uv
