#include "uv/HeadBodyAtlasConverter.hpp"
#include <cstdlib>
#include <iostream>
using namespace makeskin::uv;

#define REQUIRE(condition) do { if (!(condition)) { \
    std::cerr << "Requirement failed at line " << __LINE__ << ": " #condition << "\\n"; \
    return EXIT_FAILURE; \
} } while (false)
int main() {
    const std::string obj =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
        "g head\nf 1/1 2/2 3/3\n"
        "g body\nf 1/1 3/3 4/4\n";
    RgbaImage atlas; atlas.allocate(16,16);
    for(unsigned y=0;y<16;++y) for(unsigned x=0;x<16;++x) {
        const auto i=(static_cast<std::size_t>(y)*16+x)*4;
        atlas.rgba[i]=static_cast<std::uint8_t>(x*16);
        atlas.rgba[i+1]=static_cast<std::uint8_t>(y*16);
        atlas.rgba[i+2]=80; atlas.rgba[i+3]=255;
    }
    std::vector<FaceRegionAssignment> owners={{0,SkinRegion::Head},{1,SkinRegion::Body}};
    HeadBodyConversionConfig config;
    config.exportTextures.headWidth=32; config.exportTextures.headHeight=32;
    config.exportTextures.bodyWidth=32; config.exportTextures.bodyHeight=32;
    config.exportTextures.dilationPixels=1;
    HeadBodyConversionResult result; std::string error;
    REQUIRE(HeadBodyAtlasConverter::convert(obj,atlas,owners,config,result,&error));
    REQUIRE(result.uvPartition.headTriangleCount==1);
    REQUIRE(result.uvPartition.bodyTriangleCount==1);
    REQUIRE(result.textures.headImage.isValid() && result.textures.bodyImage.isValid());

    // The geometry-driven path uses clipped triangle ownership and interpolated atlas UVs.
    // A vertical color gradient makes incorrect source-UV sampling visible in each output.
    SeamClipResult clipped;
    ClippedUvTriangle head;
    head.region = SkinRegion::Head;
    head.atlasUv[0] = {0.10f, 0.60f};
    head.atlasUv[1] = {0.90f, 0.60f};
    head.atlasUv[2] = {0.50f, 0.95f};
    ClippedUvTriangle body;
    body.region = SkinRegion::Body;
    body.atlasUv[0] = {0.10f, 0.05f};
    body.atlasUv[1] = {0.90f, 0.05f};
    body.atlasUv[2] = {0.50f, 0.40f};
    clipped.triangles = {head, body};
    TwoPartExportResult clippedTextures;
    REQUIRE(HeadBodyAtlasConverter::convertClipped(clipped, atlas, config.exportTextures, clippedTextures, &error));
    REQUIRE(clippedTextures.headImage.isValid() && clippedTextures.bodyImage.isValid());
    // Mesh UVs remain in the original atlas coordinate system. Verify each
    // output is painted at its source-UV location, not normalized to a new bbox.
    const std::size_t headSample = (9u * 32u + 16u) * 4u;  // source v ~= 0.71
    const std::size_t bodySample = (22u * 32u + 16u) * 4u; // source v ~= 0.29
    REQUIRE(clippedTextures.headImage.rgba[headSample + 3] > 0);
    REQUIRE(clippedTextures.bodyImage.rgba[bodySample + 3] > 0);
    REQUIRE(clippedTextures.bodyImage.rgba[headSample + 3] == 0);
    REQUIRE(clippedTextures.headImage.rgba[bodySample + 3] == 0);
    REQUIRE(clippedTextures.headImage.rgba[headSample + 1] <
           clippedTextures.bodyImage.rgba[bodySample + 1]);

    owners.pop_back();
    REQUIRE(!HeadBodyAtlasConverter::convert(obj,atlas,owners,config,result,&error));
    REQUIRE(error.find("partition")!=std::string::npos);
    std::cout << "HeadBodyAtlasConverterTests passed\n";
}
