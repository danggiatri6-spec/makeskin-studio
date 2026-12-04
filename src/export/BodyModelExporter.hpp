#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace makeskin::exporting {

struct ExportSubmesh {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::string materialName = "BodySkin";
};

struct ExportMeshData {
    std::string name = "MakeSkinBody";
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 3>> normals;
    std::vector<std::array<float, 2>> texCoords;
    std::vector<std::uint32_t> indices;
    std::vector<ExportSubmesh> submeshes;

    [[nodiscard]] bool isValid() const noexcept {
        if (positions.empty() || indices.empty() || (indices.size() % 3u) != 0u) {
            return false;
        }
        if (!normals.empty() && normals.size() != positions.size()) {
            return false;
        }
        if (!texCoords.empty() && texCoords.size() != positions.size()) {
            return false;
        }
        return true;
    }
};

/// Exports a body mesh as Wavefront OBJ (+ companion MTL) or binary glTF 2.0 (.glb).
class BodyModelExporter {
public:
    [[nodiscard]] static bool exportObj(
        const std::filesystem::path& objPath,
        const ExportMeshData& mesh,
        std::string* errorOut = nullptr);

    [[nodiscard]] static bool exportGlb(
        const std::filesystem::path& glbPath,
        const ExportMeshData& mesh,
        std::string* errorOut = nullptr);
};

} // namespace makeskin::exporting
