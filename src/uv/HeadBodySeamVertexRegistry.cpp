#include "HeadBodySeamVertexRegistry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>
#include <utility>

namespace makeskin::uv {
namespace {

struct QuantizedPoint {
    std::int64_t x=0, y=0, z=0;
    bool operator<(const QuantizedPoint& other) const noexcept {
        return std::tie(x,y,z) < std::tie(other.x,other.y,other.z);
    }
};

struct VertexKey {
    QuantizedPoint position;
    std::int64_t u=0, v=0;
    bool operator<(const VertexKey& other) const noexcept {
        if (position < other.position) return true;
        if (other.position < position) return false;
        return std::tie(u,v) < std::tie(other.u,other.v);
    }
};

double axisValue(const SeamVec3& p, SeamAxis axis) {
    switch (axis) {
        case SeamAxis::X: return p.x;
        case SeamAxis::Y: return p.y;
        case SeamAxis::Z: return p.z;
    }
    return p.y;
}

bool quantize(double value, double tolerance, std::int64_t& out) {
    const double scaled=value/tolerance;
    if (!std::isfinite(scaled) ||
        scaled < static_cast<double>(std::numeric_limits<std::int64_t>::min())+1.0 ||
        scaled > static_cast<double>(std::numeric_limits<std::int64_t>::max())-1.0)
        return false;
    out=static_cast<std::int64_t>(std::llround(scaled));
    return true;
}

bool makePositionKey(const SeamVec3& p,double tolerance,QuantizedPoint& key) {
    return quantize(p.x,tolerance,key.x) &&
           quantize(p.y,tolerance,key.y) &&
           quantize(p.z,tolerance,key.z);
}

bool makeVertexKey(const SeamVec3& p,const UvVec2& uv,double tolerance,VertexKey& key) {
    return makePositionKey(p,tolerance,key.position) &&
           quantize(static_cast<double>(uv.x),tolerance,key.u) &&
           quantize(static_cast<double>(uv.y),tolerance,key.v);
}

bool finite(const SeamVec3& p,const UvVec2& uv) {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
           std::isfinite(uv.x)&&std::isfinite(uv.y);
}

} // namespace

bool HeadBodySeamVertexRegistry::build(const SeamClipResult& clipped,
                                        SeamAxis axis,
                                        double coordinate,
                                        double tolerance,
                                        SeamVertexRegistryResult& output,
                                        std::string* error) {
    const auto fail=[error](const std::string& message) {
        if(error)*error=message;
        return false;
    };
    if(clipped.triangles.empty())
        return fail("No clipped triangles were supplied.");
    if(!std::isfinite(coordinate)||!std::isfinite(tolerance)||tolerance<=0.0)
        return fail("Seam coordinate must be finite and tolerance must be positive.");

    SeamVertexRegistryResult result;
    std::map<VertexKey,std::uint32_t> headLookup,bodyLookup;
    std::map<QuantizedPoint,std::vector<std::uint32_t>> headSeam,bodySeam;

    const auto appendRegion=[&](const ClippedUvTriangle& triangle,
                                IndexedSeamMesh& mesh,
                                std::map<VertexKey,std::uint32_t>& lookup,
                                std::map<QuantizedPoint,std::vector<std::uint32_t>>& seamLookup,
                                std::uint32_t indices[3])->bool {
        for(int corner=0;corner<3;++corner) {
            const SeamVec3& p=triangle.position[corner];
            const UvVec2& uv=triangle.atlasUv[corner];
            if(!finite(p,uv))return false;
            VertexKey key;
            if(!makeVertexKey(p,uv,tolerance,key))return false;
            auto found=lookup.find(key);
            std::uint32_t index=0;
            if(found==lookup.end()) {
                if(mesh.vertices.size()>=std::numeric_limits<std::uint32_t>::max())return false;
                index=static_cast<std::uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back({p,uv,0});
                lookup.emplace(key,index);
            } else {
                index=found->second;
            }
            indices[corner]=index;
        }
        // Only vertices belonging to an actual seam-plane edge participate in
        // the shared registry. A lone tangent contact is not a seam boundary.
        for(int edge=0;edge<3;++edge) {
            const int a=edge;
            const int b=(edge+1)%3;
            const SeamVec3& pa=triangle.position[a];
            const SeamVec3& pb=triangle.position[b];
            if(std::abs(axisValue(pa,axis)-coordinate)>tolerance ||
               std::abs(axisValue(pb,axis)-coordinate)>tolerance)
                continue;
            const int corners[2]={a,b};
            for(int k=0;k<2;++k) {
                const int corner=corners[k];
                QuantizedPoint positionKey;
                if(!makePositionKey(triangle.position[corner],tolerance,positionKey))return false;
                auto& list=seamLookup[positionKey];
                if(std::find(list.begin(),list.end(),indices[corner])==list.end())
                    list.push_back(indices[corner]);
            }
        }
        IndexedSeamTriangle indexed;
        indexed.sourceFaceId=triangle.sourceFaceId;
        for(int i=0;i<3;++i)indexed.indices[i]=indices[i];
        mesh.triangles.push_back(indexed);
        return true;
    };

    for(const auto& triangle:clipped.triangles) {
        std::uint32_t indices[3]{};
        bool ok=false;
        if(triangle.region==SkinRegion::Head)
            ok=appendRegion(triangle,result.head,headLookup,headSeam,indices);
        else if(triangle.region==SkinRegion::Body)
            ok=appendRegion(triangle,result.body,bodyLookup,bodySeam,indices);
        else
            return fail("Clipped triangle has an unknown skin region.");
        if(!ok)return fail("Clipped vertex contains invalid coordinates or exceeds supported index/quantization range.");
    }

    if(headSeam.empty()||bodySeam.empty())
        return fail("Both Head and Body must contain seam-plane vertices.");

    if(headSeam.size()!=bodySeam.size())
        return fail("Head and Body seam vertex position sets have different sizes.");

    std::uint64_t nextId=1;
    for(const auto& item:headSeam) {
        const auto bodyFound=bodySeam.find(item.first);
        if(bodyFound==bodySeam.end())
            return fail("A Head seam vertex has no matching Body seam vertex.");
        SharedSeamVertex shared;
        shared.id=nextId++;
        shared.position=result.head.vertices[item.second.front()].position;
        shared.headVertexIndices=item.second;
        shared.bodyVertexIndices=bodyFound->second;
        for(const auto index:shared.headVertexIndices)
            result.head.vertices[index].sharedSeamVertexId=shared.id;
        for(const auto index:shared.bodyVertexIndices)
            result.body.vertices[index].sharedSeamVertexId=shared.id;
        result.sharedVertices.push_back(std::move(shared));
    }

    output=std::move(result);
    if(error)error->clear();
    return true;
}

} // namespace makeskin::uv
