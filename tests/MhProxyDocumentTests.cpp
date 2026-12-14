#include "material/MhProxyDocument.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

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
              << "name Female Base Proxy\n"
              << "author MakeHuman Community\n"
              << "license CC0\n"
              << "basemesh alpha_7\n"
              << "obj_file body\n"
              << "material materials/body.mhmat\n"
              << "verts\n"
              << "0 0 1.0\n";
    }

    makeskin::MhProxyDocument document;
    std::string error;
    assert(document.loadFromFile(proxyPath.string(), &error));
    assert(document.name() == "Female Base Proxy");
    assert(document.author() == "MakeHuman Community");
    assert(document.license() == "CC0");
    assert(document.baseMesh() == "alpha_7");
    assert(document.objFile() == "body");
    assert(document.materialFile() == "materials/body.mhmat");
    assert(document.hasFittingData());

    const auto mesh = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.objFile(), ".obj");
    const auto material = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.materialFile(), ".mhmat");
    assert(std::filesystem::exists(mesh));
    assert(std::filesystem::exists(material));
    assert(makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), "../outside.obj", ".obj").empty());
    assert(makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), "/outside/secret.obj", ".obj").empty());
    assert(makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), R"(\\\\server\\share\\secret.obj)", ".obj").empty());

    {
        std::ofstream invalid(root / "invalid.proxy");
        invalid << "name missing mesh\n";
    }
    assert(!document.loadFromFile((root / "invalid.proxy").string(), &error));
    assert(!error.empty());

    std::filesystem::remove_all(root);
    std::cout << "MhProxyDocument tests passed\\n";
    return 0;
}
