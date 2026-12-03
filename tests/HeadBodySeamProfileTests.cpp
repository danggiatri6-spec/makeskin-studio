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

    auto result = HeadBodySeamProfileValidator::validate(profile);
    assert(result.valid); // Candidate profiles may be structurally valid.

    auto approved = profile;
    approved.reviewStatus = SeamReviewStatus::Approved;
    assert(!HeadBodySeamProfileValidator::validate(approved).valid);
    approved.reviewedBy = "reviewer";
    approved.reviewRecord = "Visual review record reference";
    assert(HeadBodySeamProfileValidator::validate(approved).valid);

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
