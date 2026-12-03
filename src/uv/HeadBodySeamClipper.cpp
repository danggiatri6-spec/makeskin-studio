#include "HeadBodySeamClipper.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace makeskin::uv {
namespace {
struct Vertex { SeamVec3 p; UvVec2 uv; };
double component(const SeamVec3& p, SeamAxis axis) {
    switch(axis) {
        case SeamAxis::X: return p.x;
        case SeamAxis::Y: return p.y;
        case SeamAxis::Z: return p.z;
    }
    return p.y;
}
double distance(const Vertex& v,const SeamClipConfig& c) {
    return component(v.p,c.axis)-c.coordinate;
}
Vertex interpolate(const Vertex& a,const Vertex& b,double t) {
    Vertex r;
    r.p={a.p.x+t*(b.p.x-a.p.x),a.p.y+t*(b.p.y-a.p.y),a.p.z+t*(b.p.z-a.p.z)};
    r.uv={static_cast<float>(a.uv.x+t*(b.uv.x-a.uv.x)),
          static_cast<float>(a.uv.y+t*(b.uv.y-a.uv.y))};
    return r;
}
std::vector<Vertex> clipHalf(const std::array<Vertex,3>& tri,
                             const SeamClipConfig& c,bool positive) {
    std::vector<Vertex> out;
    for(std::size_t i=0;i<3;++i) {
        const Vertex& a=tri[i]; const Vertex& b=tri[(i+1)%3];
        double da=distance(a,c),db=distance(b,c);
        if(std::abs(da)<=c.tolerance)da=0.0;
        if(std::abs(db)<=c.tolerance)db=0.0;
        const bool ina=positive?da>=0.0:da<=0.0;
        const bool inb=positive?db>=0.0:db<=0.0;
        if(ina&&inb) out.push_back(b);
        else if(ina&&!inb) {
            const double t=da/(da-db);
            out.push_back(interpolate(a,b,t));
        } else if(!ina&&inb) {
            const double t=da/(da-db);
            out.push_back(interpolate(a,b,t)); out.push_back(b);
        }
    }
    std::vector<Vertex> unique;
    for(const auto& v:out) {
        bool duplicate=false;
        for(const auto& q:unique) {
            const double dx=v.p.x-q.p.x,dy=v.p.y-q.p.y,dz=v.p.z-q.p.z;
            if(dx*dx+dy*dy+dz*dz<=c.tolerance*c.tolerance){duplicate=true;break;}
        }
        if(!duplicate)unique.push_back(v);
    }
    return unique;
}
double areaSquared(const Vertex& a,const Vertex& b,const Vertex& c) {
    const double ux=b.p.x-a.p.x,uy=b.p.y-a.p.y,uz=b.p.z-a.p.z;
    const double vx=c.p.x-a.p.x,vy=c.p.y-a.p.y,vz=c.p.z-a.p.z;
    const double nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
    return nx*nx+ny*ny+nz*nz;
}
}
bool HeadBodySeamClipper::clip(const std::vector<GeometricUvTriangle>& source,
                               const SeamClipConfig& config,
                               SeamClipResult& output,
                               std::string* error) {
    const auto fail=[error](const std::string& m){if(error)*error=m;return false;};
    if(source.empty())return fail("No source triangles were supplied.");
    if(!std::isfinite(config.coordinate)||!std::isfinite(config.tolerance)||config.tolerance<=0.0)
        return fail("Seam coordinate must be finite and tolerance must be positive.");
    SeamClipResult result; result.inputTriangleCount=source.size();
    for(const auto& input:source) {
        std::array<Vertex,3> tri;
        bool allOnPlane=true;
        for(int i=0;i<3;++i) {
            const auto& p=input.position[i]; const auto& uv=input.atlasUv[i];
            if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||
               !std::isfinite(uv.x)||!std::isfinite(uv.y))
                return fail("Source triangle contains non-finite position or UV values.");
            tri[i]={p,uv};
            if(std::abs(distance(tri[i],config))>config.tolerance)allOnPlane=false;
        }
        if(allOnPlane)return fail("A source triangle lies entirely on the seam plane; ownership is ambiguous.");
        const double d0=distance(tri[0],config),d1=distance(tri[1],config),d2=distance(tri[2],config);
        const bool hasPositive=d0>config.tolerance||d1>config.tolerance||d2>config.tolerance;
        const bool hasNegative=d0< -config.tolerance||d1< -config.tolerance||d2< -config.tolerance;
        if(hasPositive&&hasNegative)++result.splitSourceTriangleCount;
        std::vector<bool> sides;
        if(hasPositive&&hasNegative) sides={false,true};
        else sides={hasPositive};
        for(const bool positive:sides) {
            auto polygon=clipHalf(tri,config,positive);
            if(polygon.size()<3)continue;
            const SkinRegion region=(positive==config.positiveSideIsHead)?SkinRegion::Head:SkinRegion::Body;
            for(std::size_t i=1;i+1<polygon.size();++i) {
                if(areaSquared(polygon[0],polygon[i],polygon[i+1])<=config.tolerance*config.tolerance*
                    config.tolerance*config.tolerance)continue;
                ClippedUvTriangle out; out.sourceFaceId=input.sourceFaceId; out.region=region;
                const Vertex verts[3]={polygon[0],polygon[i],polygon[i+1]};
                for(int k=0;k<3;++k){out.position[k]=verts[k].p;out.atlasUv[k]=verts[k].uv;}
                result.triangles.push_back(out);
                if(region==SkinRegion::Head)++result.headTriangleCount;else ++result.bodyTriangleCount;
            }
        }
    }
    if(result.triangles.empty())return fail("Clipping produced no non-degenerate triangles.");
    result.outputTriangleCount=result.triangles.size();
    output=std::move(result);
    if(error)error->clear();
    return true;
}
} // namespace makeskin::uv
