#include "HeadBodySeamProfile.hpp"
#include "ObjSourceIdentityReader.hpp"
#include "HeadBodySeamAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <utility>

namespace makeskin::uv {
namespace {
double axisValue(const SeamVec3& p, SeamAxis axis) {
    switch (axis) {
        case SeamAxis::X: return p.x;
        case SeamAxis::Y: return p.y;
        case SeamAxis::Z: return p.z;
    }
    return p.y;
}
bool isSha256(const std::string& value) {
    return value.size() == 64 &&
        std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return std::isxdigit(c) != 0;
        });
}
double distanceSquared(const SeamVec3& a, const SeamVec3& b) {
    const double dx=a.x-b.x, dy=a.y-b.y, dz=a.z-b.z;
    return dx*dx+dy*dy+dz*dz;
}
struct Point2 { double x=0.0, y=0.0; };
Point2 project(const SeamVec3& p, SeamAxis axis) {
    switch (axis) {
        case SeamAxis::X: return {p.y, p.z};
        case SeamAxis::Y: return {p.x, p.z};
        case SeamAxis::Z: return {p.x, p.y};
    }
    return {p.x, p.z};
}
double cross(const Point2& a, const Point2& b, const Point2& c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
bool onSegment(const Point2& a, const Point2& b, const Point2& p, double eps) {
    return std::abs(cross(a,b,p)) <= eps*eps &&
        p.x >= std::min(a.x,b.x)-eps && p.x <= std::max(a.x,b.x)+eps &&
        p.y >= std::min(a.y,b.y)-eps && p.y <= std::max(a.y,b.y)+eps;
}
bool segmentsIntersect(const Point2& a, const Point2& b,
                       const Point2& c, const Point2& d, double eps) {
    const double abC=cross(a,b,c), abD=cross(a,b,d);
    const double cdA=cross(c,d,a), cdB=cross(c,d,b);
    const auto sign=[eps](double value) { return value>eps*eps?1:(value< -eps*eps?-1:0); };
    const int s1=sign(abC), s2=sign(abD), s3=sign(cdA), s4=sign(cdB);
    if (s1*s2<0 && s3*s4<0) return true;
    return (s1==0 && onSegment(a,b,c,eps)) ||
           (s2==0 && onSegment(a,b,d,eps)) ||
           (s3==0 && onSegment(c,d,a,eps)) ||
           (s4==0 && onSegment(c,d,b,eps));
}
bool isSimpleNonZeroLoop(const std::vector<SeamVec3>& loop,
                         SeamAxis axis, double tolerance) {
    const std::size_t count=loop.size();
    std::vector<Point2> points;
    points.reserve(count);
    for (const auto& p:loop) points.push_back(project(p,axis));
    double twiceArea=0.0;
    for (std::size_t i=0;i<count;++i) {
        const auto& a=points[i];
        const auto& b=points[(i+1)%count];
        twiceArea += a.x*b.y-b.x*a.y;
    }
    if (!std::isfinite(twiceArea) || std::abs(twiceArea)<=tolerance*tolerance)
        return false;
    for (std::size_t i=0;i<count;++i) {
        const std::size_t iNext=(i+1)%count;
        for (std::size_t j=i+1;j<count;++j) {
            const std::size_t jNext=(j+1)%count;
            if (i==j || iNext==j || jNext==i) continue;
            if (segmentsIntersect(points[i],points[iNext],
                                  points[j],points[jNext],tolerance))
                return false;
        }
    }
    return true;
}
SeamProfileValidation invalid(const char* message) {
    return {false, message};
}
}

SeamProfileValidation HeadBodySeamProfileValidator::validate(
    const HeadBodySeamProfile& profile) {
    if (profile.schemaVersion != 2)
        return invalid("Unsupported seam profile schema version.");
    if (!isSha256(profile.sourceMeshSha256))
        return invalid("Source mesh identity must be a 64-character SHA-256 hex digest.");
    if (profile.sourceVertexCount == 0 || profile.sourceFaceCount == 0)
        return invalid("Source mesh vertex and face counts must be non-zero.");
    if (profile.sourceGroup.empty())
        return invalid("Source OBJ group must be recorded (use an empty group only in a future explicit schema).");
    if (!std::isfinite(profile.coordinate) || !std::isfinite(profile.tolerance) ||
        profile.tolerance <= 0.0)
        return invalid("Seam coordinate must be finite and tolerance must be positive.");
    if (profile.seamLoop.size() < 3)
        return invalid("A seam contour requires at least three ordered points.");
    if (!isSimpleNonZeroLoop(profile.seamLoop, profile.axis, profile.tolerance))
        return invalid("Seam contour must be a simple, non-self-intersecting loop with non-zero area.");

    const double toleranceSquared = profile.tolerance * profile.tolerance;
    for (std::size_t i=0; i<profile.seamLoop.size(); ++i) {
        const auto& p = profile.seamLoop[i];
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
            return invalid("Seam contour contains a non-finite point.");
        if (std::abs(axisValue(p, profile.axis)-profile.coordinate) > profile.tolerance)
            return invalid("A seam contour point lies outside the configured seam plane tolerance.");
        const auto& next = profile.seamLoop[(i+1)%profile.seamLoop.size()];
        if (distanceSquared(p, next) <= toleranceSquared)
            return invalid("Seam contour contains duplicate adjacent points or a repeated closing point.");
    }

    if (profile.reviewStatus == SeamReviewStatus::Approved) {
        if (profile.reviewedBy.empty() || profile.reviewRecord.empty())
            return invalid("An approved seam requires reviewer identity and a non-empty review record.");
    } else if (profile.reviewStatus != SeamReviewStatus::Candidate) {
        return invalid("Unknown seam review status.");
    }
    return {true, {}};
}

SeamProfileValidation HeadBodySeamProfileValidator::validateForSource(
    const HeadBodySeamProfile& profile, const SeamSourceIdentity& source) {
    const auto structural = validate(profile);
    if (!structural.valid) return structural;
    if (!isSha256(source.sha256) || source.vertexCount == 0 || source.faceCount == 0)
        return invalid("Loaded source mesh identity is incomplete or invalid.");
    if (profile.sourceMeshSha256 != source.sha256 ||
        profile.sourceVertexCount != source.vertexCount ||
        profile.sourceFaceCount != source.faceCount ||
        profile.sourceGroup != source.group)
        return invalid("Seam profile does not match the exact loaded source mesh identity.");
    return {true, {}};
}

bool HeadBodySeamProfileFactory::createCandidateFromObj(
    const std::string& exactObjBytes,
    const std::string& requiredGroup,
    SeamAxis axis,
    double coordinate,
    double tolerance,
    bool positiveSideIsHead,
    HeadBodySeamProfile& output,
    std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (requiredGroup.empty())
        return fail("A non-empty OBJ group is required for a seam profile candidate.");

    SeamSourceIdentity identity;
    ObjSourceIdentityOptions identityOptions;
    identityOptions.requiredGroup = requiredGroup;
    if (!ObjSourceIdentityReader::inspect(exactObjBytes, identityOptions, identity, error))
        return false;

    SeamDiagnostic diagnostic;
    if (!HeadBodySeamAnalyzer::analyze(exactObjBytes, requiredGroup, axis,
                                       coordinate, tolerance, diagnostic, error))
        return false;
    if (!diagnostic.isSingleClosedLoop || diagnostic.seamLoop.size() < 3)
        return fail("The selected plane does not produce one unambiguous closed seam contour.");

    HeadBodySeamProfile candidate;
    candidate.schemaVersion = 2;
    candidate.sourceMeshSha256 = identity.sha256;
    candidate.sourceVertexCount = identity.vertexCount;
    candidate.sourceFaceCount = identity.faceCount;
    candidate.sourceGroup = identity.group;
    candidate.axis = axis;
    candidate.coordinate = coordinate;
    candidate.tolerance = tolerance;
    candidate.positiveSideIsHead = positiveSideIsHead;
    candidate.seamLoop = diagnostic.seamLoop;
    candidate.reviewStatus = SeamReviewStatus::Candidate;
    candidate.reviewedBy.clear();
    candidate.reviewRecord.clear();

    const auto validation = HeadBodySeamProfileValidator::validate(candidate);
    if (!validation.valid) return fail(validation.error);
    output = std::move(candidate);
    if (error) error->clear();
    return true;
}

bool HeadBodySeamProfileApplier::clipApprovedProfile(
    const std::vector<GeometricUvTriangle>& sourceTriangles,
    const HeadBodySeamProfile& profile,
    const SeamSourceIdentity& sourceIdentity,
    SeamClipResult& output,
    std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (profile.reviewStatus != SeamReviewStatus::Approved)
        return fail("Candidate seam profiles cannot be used for production clipping.");
    const auto validation = HeadBodySeamProfileValidator::validateForSource(profile, sourceIdentity);
    if (!validation.valid) return fail(validation.error);

    SeamClipConfig config;
    config.axis = profile.axis;
    config.coordinate = profile.coordinate;
    config.tolerance = profile.tolerance;
    config.positiveSideIsHead = profile.positiveSideIsHead;
    if (!HeadBodySeamClipper::clip(sourceTriangles, config, output, error))
        return false;
    if (error) error->clear();
    return true;
}

bool HeadBodySeamProfileApplier::clipApprovedProfileFromObj(
    const std::vector<GeometricUvTriangle>& sourceTriangles,
    const HeadBodySeamProfile& profile,
    const std::string& exactObjBytes,
    const std::string& requiredGroup,
    SeamClipResult& output,
    std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (requiredGroup != profile.sourceGroup)
        return fail("Requested OBJ group does not match the group recorded in the seam profile.");

    SeamSourceIdentity identity;
    ObjSourceIdentityOptions options;
    options.requiredGroup = requiredGroup;
    if (!ObjSourceIdentityReader::inspect(exactObjBytes, options, identity, error))
        return false;
    return clipApprovedProfile(sourceTriangles, profile, identity, output, error);
}

} // namespace makeskin::uv
