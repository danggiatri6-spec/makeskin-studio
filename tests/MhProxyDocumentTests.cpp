#include "material/MhProxyDocument.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
bool check(bool condition, const char *message)
{
    if (!condition) std::cerr << "FAILED: " << message << "\n";
    return condition;
}
}

int main()
{
    const auto root = std::filesystem::temp_directory_path() / "makeskin_proxy_document_test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "materials");
    std::ofstream(root / "body.obj") << "# test mesh\n";
    std::ofstream(root / "materials" / "body.mhmat") << "name test\n";
    const auto proxyPath = root / "female.proxy";
    {
        std::ofstream proxy(proxyPath);
        proxy << "# CC0 test proxy\n"
              << "# author MakeHuman Community\n"
              << "name Female Base Proxy\n"
              << "basemesh hm08\n"
              << "obj_file body\n"
              << "material materials/body.mhmat\n"
              << "x_scale 0 1 2.0\n"
              << "verts 0\n"
              << "vertexboneweights_file shirt.mhw\n"
              << "\n"
              << "0\n"
              << "0 1 2 0.5 0.25 0.25 0.1 0.0 0.0\n"
              << "2\n"
              << "0 1 2 0.5 0.25 0.25\n"
              << "\n"
              << "delete_verts\n"
              << "10 - 12 20\n";
    }

    makeskin::MhProxyDocument document;
    std::string error;
    if (!check(document.loadFromFile(proxyPath.string(), &error), "proxy loads")) return 1;
    if (!check(document.name() == "Female Base Proxy", "name parsed")) return 1;
    if (!check(document.author() == "MakeHuman Community", "comment author parsed")) return 1;
    if (!check(document.baseMesh() == "hm08", "basemesh parsed")) return 1;
    if (!check(document.objFile() == "body", "OBJ reference parsed")) return 1;
    if (!check(document.materialFile() == "materials/body.mhmat", "material parsed inside mapping block")) return 1;
    if (!check(document.vertexBoneWeightsFile() == "shirt.mhw", "custom bone-weight reference parsed inside mapping block")) return 1;
    if (!check(document.vertexMappings().size() == 4, "exact and weighted mappings parsed")) return 1;
    if (!check(document.deletedBaseVertices().size() == 4, "delete_verts range parsed")) return 1;
    if (!check(document.deletedBaseVertices()[0] == 10 &&
               document.deletedBaseVertices()[1] == 11 &&
               document.deletedBaseVertices()[2] == 12 &&
               document.deletedBaseVertices()[3] == 20, "delete_verts values retained")) return 1;

    const auto mesh = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.objFile(), ".obj");
    const auto material = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.materialFile(), ".mhmat");
    if (!check(std::filesystem::exists(mesh), "OBJ reference resolves")) return 1;
    if (!check(std::filesystem::exists(material), "material reference resolves")) return 1;

    const std::vector<makeskin::ProxyVector3> base = {
        {{0.0, 0.0, 0.0}}, {{4.0, 0.0, 0.0}}, {{0.0, 4.0, 0.0}}
    };
    std::vector<makeskin::ProxyVector3> fitted;
    if (!check(document.fitVertices(base, 4, &fitted, &error), "CPU proxy fitting succeeds")) return 1;
    if (!check(fitted.size() == 4, "fitted vertex count")) return 1;
    if (!check(std::abs(fitted[0][0]) < 1e-9, "exact mapping x")) return 1;
    if (!check(std::abs(fitted[1][0] - 1.2) < 1e-9 &&
               std::abs(fitted[1][1] - 1.0) < 1e-9, "weighted mapping and scaled offset")) return 1;
    if (!check(std::abs(fitted[2][1] - 4.0) < 1e-9, "second exact mapping")) return 1;
    if (!check(std::abs(fitted[3][0] - 1.0) < 1e-9 &&
               std::abs(fitted[3][1] - 1.0) < 1e-9, "six-field mapping defaults to zero offset")) return 1;
    if (!check(!document.fitVertices(base, 3, &fitted, &error), "mapping/OBJ count mismatch rejected")) return 1;

    {
        std::ofstream invalid(root / "invalid.proxy");
        invalid << "name missing mesh\n";
    }
    if (!check(!document.loadFromFile((root / "invalid.proxy").string(), &error), "missing OBJ rejected")) return 1;
    if (!check(!error.empty(), "parse failure reports error")) return 1;

    {
        std::ofstream malformed(root / "malformed.proxy");
        malformed << "obj_file body.obj\nverts 0\n0 1 2\n";
    }
    if (!check(!document.loadFromFile((root / "malformed.proxy").string(), &error), "malformed mapping rejected")) return 1;

    {
        std::ofstream shear(root / "shear.proxy");
        shear << "obj_file body.obj\nshear_x 0.1\nverts 0\n0\n";
    }
    if (!check(document.loadFromFile((root / "shear.proxy").string(), &error), "shear proxy metadata parses")) return 1;
    if (!check(!document.fitVertices(base, 1, &fitted, &error), "unsupported shear fitting fails closed")) return 1;

    std::filesystem::remove_all(root);
    std::cout << "MhProxyDocument tests passed\n";
    return 0;
}
