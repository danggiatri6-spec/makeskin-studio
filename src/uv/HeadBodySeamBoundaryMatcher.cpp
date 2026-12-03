#include "HeadBodySeamBoundaryMatcher.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

namespace makeskin::uv {
namespace {
struct PointKey {
    std::int64_t x = 0, y = 0, z = 0;
    bool operator<(const PointKey& other) const noexcept {
        if (x != other.x) return x < other.x;
        if (y != other.y) return y < other.y;
        return z < other.z;
    }
    bool operator==(const PointKey& other) const noexcept {
        return x == other.x && y == other.y && z == other.z;
    }
};
struct EdgeKey {
    PointKey a, b;
    bool operator<(const EdgeKey& other) const noexcept {
        if (a < other.a) return true;
        if (other.a < a) return false;
        return b < other.b;
    }
};
struct EdgeUse {
    std::size_t count = 0;
    SeamVec3 first, second;
};
using EdgeMap = std::map<EdgeKey, EdgeUse>;

double axisValue(const SeamVec3& p, SeamAxis axis) {
    switch (axis) {
        case SeamAxis::X: return p.x;
        case SeamAxis::Y: return p.y;
        case SeamAxis::Z: return p.z;
    }
    return p.y;
}
bool pointKey(const SeamVec3& p, double tolerance, PointKey& key) {
    const double values[3] = {p.x / tolerance, p.y / tolerance, p.z / tolerance};
    for (double value : values) {
        if (!std::isfinite(value) ||
            value < static_cast<double>(std::numeric_limits<std::int64_t>::min()) + 1.0 ||
            value > static_cast<double>(std::numeric_limits<std::int64_t>::max()) - 1.0)
            return false;
    }
    key = {static_cast<std::int64_t>(std::llround(values[0])),
           static_cast<std::int64_t>(std::llround(values[1])),
           static_cast<std::int64_t>(std::llround(values[2]))};
    return true;
}
double distance(const SeamVec3& a, const SeamVec3& b) {
    const double x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x*x + y*y + z*z);
}
EdgeKey edgeKey(PointKey a, PointKey b) {
    if (b < a) std::swap(a, b);
    return {a, b};
}
bool collect(const SeamClipResult& clipped, SkinRegion region, SeamAxis axis,
             double coordinate, double tolerance, EdgeMap& boundaries,
             std::string* error) {
    EdgeMap allEdges;
    for (const auto& triangle : clipped.triangles) {
        if (triangle.region != region) continue;
        for (int i = 0; i < 3; ++i) {
            const SeamVec3& a = triangle.position[i];
            const SeamVec3& b = triangle.position[(i + 1) % 3];
            if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z) ||
                !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) {
                if (error) *error = "Clipped mesh contains a non-finite position.";
                return false;
            }
            PointKey ka, kb;
            if (!pointKey(a, tolerance, ka) || !pointKey(b, tolerance, kb)) {
                if (error) *error = "Seam coordinate scale exceeds the supported quantization range.";
                return false;
            }
            if (ka == kb) continue;
            auto& use = allEdges[edgeKey(ka, kb)];
            if (use.count == 0) { use.first = a; use.second = b; }
            ++use.count;
        }
    }
    for (const auto& item : allEdges) {
        if (item.second.count != 1) continue;
        const auto& a = item.second.first;
        const auto& b = item.second.second;
        if (std::abs(axisValue(a, axis) - coordinate) <= tolerance &&
            std::abs(axisValue(b, axis) - coordinate) <= tolerance)
            boundaries.emplace(item.first, item.second);
    }
    return true;
}
}

bool HeadBodySeamBoundaryMatcher::analyze(const SeamClipResult& clipped,
                                           SeamAxis axis,
                                           double coordinate,
                                           double tolerance,
                                           SeamBoundaryMatchReport& output,
                                           std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (clipped.triangles.empty())
        return fail("No clipped triangles were supplied.");
    if (!std::isfinite(coordinate) || !std::isfinite(tolerance) || tolerance <= 0.0)
        return fail("Seam coordinate must be finite and tolerance must be positive.");

    EdgeMap head, body;
    std::string collectError;
    if (!collect(clipped, SkinRegion::Head, axis, coordinate, tolerance, head, &collectError) ||
        !collect(clipped, SkinRegion::Body, axis, coordinate, tolerance, body, &collectError))
        return fail(collectError);

    SeamBoundaryMatchReport report;
    report.headBoundaryEdgeCount = head.size();
    report.bodyBoundaryEdgeCount = body.size();
    for (const auto& item : head) {
        const auto found = body.find(item.first);
        if (found == body.end()) {
            ++report.unmatchedHeadEdgeCount;
            continue;
        }
        ++report.matchedEdgeCount;
        const double direct = std::max(distance(item.second.first, found->second.first),
                                       distance(item.second.second, found->second.second));
        const double reversed = std::max(distance(item.second.first, found->second.second),
                                         distance(item.second.second, found->second.first));
        report.maximumEndpointGap = std::max(report.maximumEndpointGap,
                                               std::min(direct, reversed));
    }
    for (const auto& item : body)
        if (head.find(item.first) == head.end()) ++report.unmatchedBodyEdgeCount;

    if (head.empty() || body.empty())
        report.error = "Both Head and Body must expose at least one seam-plane boundary edge.";
    else if (report.unmatchedHeadEdgeCount != 0 || report.unmatchedBodyEdgeCount != 0)
        report.error = "Head and Body seam boundary edge sets do not match.";
    else if (report.maximumEndpointGap > tolerance * 1.732051 + 1e-12)
        report.error = "Matched seam boundary endpoints exceed the configured positional tolerance.";
    else
        report.valid = true;

    output = report;
    if (error) *error = report.error;
    return report.valid;
}


bool HeadBodySeamBoundaryMatcher::analyzeAgainstContour(
    const SeamClipResult& clipped, SeamAxis axis, double coordinate, double tolerance,
    const std::vector<SeamVec3>& orderedContour,
    SeamBoundaryMatchReport& output, std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (orderedContour.size() < 3)
        return fail("The ordered seam contour requires at least three points.");

    SeamBoundaryMatchReport paired;
    std::string localError;
    const bool pairedValid = analyze(clipped, axis, coordinate, tolerance, paired, &localError);
    EdgeMap head, body;
    if (!collect(clipped, SkinRegion::Head, axis, coordinate, tolerance, head, &localError) ||
        !collect(clipped, SkinRegion::Body, axis, coordinate, tolerance, body, &localError))
        return fail(localError);

    std::vector<std::pair<SeamVec3, SeamVec3>> segments;
    segments.reserve(orderedContour.size());
    for (std::size_t i = 0; i < orderedContour.size(); ++i) {
        const SeamVec3& a = orderedContour[i];
        const SeamVec3& b = orderedContour[(i + 1) % orderedContour.size()];
        if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z) ||
            !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z))
            return fail("The ordered seam contour contains a non-finite point.");
        if (std::abs(axisValue(a, axis) - coordinate) > tolerance ||
            std::abs(axisValue(b, axis) - coordinate) > tolerance)
            return fail("The ordered seam contour is not on the configured seam plane.");
        PointKey ka, kb;
        if (!pointKey(a, tolerance, ka) || !pointKey(b, tolerance, kb))
            return fail("Seam contour coordinate scale exceeds the supported quantization range.");
        if (ka == kb)
            return fail("The ordered seam contour contains a zero-length edge at the configured tolerance.");
        segments.emplace_back(a, b);
    }

    // A profile segment may be represented by several shorter clipped edges
    // (for example, after polygon triangulation). Compare geometric coverage,
    // not quantized edge-key equality.
    const auto coverage = [&](const EdgeMap& boundary, std::size_t& missing,
                              bool& everyBoundaryEdgeOnContour) {
        missing = 0;
        everyBoundaryEdgeOnContour = true;
        std::map<EdgeKey, bool> assigned;
        for (const auto& edge : boundary) assigned.emplace(edge.first, false);

        for (const auto& segment : segments) {
            const SeamVec3& a = segment.first;
            const SeamVec3& b = segment.second;
            const double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            const double lengthSquared = dx*dx + dy*dy + dz*dz;
            const double length = std::sqrt(lengthSquared);
            if (!std::isfinite(length) || length <= tolerance) {
                ++missing;
                continue;
            }
            const auto parameter = [&](const SeamVec3& p) {
                return ((p.x-a.x)*dx + (p.y-a.y)*dy + (p.z-a.z)*dz) / lengthSquared;
            };
            const auto distanceToSegment = [&](const SeamVec3& p) {
                const double t = std::max(0.0, std::min(1.0, parameter(p)));
                const SeamVec3 closest{a.x+t*dx, a.y+t*dy, a.z+t*dz};
                return distance(p, closest);
            };

            std::vector<std::pair<double, double>> intervals;
            for (const auto& edge : boundary) {
                const SeamVec3& p = edge.second.first;
                const SeamVec3& q = edge.second.second;
                if (distanceToSegment(p) > tolerance || distanceToSegment(q) > tolerance)
                    continue;
                double t0 = parameter(p), t1 = parameter(q);
                if (t1 < t0) std::swap(t0, t1);
                const double lo = std::max(0.0, t0);
                const double hi = std::min(1.0, t1);
                if (hi <= lo) continue;
                intervals.emplace_back(lo, hi);
                assigned[edge.first] = true;
            }
            std::sort(intervals.begin(), intervals.end());
            const double parameterTolerance = tolerance / length;
            double coveredUntil = 0.0;
            bool complete = !intervals.empty();
            for (const auto& interval : intervals) {
                if (interval.first > coveredUntil + parameterTolerance) {
                    complete = false;
                    break;
                }
                if (interval.first < coveredUntil - parameterTolerance) {
                    complete = false;
                    break; // overlapping boundary segments are not a clean seam
                }
                coveredUntil = std::max(coveredUntil, interval.second);
            }
            if (coveredUntil < 1.0 - parameterTolerance) complete = false;
            if (!complete) ++missing;
        }
        for (const auto& item : assigned)
            if (!item.second) everyBoundaryEdgeOnContour = false;
    };

    SeamBoundaryMatchReport report = paired;
    report.contourEdgeCount = segments.size();
    report.unmatchedContourEdgeCount = 0;
    report.missingHeadContourEdgeCount = 0;
    report.missingBodyContourEdgeCount = 0;
    bool headEdgesOnContour = true, bodyEdgesOnContour = true;
    coverage(head, report.missingHeadContourEdgeCount, headEdgesOnContour);
    coverage(body, report.missingBodyContourEdgeCount, bodyEdgesOnContour);
    report.unmatchedContourEdgeCount =
        std::max(report.missingHeadContourEdgeCount, report.missingBodyContourEdgeCount);

    if (!pairedValid) {
        report.valid = false;
        report.error = localError.empty() ? "Head and Body seam boundaries do not match." : localError;
    } else if (report.missingHeadContourEdgeCount != 0 ||
               report.missingBodyContourEdgeCount != 0 ||
               !headEdgesOnContour || !bodyEdgesOnContour) {
        report.valid = false;
        report.error = "Clipped Head/Body boundary segments do not continuously cover the ordered profile contour.";
    } else {
        report.valid = true;
        report.error.clear();
    }
    output = report;
    if (error) *error = report.error;
    return report.valid;
}

} // namespace makeskin::uv
