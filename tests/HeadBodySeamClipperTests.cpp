#include "uv/HeadBodySeamClipper.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace makeskin::uv;

int main() {
    GeometricUvTriangle tri;
    tri.sourceFaceId=42;
    tri.position[0]={-1.0,0.0,0.0}; tri.atlasUv[0]={0.0f,0.0f};
    tri.position[1]={ 1.0,0.0,0.0}; tri.atlasUv[1]={1.0f,0.0f};
    tri.position[2]={ 1.0,2.0,0.0}; tri.atlasUv[2]={1.0f,1.0f};
    SeamClipConfig cfg; cfg.axis=SeamAxis::X; cfg.coordinate=0.0; cfg.tolerance=1e-8;
    SeamClipResult result; std::string error;
    assert(HeadBodySeamClipper::clip({tri},cfg,result,&error));
    assert(result.inputTriangleCount==1);
    assert(result.splitSourceTriangleCount==1);
    assert(result.headTriangleCount==2);
    assert(result.bodyTriangleCount==1);
    assert(result.outputTriangleCount==3);
    bool sawInterpolated=false;
    for(const auto& t:result.triangles) {
        assert(t.sourceFaceId==42);
        for(int i=0;i<3;++i) if(std::abs(t.position[i].x)<1e-9) {
            sawInterpolated=true;
            assert(std::abs(t.atlasUv[i].x-0.5f)<1e-6f);
        }
    }
    assert(sawInterpolated);

    // A triangle with an edge exactly on the seam but entirely on the
    // positive side must be emitted once, not duplicated into both regions.
    GeometricUvTriangle touching;
    touching.sourceFaceId=43;
    touching.position[0]={0.0,0.0,0.0}; touching.atlasUv[0]={0.0f,0.0f};
    touching.position[1]={0.0,1.0,0.0}; touching.atlasUv[1]={0.0f,1.0f};
    touching.position[2]={1.0,0.5,0.0}; touching.atlasUv[2]={1.0f,0.5f};
    SeamClipResult touchingResult;
    assert(HeadBodySeamClipper::clip({touching},cfg,touchingResult,&error));
    assert(touchingResult.outputTriangleCount==1);
    assert(touchingResult.headTriangleCount==1);
    assert(touchingResult.bodyTriangleCount==0);

    SeamClipResult invalid;
    assert(!HeadBodySeamClipper::clip({tri},SeamClipConfig{SeamAxis::X,0.0,0.0,true},invalid,&error));
    GeometricUvTriangle coplanar=tri;
    for(auto& p:coplanar.position)p.x=0.0;
    assert(!HeadBodySeamClipper::clip({coplanar},cfg,invalid,&error));
    std::cout<<"HeadBodySeamClipperTests passed\n";
}
