#include "uv/ObjUvTriangleReader.hpp"
#include <cassert>
#include <iostream>
using namespace makeskin::uv;
int main() {
    const std::string obj =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
        "g helper-hair\nf 1/1 2/2 3/3\n"
        "g body\nf -4/-4 -3/-3 -2/-2 -1/-1\n";
    std::vector<SourceUvTriangle> tris;
    std::string error;
    ObjUvReadOptions bodyOnly; bodyOnly.requiredGroup = "body";
    assert(ObjUvTriangleReader::parse(obj, bodyOnly, tris, &error));
    assert(tris.size() == 2);
    assert(tris[0].sourceFaceId == 0 && tris[1].sourceFaceId == 1);
    assert(tris[0].atlasUv[0].x == 0.0f && tris[0].atlasUv[0].y == 0.0f);
    assert(tris[1].atlasUv[2].x == 0.0f && tris[1].atlasUv[2].y == 1.0f);
    ObjUvReadOptions all;
    assert(ObjUvTriangleReader::parse(obj, all, tris, &error));
    assert(tris.size() == 3);
    const std::string invalid = "vt 0 0\nf 1/1 2/1 3/8\n";
    assert(!ObjUvTriangleReader::parse(invalid, all, tris, &error));
    std::cout << "ObjUvTriangleReaderTests passed\n";
}
