#pragma once

#include "HeadBodySeamClipper.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace makeskin::uv {

enum class SeamReviewStatus { Candidate, Approved };

struct HeadBodySeamProfile {
    // Increment when the serialized profile schema changes.
    unsigned int schemaVersion = 1;
    // SHA-256 of the exact source OBJ bytes; never use a filename as identity.
    std::string sourceMeshSha256;
    std::size_t sourceVertexCount = 0;
    std::size_t sourceFaceCount = 0;

    SeamAxis axis = SeamAxis::Y;
    double coordinate = 0.0;
    double tolerance = 1e-6;
    bool positiveSideIsHead = true;

    // Ordered contour points in source-mesh space. The closing edge is
    // implicit (last point -> first point); do not repeat the first point.
    std::vector<SeamVec3> seamLoop;

    SeamReviewStatus reviewStatus = SeamReviewStatus::Candidate;
    std::string reviewedBy;
    std::string reviewRecord;
};

struct SeamProfileValidation {
    bool valid = false;
    std::string error;
};

class HeadBodySeamProfileValidator final {
public:
    // Validation checks structure and source identity metadata only. It does
    // not certify anatomy, visual quality, watertightness, or morph stability.
    static SeamProfileValidation validate(const HeadBodySeamProfile& profile);
};

} // namespace makeskin::uv
