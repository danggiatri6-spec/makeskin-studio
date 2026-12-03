#include "HeadBodyUvPartitioner.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace makeskin::uv {
namespace {
struct Bounds {
    float minX = 0.0f, minY = 0.0f;
    float maxX = 0.0f, maxY = 0.0f;
    bool initialized = false;
    void include(const UvVec2& p) {
        if (!initialized) {
            minX = maxX = p.x; minY = maxY = p.y; initialized = true;
            return;
        }
        minX = std::min(minX, p.x); minY = std::min(minY, p.y);
        maxX = std::max(maxX, p.x); maxY = std::max(maxY, p.y);
    }
};
UvVec2 normalize(const UvVec2& p, const Bounds& b, float padding) {
    const float usable = 1.0f - 2.0f * padding;
    const float width = b.maxX - b.minX;
    const float height = b.maxY - b.minY;
    const float scale = usable / std::max(width, height);
    const float usedW = width * scale;
    const float usedH = height * scale;
    const float offsetX = (1.0f - usedW) * 0.5f;
    const float offsetY = (1.0f - usedH) * 0.5f;
    return {offsetX + (p.x - b.minX) * scale,
            offsetY + (p.y - b.minY) * scale};
}
}

bool HeadBodyUvPartitioner::build(
    const std::vector<SourceUvTriangle>& sourceTriangles,
    const std::vector<FaceRegionAssignment>& assignments,
    const UvPartitionConfig& config,
    UvPartitionResult& output,
    std::string* error) {
    const auto fail = [error](const char* message) {
        if (error) *error = message;
        return false;
    };
    if (sourceTriangles.empty() || assignments.empty())
        return fail("Source triangles and face ownership assignments are required.");
    if (!std::isfinite(config.padding) || config.padding < 0.0f || config.padding >= 0.25f)
        return fail("UV padding must be finite and in the range [0, 0.25).");

    std::unordered_map<std::uint64_t, SkinRegion> ownership;
    ownership.reserve(assignments.size());
    for (const auto& assignment : assignments) {
        if (!ownership.emplace(assignment.sourceFaceId, assignment.region).second)
            return fail("A source face has duplicate region assignments.");
    }

    Bounds head, body;
    std::unordered_set<std::uint64_t> sourceFaceIds;
    sourceFaceIds.reserve(sourceTriangles.size());
    for (const auto& triangle : sourceTriangles) {
        if (!sourceFaceIds.insert(triangle.sourceFaceId).second)
            return fail("The source triangle list contains duplicate face IDs.");
        const auto it = ownership.find(triangle.sourceFaceId);
        if (it == ownership.end())
            return fail("A source face has no Head/Body ownership assignment.");
        Bounds& bounds = it->second == SkinRegion::Head ? head : body;
        for (const auto& uv : triangle.atlasUv) {
            if (!std::isfinite(uv.x) || !std::isfinite(uv.y))
                return fail("Source UV coordinates must be finite.");
            bounds.include(uv);
        }
    }
    if (ownership.size() != sourceTriangles.size())
        return fail("Ownership assignments contain faces absent from the source triangle list.");
    const auto validBounds = [](const Bounds& b) {
        return b.initialized && (b.maxX - b.minX) > 1e-7f && (b.maxY - b.minY) > 1e-7f;
    };
    if (!validBounds(head) || !validBounds(body))
        return fail("Both Head and Body regions need non-degenerate UV bounds.");

    UvPartitionResult result;
    result.remapTriangles.reserve(sourceTriangles.size());
    for (const auto& source : sourceTriangles) {
        const SkinRegion region = ownership.at(source.sourceFaceId);
        RemapTriangle remap;
        remap.isHead = region == SkinRegion::Head;
        const Bounds& bounds = remap.isHead ? head : body;
        for (int i = 0; i < 3; ++i) {
            remap.srcUv[i] = source.atlasUv[i];
            remap.dstUv[i] = normalize(source.atlasUv[i], bounds, config.padding);
        }
        result.remapTriangles.push_back(remap);
        if (remap.isHead) ++result.headTriangleCount;
        else ++result.bodyTriangleCount;
    }
    output = std::move(result);
    if (error) error->clear();
    return true;
}

} // namespace makeskin::uv
