#include "uv/HeadBodySeamAssembler.hpp"

#include <cmath>
#include <iostream>

using namespace makeskin::uv;

#define REQUIRE(condition) do { if (!(condition)) { \
    std::cerr << "Requirement failed at line " << __LINE__ << ": " #condition << '\\n'; \
    return 1; \
} } while (false)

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
    REQUIRE(HeadBodySeamClipper::clip({source},config,clipped,&error));

    SeamVertexRegistryResult registry;
    REQUIRE(HeadBodySeamVertexRegistry::build(
        clipped,config.axis,config.coordinate,config.tolerance,registry,&error));

    AssembledSeamMesh assembled;
    SeamAssemblyReport report;
    REQUIRE(HeadBodySeamAssembler::assemble(
        registry,config.tolerance,assembled,report,&error));
    REQUIRE(report.valid);
    REQUIRE(report.outputTriangles==clipped.outputTriangleCount);
    REQUIRE(report.outputVertices>0);
    REQUIRE(report.seamBoundaryEdgeCount==0);
    REQUIRE(report.seamNonManifoldEdgeCount==0);
    REQUIRE(report.duplicateFaceCount==0);
    REQUIRE(report.degenerateTriangleCount==0);

    // The audit must detect invalid geometry rather than report a clean weld.
    auto broken=registry;
    auto& badTriangle=broken.head.triangles.front();
    badTriangle.indices[1]=badTriangle.indices[0];
    AssembledSeamMesh rejectedOutput;
    SeamAssemblyReport rejectedReport;
    REQUIRE(HeadBodySeamAssembler::assemble(
        broken,config.tolerance,rejectedOutput,rejectedReport,&error));
    REQUIRE(!rejectedReport.valid);
    REQUIRE(rejectedReport.degenerateTriangleCount>0);

    // Bad indices are a hard input error; no partial mesh is published.
    auto badIndex=registry;
    badIndex.body.triangles.front().indices[0]=
        static_cast<std::uint32_t>(badIndex.body.vertices.size()+10);
    AssembledSeamMesh invalidOutput;
    SeamAssemblyReport invalidReport;
    REQUIRE(!HeadBodySeamAssembler::assemble(
        badIndex,config.tolerance,invalidOutput,invalidReport,&error));

    std::cout<<"HeadBodySeamAssemblerTests passed\n";
}
