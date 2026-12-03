#include "uv/HeadBodySeamBoundaryMatcher.hpp"

#include <cassert>
#include <cmath>
#include <iostream>\n#include <vector>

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
    // Simulate triangulation subdividing one long profile edge into two
    // collinear boundary edges on both output parts.
    const auto splitContourEdge = [](SeamClipResult& mesh, SkinRegion region) {
        const SeamVec3 start{0.0, 0.0, 0.0};
        const SeamVec3 finish{0.0, 1.0, 0.0};
        const SeamVec3 midpoint{0.0, 0.5, 0.0};
        std::vector<ClippedUvTriangle> rebuilt;
        bool didSplit = false;
        for (const auto& triangle : mesh.triangles) {
            if (triangle.region != region) {
                rebuilt.push_back(triangle);
                continue;
            }
            int edgeIndex = -1;
            bool forward = true;
            for (int i = 0; i < 3; ++i) {
                const auto& p = triangle.position[i];
                const auto& q = triangle.position[(i + 1) % 3];
                const auto near = [](const SeamVec3& x, const SeamVec3& y) {
                    return std::abs(x.x-y.x) < 1e-12 &&
                           std::abs(x.y-y.y) < 1e-12 &&
                           std::abs(x.z-y.z) < 1e-12;
                };
                if (near(p, start) && near(q, finish)) {
                    edgeIndex = i; forward = true; break;
                }
                if (near(p, finish) && near(q, start)) {
                    edgeIndex = i; forward = false; break;
                }
            }
            if (edgeIndex < 0) {
                rebuilt.push_back(triangle);
                continue;
            }
            const int next = (edgeIndex + 1) % 3;
            const int third = (edgeIndex + 2) % 3;
            const float u = 0.5f * (triangle.atlasUv[edgeIndex].u + triangle.atlasUv[next].u);
            const float v = 0.5f * (triangle.atlasUv[edgeIndex].v + triangle.atlasUv[next].v);
            const UvVec2 midUv{u, v};
            ClippedUvTriangle first = triangle;
            ClippedUvTriangle second = triangle;
            first.position[edgeIndex] = triangle.position[edgeIndex];
            first.position[next] = midpoint;
            first.position[third] = triangle.position[third];
            first.atlasUv[edgeIndex] = triangle.atlasUv[edgeIndex];
            first.atlasUv[next] = midUv;
            first.atlasUv[third] = triangle.atlasUv[third];
            second.position[edgeIndex] = midpoint;
            second.position[next] = triangle.position[next];
            second.position[third] = triangle.position[third];
            second.atlasUv[edgeIndex] = midUv;
            second.atlasUv[next] = triangle.atlasUv[next];
            second.atlasUv[third] = triangle.atlasUv[third];
            if (!forward) {
                // The edge orientation is inherited from the source triangle;
                // the midpoint split itself is orientation-independent.
            }
            rebuilt.push_back(first);
            rebuilt.push_back(second);
            didSplit = true;
        }
        mesh.triangles = std::move(rebuilt);
        return didSplit;
    };
    assert(splitContourEdge(tetraCut, SkinRegion::Head));
    assert(splitContourEdge(tetraCut, SkinRegion::Body));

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
