#include "HeadBodySeamAssembler.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <iterator>
#include <map>
#include <tuple>
#include <utility>

namespace makeskin::uv {
namespace {

struct PositionKey {
    std::int64_t x=0,y=0,z=0;
    bool operator<(const PositionKey& other) const noexcept {
        return std::tie(x,y,z)<std::tie(other.x,other.y,other.z);
    }
    bool operator==(const PositionKey& other) const noexcept {
        return x==other.x&&y==other.y&&z==other.z;
    }
};

struct RenderKey {
    PositionKey position;
    std::int64_t u=0,v=0;
    bool operator<(const RenderKey& other) const noexcept {
        if(position<other.position)return true;
        if(other.position<position)return false;
        return std::tie(u,v)<std::tie(other.u,other.v);
    }
};

struct EdgeKey {
    PositionKey a,b;
    bool operator<(const EdgeKey& other) const noexcept {
        if(a<other.a)return true;
        if(other.a<a)return false;
        return b<other.b;
    }
};

struct FaceKey {
    PositionKey p[3];
    bool operator<(const FaceKey& other) const noexcept {
        return std::tie(p[0].x,p[0].y,p[0].z,p[1].x,p[1].y,p[1].z,p[2].x,p[2].y,p[2].z) <
               std::tie(other.p[0].x,other.p[0].y,other.p[0].z,other.p[1].x,other.p[1].y,other.p[1].z,other.p[2].x,other.p[2].y,other.p[2].z);
    }
};

bool quantize(double value,double tolerance,std::int64_t& out) {
    const double scaled=value/tolerance;
    if(!std::isfinite(scaled)||
       scaled<static_cast<double>(std::numeric_limits<std::int64_t>::min())+1.0||
       scaled>static_cast<double>(std::numeric_limits<std::int64_t>::max())-1.0)
        return false;
    out=static_cast<std::int64_t>(std::llround(scaled));
    return true;
}

bool positionKey(const SeamVec3& p,double tolerance,PositionKey& key) {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
           quantize(p.x,tolerance,key.x)&&quantize(p.y,tolerance,key.y)&&quantize(p.z,tolerance,key.z);
}

bool renderKey(const IndexedSeamVertex& vertex,double tolerance,RenderKey& key) {
    return positionKey(vertex.position,tolerance,key.position)&&
           std::isfinite(vertex.atlasUv.x)&&std::isfinite(vertex.atlasUv.y)&&
           quantize(vertex.atlasUv.x,tolerance,key.u)&&quantize(vertex.atlasUv.y,tolerance,key.v);
}

EdgeKey edgeKey(PositionKey a,PositionKey b) {
    if(b<a)std::swap(a,b);
    return {a,b};
}

FaceKey faceKey(PositionKey a,PositionKey b,PositionKey c) {
    FaceKey key{{a,b,c}};
    std::sort(std::begin(key.p),std::end(key.p));
    return key;
}

bool samePosition(const PositionKey& a,const PositionKey& b) {
    return a==b;
}

} // namespace

bool HeadBodySeamAssembler::assemble(const SeamVertexRegistryResult& parts,
                                     double tolerance,
                                     AssembledSeamMesh& output,
                                     SeamAssemblyReport& report,
                                     std::string* error) {
    const auto fail=[error](const std::string& message) {
        if(error)*error=message;
        return false;
    };
    if(!std::isfinite(tolerance)||tolerance<=0.0)
        return fail("Assembly tolerance must be finite and positive.");
    if(parts.head.triangles.empty()||parts.body.triangles.empty())
        return fail("Both Head and Body indexed meshes must contain triangles.");
    if(parts.sharedVertices.empty())
        return fail("A shared seam vertex registry is required before assembly.");

    AssembledSeamMesh result;
    SeamAssemblyReport stats;
    stats.inputHeadTriangles=parts.head.triangles.size();
    stats.inputBodyTriangles=parts.body.triangles.size();
    std::map<RenderKey,std::uint32_t> vertexLookup;
    std::map<EdgeKey,std::size_t> edgeUse;
    std::map<FaceKey,std::size_t> faceUse;
    std::map<PositionKey,bool> seamPositions;

    for(const auto& seam:parts.sharedVertices) {
        PositionKey key;
        if(seam.id==0||!positionKey(seam.position,tolerance,key))
            return fail("Shared seam registry contains an invalid ID or position.");
        seamPositions[key]=true;
    }

    const auto append=[&](const IndexedSeamMesh& mesh)->bool {
        for(const auto& triangle:mesh.triangles) {
            IndexedSeamTriangle outputTriangle;
            outputTriangle.sourceFaceId=triangle.sourceFaceId;
            PositionKey geometric[3];
            for(int corner=0;corner<3;++corner) {
                const std::uint32_t sourceIndex=triangle.indices[corner];
                if(sourceIndex>=mesh.vertices.size())return false;
                const auto& vertex=mesh.vertices[sourceIndex];
                RenderKey key;
                if(!renderKey(vertex,tolerance,key))return false;
                auto found=vertexLookup.find(key);
                std::uint32_t index=0;
                if(found==vertexLookup.end()) {
                    if(result.vertices.size()>=std::numeric_limits<std::uint32_t>::max())return false;
                    index=static_cast<std::uint32_t>(result.vertices.size());
                    result.vertices.push_back(vertex);
                    vertexLookup.emplace(key,index);
                } else {
                    index=found->second;
                    if(result.vertices[index].sharedSeamVertexId==0)
                        result.vertices[index].sharedSeamVertexId=vertex.sharedSeamVertexId;
                }
                outputTriangle.indices[corner]=index;
                geometric[corner]=key.position;
            }
            if(geometric[0]==geometric[1]||geometric[1]==geometric[2]||geometric[2]==geometric[0])
                ++stats.degenerateTriangleCount;
            const FaceKey fk=faceKey(geometric[0],geometric[1],geometric[2]);
            if(++faceUse[fk]>1)++stats.duplicateFaceCount;
            for(int edge=0;edge<3;++edge)
                ++edgeUse[edgeKey(geometric[edge],geometric[(edge+1)%3])];
            result.triangles.push_back(outputTriangle);
        }
        return true;
    };

    if(!append(parts.head)||!append(parts.body))
        return fail("Invalid vertex index, non-finite vertex data, or supported index limit exceeded.");

    for(const auto& edge:edgeUse) {
        const bool seamEdge=seamPositions.count(edge.first.a)!=0 &&
                            seamPositions.count(edge.first.b)!=0;
        if(!seamEdge)continue;
        if(edge.second==1)++stats.seamBoundaryEdgeCount;
        else if(edge.second>2)++stats.seamNonManifoldEdgeCount;
    }

    stats.outputVertices=result.vertices.size();
    stats.outputTriangles=result.triangles.size();
    stats.valid=stats.seamBoundaryEdgeCount==0 &&
                stats.seamNonManifoldEdgeCount==0 &&
                stats.duplicateFaceCount==0 &&
                stats.degenerateTriangleCount==0;
    output=std::move(result);
    report=stats;
    if(error) {
        if(stats.valid)error->clear();
        else *error="Assembly completed, but seam topology audit found open/non-manifold seam edges, duplicate faces, or degenerate triangles.";
    }
    return true;
}

} // namespace makeskin::uv
