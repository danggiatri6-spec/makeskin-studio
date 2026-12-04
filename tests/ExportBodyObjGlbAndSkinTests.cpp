#include "export/BodyModelExporter.hpp"
#include "export/SkinPackageExporter.hpp"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace makeskin::exporting;
using namespace makeskin::uv;

namespace {

std::vector<std::uint8_t> readBytes(const std::filesystem::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    assert(ifs.is_open());
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
}

std::uint32_t readU32LE(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8u) |
           (static_cast<std::uint32_t>(p[2]) << 16u) |
           (static_cast<std::uint32_t>(p[3]) << 24u);
}

} // namespace

int main() {
    const std::filesystem::path tempDir = std::filesystem::temp_directory_path() / "makeskin_export_test";
    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);
    std::filesystem::create_directories(tempDir, ec);

    // 1. Test OBJ + MTL and GLB export with HeadSkin + BodySkin submeshes
    ExportMeshData mesh;
    mesh.name = "UvwBody";
    mesh.positions = {
        {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
        {0.0f, 1.4f, 0.0f}, {1.0f, 1.4f, 0.0f}, {0.0f, 1.8f, 0.0f},
    };
    mesh.normals = {
        {0, 0, 1}, {0, 0, 1}, {0, 0, 1},
        {0, 0, 1}, {0, 0, 1}, {0, 0, 1},
    };
    mesh.texCoords = {
        {0, 0}, {1, 0}, {0, 1},
        {0, 0}, {1, 0}, {0, 1},
    };
    mesh.indices = {0, 1, 2, 3, 4, 5};
    mesh.submeshes = {
        ExportSubmesh{0, 3, "BodySkin"},
        ExportSubmesh{3, 3, "HeadSkin"},
    };

    std::string err;
    const std::filesystem::path objPath = tempDir / "body.obj";
    assert(BodyModelExporter::exportObj(objPath, mesh, &err));
    assert(std::filesystem::exists(objPath));
    assert(std::filesystem::exists(tempDir / "body.mtl"));
    const std::vector<std::uint8_t> objBytes = readBytes(objPath);
    const std::string objStr(objBytes.begin(), objBytes.end());
    assert(objStr.find("usemtl BodySkin") != std::string::npos);
    assert(objStr.find("usemtl HeadSkin") != std::string::npos);

    const std::filesystem::path glbPath = tempDir / "body.glb";
    assert(BodyModelExporter::exportGlb(glbPath, mesh, &err));
    const std::vector<std::uint8_t> glbBytes = readBytes(glbPath);
    assert(glbBytes.size() > 28u);
    assert(readU32LE(glbBytes.data()) == 0x46546C67u); // "glTF"
    assert(readU32LE(glbBytes.data() + 4) == 2u);
    assert(readU32LE(glbBytes.data() + 8) == glbBytes.size());

    // 2. Test .skin directory bundle and single-file .skin ZIP archive
    TwoPartExportResult tex;
    tex.headImage.allocate(8, 8);
    tex.bodyImage.allocate(8, 8);
    std::fill(tex.headImage.rgba.begin(), tex.headImage.rgba.end(), 220u);
    std::fill(tex.bodyImage.rgba.begin(), tex.bodyImage.rgba.end(), 180u);

    SkinExportMetadata meta;
    meta.skinId = "test_skin_01";
    meta.displayName = "Test Skin";
    meta.author = "MakeSkinStudio";

    const std::filesystem::path skinDir = tempDir / "my_skin.skin_dir";
    assert(SkinPackageExporter::exportSkinBundleDirectory(skinDir, tex, meta, &err));
    assert(std::filesystem::exists(skinDir / "skin.json"));
    const std::vector<std::uint8_t> headPng = readBytes(skinDir / meta.headTextureFilename);
    assert(headPng.size() > 8u && headPng[0] == 137u && headPng[1] == 80u && headPng[2] == 78u && headPng[3] == 71u);

    const std::filesystem::path skinZip = tempDir / "my_skin.skin";
    assert(SkinPackageExporter::exportSkinArchive(skinZip, tex, meta, &err));
    const std::vector<std::uint8_t> zipBytes = readBytes(skinZip);
    assert(zipBytes.size() > 30u);
    assert(readU32LE(zipBytes.data()) == 0x04034B50u); // ZIP local file header

    std::filesystem::remove_all(tempDir, ec);
    std::cout << "ExportBodyObjGlbAndSkinTests passed.\n";
    return 0;
}
