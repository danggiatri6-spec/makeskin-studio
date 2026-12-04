#pragma once

#include <filesystem>
#include <string>

#include "uv/TwoPartSkinRemapper.hpp"

namespace makeskin::exporting {

struct SkinExportMetadata {
    std::string skinId = "custom_skin_01";
    std::string displayName = "Custom Skin";
    std::string author = "MakeSkinStudio";
    std::string targetTopology = "makehuman-hm08-v1";
    std::string headTextureFilename = "skin_head_2048.png";
    std::string bodyTextureFilename = "skin_body_2048.png";
};

/// Exports two-part Head/Body skin textures + uvw-skin-override-v1 manifest
/// either as a .skin/ directory or a single-file .skin ZIP archive.
class SkinPackageExporter {
public:
    [[nodiscard]] static std::string buildSkinManifestJson(
        const SkinExportMetadata& meta,
        const std::string& headSha256 = "",
        const std::string& bodySha256 = "");

    [[nodiscard]] static bool exportSkinBundleDirectory(
        const std::filesystem::path& skinDirPath,
        const uv::TwoPartExportResult& textures,
        const SkinExportMetadata& meta,
        std::string* errorOut = nullptr);

    [[nodiscard]] static bool exportSkinArchive(
        const std::filesystem::path& skinArchivePath,
        const uv::TwoPartExportResult& textures,
        const SkinExportMetadata& meta,
        std::string* errorOut = nullptr);
};

} // namespace makeskin::exporting
