#include "uv/HeadBodySeamBoundaryMatcher.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace makeskin::uv;

int main() {
    GeometricUvTriangle triangle;
    triangle.sourceFaceId = 7;
    triangle.position[0] = {-1.0, 0.0, 0.0}; triangle.atlasUv[0] = {0.0f, 0.0f};
    triangle.position[1] = { 1.0, 0.0, 0.0}; triangle.atlasUv[1] = {1.0f, 0.0f};
    triangle.position[2] = { 1.0, 2.0, 0.0}; triangle.atlasUv[2] = {1.0f, 1.0f};

    SeamClipConfig config;
    config.axis = SeamAxis::X;
    config.coordinate = 0.0;
    config.tolerance = 1e-8;

    SeamClipResult clipped;
    std::string error;
    assert(HeadBodySeamClipper::clip({triangle}, config, clipped, &error));

    SeamBoundaryMatchReport report;
    assert(HeadBodySeamBoundaryMatcher::analyze(
        clipped, config.axis, config.coordinate, config.tolerance, report, &error));
    assert(report.headBoundaryEdgeCount == 1);
    assert(report.bodyBoundaryEdgeCount == 1);
    assert(report.matchedEdgeCount == 1);
    assert(report.unmatchedHeadEdgeCount == 0);
    assert(report.unmatchedBodyEdgeCount == 0);
    assert(report.maximumEndpointGap <= 1e-12);

    // A Body-side endpoint moved away from the shared contour must be detected.
    auto broken = clipped;
    bool moved = false;
    for (auto& out : broken.triangles) {
        if (out.region != SkinRegion::Body) continue;
        for (auto& point : out.position) {
            if (std::abs(point.x) <= 1e-12 && std::abs(point.y - 1.0) <= 1e-12) {
                point.y += 0.01;
                moved = true;
                break;
            }
        }
        if (moved) break;
    }
    assert(moved);
    SeamBoundaryMatchReport brokenReport;
    assert(!HeadBodySeamBoundaryMatcher::analyze(
        broken, config.axis, config.coordinate, config.tolerance, brokenReport, &error));
    assert(brokenReport.unmatchedHeadEdgeCount + brokenReport.unmatchedBodyEdgeCount > 0);

    std::cout << "HeadBodySeamBoundaryMatcherTests passed\n";
}
