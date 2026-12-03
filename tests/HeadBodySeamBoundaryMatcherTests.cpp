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


    // A tetrahedron cut by X=0 produces a closed triangular contour.
    const auto makeTriangle = [](std::uint64_t id, SeamVec3 a, SeamVec3 b, SeamVec3 c) {
        GeometricUvTriangle t;
        t.sourceFaceId = id;
        t.position[0] = a; t.position[1] = b; t.position[2] = c;
        t.atlasUv[0] = {0.0f, 0.0f}; t.atlasUv[1] = {1.0f, 0.0f};
        t.atlasUv[2] = {0.5f, 1.0f};
        return t;
    };
    const SeamVec3 a{1.0, 0.0, 0.0};
    const SeamVec3 b{-1.0, 0.0, 0.0};
    const SeamVec3 c{-1.0, 2.0, 0.0};
    const SeamVec3 d{-1.0, 0.0, 2.0};
    std::vector<GeometricUvTriangle> tetrahedron = {
        makeTriangle(1, a, b, c),
        makeTriangle(2, a, c, d),
        makeTriangle(3, a, d, b),
        makeTriangle(4, b, d, c)
    };
    SeamClipResult tetraCut;
    assert(HeadBodySeamClipper::clip(tetrahedron, config, tetraCut, &error));
    const std::vector<SeamVec3> exactContour = {
        {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}
    };
    SeamBoundaryMatchReport contourReport;
    assert(HeadBodySeamBoundaryMatcher::analyzeAgainstContour(
        tetraCut, config.axis, config.coordinate, config.tolerance,
        exactContour, contourReport, &error));
    assert(contourReport.contourEdgeCount == 3);
    assert(contourReport.unmatchedContourEdgeCount == 0);
    assert(contourReport.missingHeadContourEdgeCount == 0);
    assert(contourReport.missingBodyContourEdgeCount == 0);

    auto wrongContour = exactContour;
    wrongContour[1].y += 0.1;
    SeamBoundaryMatchReport wrongContourReport;
    assert(!HeadBodySeamBoundaryMatcher::analyzeAgainstContour(
        tetraCut, config.axis, config.coordinate, config.tolerance,
        wrongContour, wrongContourReport, &error));
    assert(wrongContourReport.unmatchedContourEdgeCount > 0);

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
