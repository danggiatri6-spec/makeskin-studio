#include "uv/ObjUvTriangleReader.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace makeskin::uv;

int main() {
    const std::string obj =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
        "vn 0 0 1\n"
        "g helper\nf 1/1 2/2 3/3\n"
        "g body\nf -4/-4/1 -3/-3/1 -2/-2/1 -1/-1/1\n";
    ObjUvReadOptions body; body.requiredGroup = "body";
    std::vector<GeometricUvTriangle> triangles;
    std::string error;
    assert(ObjUvTriangleReader::parseGeometric(obj, body, triangles, &error));
    assert(triangles.size() == 2);
    assert(triangles[0].sourceFaceId == 0 && triangles[1].sourceFaceId == 1);
    assert(triangles[0].position[0].x == 0.0 && triangles[0].position[0].y == 0.0);
    assert(triangles[0].position[1].x == 1.0 && triangles[0].atlasUv[1].x == 1.0f);
    assert(triangles[1].position[2].x == 0.0 && triangles[1].position[2].y == 1.0);
    assert(triangles[1].atlasUv[2].x == 0.0f && triangles[1].atlasUv[2].y == 1.0f);

    // The emitted geometric records are directly accepted by the seam clipper.
    SeamClipConfig seam;
    seam.axis = SeamAxis::Y;
    seam.coordinate = 0.5;
    seam.tolerance = 1e-8;
    SeamClipResult clipped;
    assert(HeadBodySeamClipper::clip(triangles, seam, clipped, &error));
    assert(clipped.inputTriangleCount == 2);
    assert(clipped.splitSourceTriangleCount == 2);
    assert(clipped.headTriangleCount > 0 && clipped.bodyTriangleCount > 0);

    const std::string noUv = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    assert(!ObjUvTriangleReader::parseGeometric(noUv, ObjUvReadOptions{}, triangles, &error));
    const std::string badIndex =
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nf 1/1 2/1 9/1\n";
    assert(!ObjUvTriangleReader::parseGeometric(badIndex, ObjUvReadOptions{}, triangles, &error));

    std::cout << "ObjGeometricTriangleReaderTests passed\n";
}
