#include "material/MhMatDocument.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main()
{
    makeskin::MhMatDocument document;
    std::string error;
    const std::string source =
        "# material test\n"
        "\n"
        "name Test Skin\n"
        "diffuseColor 0.8 0.6 0.5\n"
        "normalTexture textures/skin_normal.png\n"
        "futureVendorField keep this entire value\n"
        "// trailing comment";

    require(document.parse(source, &error), "valid MHMAT parses");
    require(document.value("NAME") == "Test Skin", "keys are case-insensitive");
    require(document.value("diffuseColor") == "0.8 0.6 0.5", "multi-token values preserved");
    require(document.value("futureVendorField") == "keep this entire value",
            "unknown keys and values preserved");
    require(document.serialize() == source, "comments, blank lines and ordering round-trip");

    document.setValue("diffuseColor", "0.9 0.7 0.6");
    require(document.value("DIFFUSECOLOR") == "0.9 0.7 0.6", "setValue updates last occurrence");
    document.setValue("roughness", "0.65");
    require(document.value("roughness") == "0.65", "setValue adds new key");
    document.remove("normalTexture");
    require(document.values("normaltexture").empty(), "remove deletes matching key");

    require(makeskin::MhMatDocument::resolveTexturePath(
                "materials/skin.mhmat", "textures/skin.png") ==
            "materials/textures/skin.png",
            "resolves relative texture path");

    require(makeskin::MhMatDocument::resolveTexturePath(
                "materials/skin.mhmat", "../outside.png").empty(),
            "rejects parent-directory texture traversal");
    require(makeskin::MhMatDocument::resolveTexturePath(
                "materials/skin.mhmat", "/outside/secret.png").empty(),
            "rejects absolute texture references");
    require(makeskin::MhMatDocument::resolveTexturePath(
                "materials/skin.mhmat", R"(\\\\server\\share\\secret.png)").empty(),
            "rejects UNC texture references");

    const auto unicodeRoot = std::filesystem::temp_directory_path() /
        std::filesystem::u8path(u8"MakeSkin_日本語_测试");
    std::filesystem::create_directories(unicodeRoot);
    const auto unicodeFile = unicodeRoot / std::filesystem::u8path(u8"皮肤.mhmat");
    {
        std::ofstream output(unicodeFile, std::ios::binary);
        output << "name Unicode Test\\n";
    }
    makeskin::MhMatDocument unicodeDocument;
    require(unicodeDocument.loadFromFile(unicodeFile.u8string(), &error),
            "loads files from non-ASCII paths");
    require(unicodeDocument.value("name") == "Unicode Test",
            "reads content from non-ASCII paths");
    std::filesystem::remove_all(unicodeRoot);

    require(!document.parse("missingValue\n", &error), "malformed line rejected");
    require(!error.empty(), "parse error explains malformed line");

    std::cout << "All MhMatDocument tests passed.\n";
    return 0;
}
