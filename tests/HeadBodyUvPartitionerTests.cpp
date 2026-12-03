#include "uv/HeadBodyUvPartitioner.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace makeskin::uv;

int main() {
    const std::vector<SourceUvTriangle> triangles = {
        {10, {{0.10f,0.60f},{0.30f,0.60f},{0.20f,0.90f}}},
        {20, {{0.10f,0.10f},{0.90f,0.10f},{0.50f,0.40f}}}
    };
    const std::vector<FaceRegionAssignment> owners = {
        {10, SkinRegion::Head}, {20, SkinRegion::Body}
    };
    UvPartitionResult result;
    std::string error;
    assert(HeadBodyUvPartitioner::build(triangles, owners, {}, result, &error));
    assert(result.remapTriangles.size() == 2);
    assert(result.headTriangleCount == 1 && result.bodyTriangleCount == 1);
    assert(result.remapTriangles[0].isHead);
    assert(!result.remapTriangles[1].isHead);
    for (const auto& tri : result.remapTriangles) {
        for (const auto& uv : tri.dstUv) {
            assert(uv.x >= 0.02f - 1e-5f && uv.x <= 0.98f + 1e-5f);
            assert(uv.y >= 0.02f - 1e-5f && uv.y <= 0.98f + 1e-5f);
        }
    }
    auto missing = owners;
    missing.pop_back();
    assert(!HeadBodyUvPartitioner::build(triangles, missing, {}, result, &error));
    auto duplicate = owners;
    duplicate.push_back(owners.front());
    assert(!HeadBodyUvPartitioner::build(triangles, duplicate, {}, result, &error));
    UvPartitionConfig bad;
    bad.padding = 0.5f;
    assert(!HeadBodyUvPartitioner::build(triangles, owners, bad, result, &error));
    std::cout << "HeadBodyUvPartitionerTests passed\n";
    return 0;
}
