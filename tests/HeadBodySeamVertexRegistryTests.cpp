#include "uv/HeadBodySeamVertexRegistry.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace makeskin::uv;

int main() {
    GeometricUvTriangle source;
    source.sourceFaceId=101;
    source.position[0]={-1.0,0.0,0.0}; source.atlasUv[0]={0.0f,0.0f};
    source.position[1]={ 1.0,0.0,0.0}; source.atlasUv[1]={1.0f,0.0f};
    source.position[2]={ 1.0,2.0,0.0}; source.atlasUv[2]={1.0f,1.0f};

    SeamClipConfig config;
    config.axis=SeamAxis::X;
    config.coordinate=0.0;
    config.tolerance=1e-8;

    SeamClipResult clipped;
    std::string error;
    assert(HeadBodySeamClipper::clip({source},config,clipped,&error));

    SeamVertexRegistryResult registry;
    assert(HeadBodySeamVertexRegistry::build(
        clipped,config.axis,config.coordinate,config.tolerance,registry,&error));
    assert(registry.head.triangles.size()==2);
    assert(registry.body.triangles.size()==1);
    assert(registry.sharedVertices.size()==2);

    for(const auto& shared:registry.sharedVertices) {
        assert(shared.headVertexIndices.size()==1);
        assert(shared.bodyVertexIndices.size()==1);
        const auto& head=registry.head.vertices[shared.headVertexIndices.front()];
        const auto& body=registry.body.vertices[shared.bodyVertexIndices.front()];
        assert(head.sharedSeamVertexId==shared.id);
        assert(body.sharedSeamVertexId==shared.id);
        assert(std::abs(head.position.x-body.position.x)<=config.tolerance);
        assert(std::abs(head.position.y-body.position.y)<=config.tolerance);
        assert(std::abs(head.position.z-body.position.z)<=config.tolerance);
    }

    // A UV discontinuity may require multiple render vertices at the same
    // geometric seam position. They must still map to the same shared ID.
    auto uvSplit=clipped;
    bool changed=false;
    for(auto& triangle:uvSplit.triangles) {
        if(triangle.region!=SkinRegion::Head)continue;
        for(int corner=0;corner<3;++corner) {
            if(std::abs(triangle.position[corner].x)<=config.tolerance) {
                triangle.atlasUv[corner].x+=0.25f;
                changed=true;
                break;
            }
        }
        if(changed)break;
    }
    assert(changed);
    SeamVertexRegistryResult uvRegistry;
    assert(HeadBodySeamVertexRegistry::build(
        uvSplit,config.axis,config.coordinate,config.tolerance,uvRegistry,&error));
    bool preservedUvSplit=false;
    for(const auto& shared:uvRegistry.sharedVertices) {
        if(shared.headVertexIndices.size()>1)preservedUvSplit=true;
    }
    assert(preservedUvSplit);

    // A displaced Body seam point must not be silently registered as shared.
    auto broken=clipped;
    bool moved=false;
    for(auto& triangle:broken.triangles) {
        if(triangle.region!=SkinRegion::Body)continue;
        for(auto& point:triangle.position) {
            if(std::abs(point.x)<=config.tolerance && std::abs(point.y-1.0)<=config.tolerance) {
                point.y+=0.1;
                moved=true;
                break;
            }
        }
        if(moved)break;
    }
    assert(moved);
    SeamVertexRegistryResult rejected;
    assert(!HeadBodySeamVertexRegistry::build(
        broken,config.axis,config.coordinate,config.tolerance,rejected,&error));

    std::cout<<"HeadBodySeamVertexRegistryTests passed\n";
}
