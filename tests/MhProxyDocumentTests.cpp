#include "material/MhProxyDocument.h"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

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
    assert(document.loadFromFile(proxyPath.string(), &error));
    assert(document.name() == "Female Base Proxy");
    assert(document.author() == "MakeHuman Community");
    assert(document.baseMesh() == "hm08");
    assert(document.objFile() == "body");
    assert(document.materialFile() == "materials/body.mhmat");
    assert(document.hasFittingData());
    assert(document.vertexMappings().size() == 4);
    assert(document.deletedBaseVertices().size() == 4);
    assert(document.deletedBaseVertices()[0] == 10);
    assert(document.deletedBaseVertices()[1] == 11);
    assert(document.deletedBaseVertices()[2] == 12);
    assert(document.deletedBaseVertices()[3] == 20);

    const auto mesh = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.objFile(), ".obj");
    const auto material = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.materialFile(), ".mhmat");
    assert(std::filesystem::exists(mesh));
    assert(std::filesystem::exists(material));

    const std::vector<makeskin::ProxyVector3> base = {
        {{0.0, 0.0, 0.0}},
        {{4.0, 0.0, 0.0}},
        {{0.0, 4.0, 0.0}}
    };
    std::vector<makeskin::ProxyVector3> fitted;
    assert(document.fitVertices(base, 4, &fitted, &error));
    assert(fitted.size() == 4);
    assert(std::abs(fitted[0][0] - 0.0) < 1e-9);
    assert(std::abs(fitted[1][0] - 1.2) < 1e-9);
    assert(std::abs(fitted[1][1] - 1.0) < 1e-9);
    assert(std::abs(fitted[2][1] - 4.0) < 1e-9);
    assert(std::abs(fitted[3][0] - 1.0) < 1e-9);
    assert(std::abs(fitted[3][1] - 1.0) < 1e-9);

    assert(!document.fitVertices(base, 3, &fitted, &error));
    assert(error.find("mapping count") != std::string::npos);

    {
        std::ofstream invalid(root / "invalid.proxy");
        invalid << "name missing mesh\n";
    }
    assert(!document.loadFromFile((root / "invalid.proxy").string(), &error));
    assert(!error.empty());

    {
        std::ofstream malformed(root / "malformed.proxy");
        malformed << "obj_file body.obj\nverts 0\n0 1 2\n";
    }
    assert(!document.loadFromFile((root / "malformed.proxy").string(), &error));
    assert(error.find("1 or at least 9") != std::string::npos);

    std::filesystem::remove_all(root);
    std::cout << "MhProxyDocument tests passed\n";
    return 0;
}
