#include "uv/HeadBodySeamProfile.hpp"

#include <cassert>
#include <iostream>

using namespace makeskin::uv;

int main() {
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

    assert(HeadBodySeamProfileValidator::validate(profile).valid);
    auto approved = profile;
    approved.reviewStatus = SeamReviewStatus::Approved;
    assert(!HeadBodySeamProfileValidator::validate(approved).valid);
    approved.reviewedBy = "reviewer";
    approved.reviewRecord = "Visual review record reference";
    assert(HeadBodySeamProfileValidator::validate(approved).valid);

    SeamSourceIdentity identity{std::string(64, 'a'), 19158, 13378};
    assert(HeadBodySeamProfileValidator::validateForSource(approved, identity).valid);
    auto wrongIdentity = identity;
    wrongIdentity.sha256 = std::string(64, 'b');
    assert(!HeadBodySeamProfileValidator::validateForSource(approved, wrongIdentity).valid);
    wrongIdentity = identity;
    ++wrongIdentity.faceCount;
    assert(!HeadBodySeamProfileValidator::validateForSource(approved, wrongIdentity).valid);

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
    assert(!HeadBodySeamProfileApplier::clipApprovedProfile(
        geometry, profile, identity, clipped, &error));
    assert(HeadBodySeamProfileApplier::clipApprovedProfile(
        geometry, approved, identity, clipped, &error));
    assert(clipped.headTriangleCount > 0 && clipped.bodyTriangleCount > 0);

    auto wrongHash = profile;
    wrongHash.sourceMeshSha256 = "hm08.obj";
    assert(!HeadBodySeamProfileValidator::validate(wrongHash).valid);
    auto offPlane = profile;
    offPlane.seamLoop[0].y += 0.1;
    assert(!HeadBodySeamProfileValidator::validate(offPlane).valid);
    auto repeatedClose = profile;
    repeatedClose.seamLoop.push_back(repeatedClose.seamLoop.front());
    assert(!HeadBodySeamProfileValidator::validate(repeatedClose).valid);
    auto missingSourceCounts = profile;
    missingSourceCounts.sourceFaceCount = 0;
    assert(!HeadBodySeamProfileValidator::validate(missingSourceCounts).valid);

    std::cout << "HeadBodySeamProfileTests passed\n";
}
