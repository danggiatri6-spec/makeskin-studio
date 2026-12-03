#include "uv/HeadBodySeamProfile.hpp"
#include "uv/ObjSourceIdentityReader.hpp"
#include "uv/ObjUvTriangleReader.hpp"

#include <cstdlib>
#include <iostream>

using namespace makeskin::uv;

#define REQUIRE(condition) do { if (!(condition)) { \
    std::cerr << "Requirement failed at line " << __LINE__ << ": " #condition << '\\n'; \
    return EXIT_FAILURE; \
} } while (false)

int main() {
    // The candidate factory extracts a deterministic closed contour and exact
    // source identity, but deliberately leaves the profile unapproved.
    const std::string candidateObj =
        "v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\n"
        "v -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\n"
        "g body\nf 1 2 3 4\nf 5 6 7 8\nf 1 4 8 5\nf 2 3 7 6\n";
    HeadBodySeamProfile generatedCandidate;
    std::string factoryError;
    REQUIRE(HeadBodySeamProfileFactory::createCandidateFromObj(
        candidateObj, "body", SeamAxis::Y, 0.0, 1e-6, true,
        generatedCandidate, &factoryError));
    REQUIRE(generatedCandidate.reviewStatus == SeamReviewStatus::Candidate);
    REQUIRE(generatedCandidate.reviewedBy.empty());
    REQUIRE(generatedCandidate.reviewRecord.empty());
    REQUIRE(generatedCandidate.sourceGroup == "body");
    REQUIRE(generatedCandidate.seamLoop.size() == 4);
    REQUIRE(HeadBodySeamProfileValidator::validate(generatedCandidate).valid);

    HeadBodySeamProfile profile;
    profile.sourceMeshSha256 = std::string(64, 'a');
    profile.sourceVertexCount = 19158;
    profile.sourceFaceCount = 13378;
    profile.axis = SeamAxis::Y;
    profile.coordinate = 6.0;
    profile.tolerance = 1e-6;
    profile.reviewStatus = SeamReviewStatus::Candidate;
    profile.seamLoop = {
        {-1.0, 6.0, -1.0}, {1.0, 6.0, -1.0},
        {1.0, 6.0, 1.0}, {-1.0, 6.0, 1.0}
    };

    REQUIRE(HeadBodySeamProfileValidator::validate(profile).valid);
    auto approved = profile;
    approved.reviewStatus = SeamReviewStatus::Approved;
    REQUIRE(!HeadBodySeamProfileValidator::validate(approved).valid);
    approved.reviewedBy = "reviewer";
    approved.reviewRecord = "Visual review record reference";
    REQUIRE(HeadBodySeamProfileValidator::validate(approved).valid);

    SeamSourceIdentity identity{std::string(64, 'a'), 19158, 13378, "body"};
    REQUIRE(HeadBodySeamProfileValidator::validateForSource(approved, identity).valid);
    auto wrongIdentity = identity;
    wrongIdentity.sha256 = std::string(64, 'b');
    REQUIRE(!HeadBodySeamProfileValidator::validateForSource(approved, wrongIdentity).valid);
    wrongIdentity = identity;
    ++wrongIdentity.faceCount;
    REQUIRE(!HeadBodySeamProfileValidator::validateForSource(approved, wrongIdentity).valid);
    wrongIdentity = identity;
    wrongIdentity.group = "other";
    REQUIRE(!HeadBodySeamProfileValidator::validateForSource(approved, wrongIdentity).valid);

    std::vector<GeometricUvTriangle> geometry(1);
    geometry[0].sourceFaceId = 42;
    geometry[0].position[0] = {0.0, 5.0, 0.0};
    geometry[0].position[1] = {1.0, 7.0, 0.0};
    geometry[0].position[2] = {0.0, 7.0, 1.0};
    geometry[0].atlasUv[0] = {0.0f, 0.0f};
    geometry[0].atlasUv[1] = {1.0f, 0.0f};
    geometry[0].atlasUv[2] = {0.0f, 1.0f};

    SeamClipResult clipped;
    std::string error;
    REQUIRE(!HeadBodySeamProfileApplier::clipApprovedProfile(
        geometry, profile, identity, clipped, &error));
    REQUIRE(HeadBodySeamProfileApplier::clipApprovedProfile(
        geometry, approved, identity, clipped, &error));
    REQUIRE(clipped.headTriangleCount > 0 && clipped.bodyTriangleCount > 0);


    // Integration path: identity is derived from the exact OBJ bytes at the
    // application boundary; stale source bytes must fail closed.
    const std::string obj =
        "v 0 5 0\n"
        "v 1 7 0\n"
        "v 0 7 1\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 0 1\n"
        "g body\n"
        "f 1/1 2/2 3/3\n";
    std::vector<GeometricUvTriangle> parsed;
    REQUIRE(ObjUvTriangleReader::parseGeometric(obj, {"body"}, parsed, &error));
    SeamSourceIdentity parsedIdentity;
    REQUIRE(ObjSourceIdentityReader::inspect(obj, {"body"}, parsedIdentity, &error));
    HeadBodySeamProfile objProfile;
    objProfile.sourceMeshSha256 = parsedIdentity.sha256;
    objProfile.sourceVertexCount = parsedIdentity.vertexCount;
    objProfile.sourceFaceCount = parsedIdentity.faceCount;
    objProfile.sourceGroup = "body";
    objProfile.axis = SeamAxis::Y;
    objProfile.coordinate = 6.0;
    objProfile.tolerance = 1e-6;
    objProfile.reviewStatus = SeamReviewStatus::Approved;
    objProfile.reviewedBy = "test reviewer";
    objProfile.reviewRecord = "synthetic fixture only";
    objProfile.seamLoop = {{-1,6,-1},{1,6,-1},{1,6,1},{-1,6,1}};
    REQUIRE(HeadBodySeamProfileApplier::clipApprovedProfileFromObj(
        parsed, objProfile, obj, "body", clipped, &error));
    REQUIRE(!HeadBodySeamProfileApplier::clipApprovedProfileFromObj(
        parsed, objProfile, obj + "# changed\n", "body", clipped, &error));
    REQUIRE(!HeadBodySeamProfileApplier::clipApprovedProfileFromObj(
        parsed, objProfile, obj, "other", clipped, &error));

    auto wrongHash = profile;
    wrongHash.sourceMeshSha256 = "hm08.obj";
    REQUIRE(!HeadBodySeamProfileValidator::validate(wrongHash).valid);
    auto offPlane = profile;
    offPlane.seamLoop[0].y += 0.1;
    REQUIRE(!HeadBodySeamProfileValidator::validate(offPlane).valid);
    auto repeatedClose = profile;
    repeatedClose.seamLoop.push_back(repeatedClose.seamLoop.front());
    REQUIRE(!HeadBodySeamProfileValidator::validate(repeatedClose).valid);
    auto missingSourceCounts = profile;
    missingSourceCounts.sourceFaceCount = 0;
    REQUIRE(!HeadBodySeamProfileValidator::validate(missingSourceCounts).valid);

    auto bowTie = profile;
    bowTie.seamLoop = {
        {-1.0, 6.0, -1.0}, {1.0, 6.0, -1.0},
        {1.0, 6.0, 1.0}, {-1.0, 6.0, 1.0},
        {0.0, 6.0, -2.0}
    };
    REQUIRE(!HeadBodySeamProfileValidator::validate(bowTie).valid);

    auto zeroArea = profile;
    zeroArea.seamLoop = {
        {-1.0, 6.0, 0.0}, {0.0, 6.0, 0.0}, {1.0, 6.0, 0.0}
    };
    REQUIRE(!HeadBodySeamProfileValidator::validate(zeroArea).valid);

    std::cout << "HeadBodySeamProfileTests passed\n";
}
