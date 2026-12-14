#include "material/MtlDocument.h"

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
    const std::string source =
        "# OBJ material library\n"
        "newmtl Skin_Body\n"
        "Ka 0.1 0.1 0.1\n"
        "Kd 0.8 0.6 0.5\n"
        "map_Kd textures/body albedo.png\n"
        "map_Bump -bm 0.35 textures/body_normal.png\n"
        "vendorProperty preserve this value\n"
        "\n"
        "newmtl Skin_Head\n"
        "Kd 0.9 0.7 0.6\n"
        "map_Kd textures/head.png\n";

    makeskin::MtlDocument document;
    std::string error;
    require(document.parse(source, &error), "valid MTL parses");
    require(document.materials().size() == 2, "all newmtl blocks are retained");
    const auto* body = document.material("skin_body");
    require(body != nullptr, "material lookup is case-insensitive");
    require(body->value("kd") == "0.8 0.6 0.5", "Kd value retained");
    require(body->value("map_Kd") == "textures/body albedo.png",
            "map options and complete texture reference are preserved as raw value");
    require(body->value("map_Bump") == "-bm 0.35 textures/body_normal.png",
            "normal map options are preserved");
    require(makeskin::MtlDocument::extractTextureReference(body->value("map_Kd")) ==
                "textures/body albedo.png", "unquoted paths with spaces are extracted");
    require(makeskin::MtlDocument::extractTextureReference(body->value("map_Bump")) ==
                "textures/body_normal.png", "bump multiplier is skipped");
    require(makeskin::MtlDocument::extractTextureReference(
                "-clamp on -o 1 0 0 \"textures/head skin.png\"") ==
                "textures/head skin.png", "quoted filenames and transform options parse");
    require(makeskin::MtlDocument::extractTextureReference(
                "-s 1 1 1 -mm 0 1 body.png") == "body.png",
            "multiple map option groups parse");
    require(makeskin::MtlDocument::extractTextureReference(
                R"(textures\skin.png)") == R"(textures\skin.png)",
            "Windows path separators are preserved");
    std::string mapError;
    require(makeskin::MtlDocument::extractTextureReference("-bm", &mapError).empty() &&
                !mapError.empty(), "malformed map options return a diagnostic");
    require(body->value("vendorProperty") == "preserve this value",
            "unknown properties are preserved");
    require(document.material("missing") == nullptr, "unknown material returns null");
    require(makeskin::MtlDocument::resolveTexturePath(
                "models/avatar/materials/avatar.mtl", "textures/skin.png") ==
            "models/avatar/materials/textures/skin.png",
            "relative texture path resolves against MTL directory");

    require(makeskin::MtlDocument::resolveTexturePath(
                "models/avatar/materials/avatar.mtl", "../outside.png").empty(),
            "rejects parent-directory texture traversal");
    require(makeskin::MtlDocument::resolveTexturePath(
                "models/avatar/materials/avatar.mtl", "C:/outside/secret.png").empty(),
            "rejects Windows absolute texture references");
    require(makeskin::MtlDocument::resolveTexturePath(
                "models/avatar/materials/avatar.mtl", R"(\\\\server\\share\\secret.png)").empty(),
            "rejects UNC texture references");

    const auto unicodeRoot = std::filesystem::temp_directory_path() /
        std::filesystem::u8path(u8"MakeSkin_MTL_日本語");
    std::filesystem::create_directories(unicodeRoot);
    const auto unicodeFile = unicodeRoot / std::filesystem::u8path(u8"材质.mtl");
    {
        std::ofstream output(unicodeFile, std::ios::binary);
        output << "newmtl Unicode_Material\\nKd 0.8 0.6 0.5\\n";
    }
    makeskin::MtlDocument unicodeDocument;
    require(unicodeDocument.loadFromFile(unicodeFile.u8string(), &error),
            "loads MTL files from non-ASCII paths");
    require(unicodeDocument.material("unicode_material") != nullptr,
            "parses MTL content from non-ASCII paths");
    std::filesystem::remove_all(unicodeRoot);
    require(!document.parse("Kd 1 1 1\n", &error),
            "property before newmtl is rejected");
    require(!error.empty(), "parse error includes a diagnostic");
    std::cout << "All MtlDocument tests passed.\n";
    return 0;
}
