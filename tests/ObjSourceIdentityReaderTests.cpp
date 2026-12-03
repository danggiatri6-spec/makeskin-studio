#include "uv/ObjSourceIdentityReader.hpp"

#include <cassert>
#include <iostream>

using namespace makeskin::uv;

int main() {
    // SHA-256 known vector, plus OBJ count semantics.
    assert(ObjSourceIdentityReader::computeSha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string abc="abc";
    const std::string obj=
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "v 0 0 1\n"
        "g helper\n"
        "f 1 2 3\n"
        "g body\n"
        "f 1 2 3 4\n"
        "f 1 3 4\n";
    SeamSourceIdentity identity;
    std::string error;
    assert(!ObjSourceIdentityReader::inspect(abc, {}, identity, &error));
    assert(ObjSourceIdentityReader::inspect(obj, {}, identity, &error));
    assert(identity.sha256.size()==64);
    assert(identity.vertexCount==4);
    assert(identity.faceCount==3);
    SeamSourceIdentity body;
    assert(ObjSourceIdentityReader::inspect(obj, {"body"}, body, &error));
    assert(body.sha256==identity.sha256);
    assert(body.vertexCount==4);
    assert(body.faceCount==2);
    const std::string altered=obj+"# changed bytes\n";
    SeamSourceIdentity changed;
    assert(ObjSourceIdentityReader::inspect(altered, {"body"}, changed, &error));
    assert(changed.sha256!=body.sha256);
    assert(changed.faceCount==body.faceCount);
    std::cout << "OBJ source identity tests passed\n";
}
