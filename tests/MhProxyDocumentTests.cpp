#include "material/MhProxyDocument.h"

#include <filesystem>
#include <fstream>
#include <iostream>

int main()
{
    auto check = [](bool ok, const char *message) { if (!ok) std::cerr << "FAILED: " << message << "\\n"; return ok; };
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
    if (!check(document.loadFromFile(proxyPath.string(), &error), "proxy loads")) return 1;
    if (!check(document.name() == "Female Base Proxy", "name parsed")) return 1;
    if (!check(document.author() == "MakeHuman Community", "author parsed")) return 1;
    if (!check(document.license() == "CC0", "license parsed")) return 1;
    if (!check(document.baseMesh() == "alpha_7", "basemesh parsed")) return 1;
    if (!check(document.objFile() == "body", "OBJ reference parsed")) return 1;
    if (!check(document.materialFile() == "materials/body.mhmat", "material reference parsed")) return 1;
    if (!check(document.hasFittingData(), "fitting data detected")) return 1;

    const auto mesh = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.objFile(), ".obj");
    const auto material = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.string(), document.materialFile(), ".mhmat");
    if (!check(std::filesystem::exists(mesh), "OBJ reference resolves")) return 1;
    if (!check(std::filesystem::exists(material), "material reference resolves")) return 1;

    {
        std::ofstream invalid(root / "invalid.proxy");
        invalid << "name missing mesh\n";
    }
    if (!check(!document.loadFromFile((root / "invalid.proxy").string(), &error), "invalid proxy rejected")) return 1;
    if (!check(!error.empty(), "invalid proxy reports error")) return 1;

    std::filesystem::remove_all(root);
    std::cout << "MhProxyDocument tests passed\\n";
    return 0;
}
