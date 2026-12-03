#pragma once

#include "HeadBodySeamClipper.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace makeskin::uv {

enum class SeamReviewStatus { Candidate, Approved };

struct HeadBodySeamProfile {
    // Schema v2 records the OBJ group used for source face counting.
    unsigned int schemaVersion = 2;
    // SHA-256 of the exact source OBJ bytes; never use a filename as identity.
    std::string sourceMeshSha256;
    std::size_t sourceVertexCount = 0;
    // Raw OBJ polygon face count before fan triangulation, scoped to sourceGroup.
    std::size_t sourceFaceCount = 0;
    std::string sourceGroup = "body";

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

struct SeamSourceIdentity {
    std::string sha256;
    std::size_t vertexCount = 0;
    std::size_t faceCount = 0;
    std::string group;
};

struct SeamProfileValidation {
    bool valid = false;
    std::string error;
};

class HeadBodySeamProfileValidator final {
public:
    // Structural validation does not certify anatomy, visual quality,
    // watertightness, or morph stability.
    static SeamProfileValidation validate(const HeadBodySeamProfile& profile);

    // Exact source identity is required before a stored profile can be used.
    static SeamProfileValidation validateForSource(
        const HeadBodySeamProfile& profile,
        const SeamSourceIdentity& source);
};

// Candidate factory: extracts a closed contour and exact OBJ identity, but never approves it.\nclass HeadBodySeamProfileFactory final {\npublic:\n    static bool createCandidateFromObj(const std::string& exactObjBytes,\n                                        const std::string& requiredGroup,\n                                        SeamAxis axis,\n                                        double coordinate,\n                                        double tolerance,\n                                        bool positiveSideIsHead,\n                                        HeadBodySeamProfile& output,\n                                        std::string* error = nullptr);\n};\n\n// Production application gate: only an Approved profile matching the exact
// loaded source mesh identity may drive the generic geometric clipper.
class HeadBodySeamProfileApplier final {
public:
    static bool clipApprovedProfileFromObj(
        const std::vector<GeometricUvTriangle>& sourceTriangles,
        const HeadBodySeamProfile& profile,
        const std::string& exactObjBytes,
        const std::string& requiredGroup,
        SeamClipResult& output,
        std::string* error = nullptr);

    static bool clipApprovedProfile(
        const std::vector<GeometricUvTriangle>& sourceTriangles,
        const HeadBodySeamProfile& profile,
        const SeamSourceIdentity& sourceIdentity,
        SeamClipResult& output,
        std::string* error = nullptr);
};

} // namespace makeskin::uv
