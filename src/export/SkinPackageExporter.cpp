#include "SkinPackageExporter.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <vector>

namespace makeskin::exporting {

namespace {

std::uint32_t crc32Update(std::uint32_t crc, const std::uint8_t* data, std::size_t len) noexcept {
    crc = ~crc;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const std::uint32_t mask = -(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

std::uint32_t computeCrc32(const std::uint8_t* data, std::size_t len) noexcept {
    return crc32Update(0u, data, len);
}

std::uint32_t computeAdler32(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint32_t s1 = 1u;
    std::uint32_t s2 = 0u;
    for (std::size_t i = 0; i < len; ++i) {
        s1 = (s1 + data[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    return (s2 << 16u) | s1;
}

void pushU16LE(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
}

void pushU32LE(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
}

void pushU32BE(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
}

void appendPngChunk(
    std::vector<std::uint8_t>& out,
    const char type[4],
    const std::uint8_t* data,
    std::size_t len) {
    pushU32BE(out, static_cast<std::uint32_t>(len));
    const std::size_t typeStart = out.size();
    out.insert(out.end(), type, type + 4);
    if (len > 0 && data) {
        out.insert(out.end(), data, data + len);
    }
    const std::uint32_t crc = computeCrc32(out.data() + typeStart, 4u + len);
    pushU32BE(out, crc);
}

bool encodeRgbaPng(const uv::RgbaImage& img, std::vector<std::uint8_t>& outPng) {
    if (!img.isValid()) {
        return false;
    }

    const std::uint32_t rowBytes = img.width * 4u + 1u;
    std::vector<std::uint8_t> raw(static_cast<std::size_t>(rowBytes) * img.height, 0u);
    for (std::uint32_t y = 0; y < img.height; ++y) {
        const std::size_t dstOff = static_cast<std::size_t>(y) * rowBytes;
        raw[dstOff] = 0u; // Filter type 0 (None)
        const std::size_t srcOff = static_cast<std::size_t>(y) * img.width * 4u;
        std::copy_n(img.rgba.data() + srcOff, static_cast<std::size_t>(img.width) * 4u, raw.data() + dstOff + 1u);
    }

    // Zlib stored blocks (no external zlib dependency)
    std::vector<std::uint8_t> zlib;
    zlib.push_back(0x78u);
    zlib.push_back(0x01u);
    std::size_t pos = 0;
    while (pos < raw.size()) {
        const std::size_t chunkLen = std::min<std::size_t>(65535u, raw.size() - pos);
        const bool isFinal = (pos + chunkLen) >= raw.size();
        zlib.push_back(isFinal ? 0x01u : 0x00u);
        const std::uint16_t len16 = static_cast<std::uint16_t>(chunkLen);
        const std::uint16_t nlen16 = static_cast<std::uint16_t>(~len16);
        pushU16LE(zlib, len16);
        pushU16LE(zlib, nlen16);
        zlib.insert(zlib.end(), raw.data() + pos, raw.data() + pos + chunkLen);
        pos += chunkLen;
    }
    pushU32BE(zlib, computeAdler32(raw.data(), raw.size()));

    outPng.clear();
    const std::uint8_t sig[8] = {137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u};
    outPng.insert(outPng.end(), sig, sig + 8);

    std::vector<std::uint8_t> ihdr;
    pushU32BE(ihdr, img.width);
    pushU32BE(ihdr, img.height);
    ihdr.push_back(8u); // bit depth
    ihdr.push_back(6u); // color type RGBA
    ihdr.push_back(0u); // compression
    ihdr.push_back(0u); // filter
    ihdr.push_back(0u); // interlace
    appendPngChunk(outPng, "IHDR", ihdr.data(), ihdr.size());
    appendPngChunk(outPng, "IDAT", zlib.data(), zlib.size());
    appendPngChunk(outPng, "IEND", nullptr, 0);
    return true;
}

std::string escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

struct ZipEntryInput {
    std::string filename;
    std::vector<std::uint8_t> bytes;
};

bool writeStoredZip(const std::filesystem::path& zipPath, const std::vector<ZipEntryInput>& entries) {
    if (zipPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(zipPath.parent_path(), ec);
    }

    std::vector<std::uint8_t> archive;
    struct CentralRecord {
        std::string name;
        std::uint32_t crc = 0;
        std::uint32_t size = 0;
        std::uint32_t localOffset = 0;
    };
    std::vector<CentralRecord> records;
    records.reserve(entries.size());

    for (const auto& e : entries) {
        CentralRecord rec;
        rec.name = e.filename;
        rec.crc = computeCrc32(e.bytes.data(), e.bytes.size());
        rec.size = static_cast<std::uint32_t>(e.bytes.size());
        rec.localOffset = static_cast<std::uint32_t>(archive.size());

        // Local file header (30 bytes + filename)
        pushU32LE(archive, 0x04034B50u);
        pushU16LE(archive, 20u); // version needed
        pushU16LE(archive, 0u);  // flags
        pushU16LE(archive, 0u);  // compression = Store
        pushU16LE(archive, 0u);  // mod time
        pushU16LE(archive, 0u);  // mod date
        pushU32LE(archive, rec.crc);
        pushU32LE(archive, rec.size);
        pushU32LE(archive, rec.size);
        pushU16LE(archive, static_cast<std::uint16_t>(rec.name.size()));
        pushU16LE(archive, 0u); // extra len
        archive.insert(archive.end(), rec.name.begin(), rec.name.end());
        archive.insert(archive.end(), e.bytes.begin(), e.bytes.end());
        records.push_back(std::move(rec));
    }

    const std::uint32_t cdOffset = static_cast<std::uint32_t>(archive.size());
    for (const auto& rec : records) {
        pushU32LE(archive, 0x02014B50u);
        pushU16LE(archive, 20u); // version made by
        pushU16LE(archive, 20u); // version needed
        pushU16LE(archive, 0u);  // flags
        pushU16LE(archive, 0u);  // store
        pushU16LE(archive, 0u);  // time
        pushU16LE(archive, 0u);  // date
        pushU32LE(archive, rec.crc);
        pushU32LE(archive, rec.size);
        pushU32LE(archive, rec.size);
        pushU16LE(archive, static_cast<std::uint16_t>(rec.name.size()));
        pushU16LE(archive, 0u); // extra
        pushU16LE(archive, 0u); // comment
        pushU16LE(archive, 0u); // disk
        pushU16LE(archive, 0u); // internal attr
        pushU32LE(archive, 0u); // external attr
        pushU32LE(archive, rec.localOffset);
        archive.insert(archive.end(), rec.name.begin(), rec.name.end());
    }
    const std::uint32_t cdSize = static_cast<std::uint32_t>(archive.size()) - cdOffset;

    // End of Central Directory (22 bytes)
    pushU32LE(archive, 0x06054B50u);
    pushU16LE(archive, 0u);
    pushU16LE(archive, 0u);
    pushU16LE(archive, static_cast<std::uint16_t>(records.size()));
    pushU16LE(archive, static_cast<std::uint16_t>(records.size()));
    pushU32LE(archive, cdSize);
    pushU32LE(archive, cdOffset);
    pushU16LE(archive, 0u);

    std::ofstream ofs(zipPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs.write(reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size()));
    return ofs.good();
}

} // namespace

std::string SkinPackageExporter::buildSkinManifestJson(
    const SkinExportMetadata& meta,
    const std::string& headSha256,
    const std::string& bodySha256) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"format\": \"uvw-skin-override-v1\",\n"
        << "  \"layout\": \"two-part\",\n"
        << "  \"skinId\": \"" << escapeJson(meta.skinId) << "\",\n"
        << "  \"displayName\": \"" << escapeJson(meta.displayName) << "\",\n"
        << "  \"author\": \"" << escapeJson(meta.author) << "\",\n"
        << "  \"targetTopology\": \"" << escapeJson(meta.targetTopology) << "\",\n"
        << "  \"zones\": {\n"
        << "    \"HeadSkin\": { \"baseColorUri\": \"" << escapeJson(meta.headTextureFilename)
        << "\", \"sha256\": \"" << escapeJson(headSha256) << "\" },\n"
        << "    \"BodySkin\": { \"baseColorUri\": \"" << escapeJson(meta.bodyTextureFilename)
        << "\", \"sha256\": \"" << escapeJson(bodySha256) << "\" }\n"
        << "  }\n"
        << "}\n";
    return oss.str();
}

bool SkinPackageExporter::exportSkinBundleDirectory(
    const std::filesystem::path& skinDirPath,
    const uv::TwoPartExportResult& textures,
    const SkinExportMetadata& meta,
    std::string* errorOut) {
    std::vector<std::uint8_t> headPng;
    std::vector<std::uint8_t> bodyPng;
    if (!encodeRgbaPng(textures.headImage, headPng) || !encodeRgbaPng(textures.bodyImage, bodyPng)) {
        if (errorOut) *errorOut = "Invalid HeadSkin or BodySkin image for PNG encoding.";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(skinDirPath, ec);
    if (ec) {
        if (errorOut) *errorOut = "Failed to create .skin directory.";
        return false;
    }

    auto writeBytes = [](const std::filesystem::path& p, const std::vector<std::uint8_t>& data) -> bool {
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        return ofs.good();
    };

    if (!writeBytes(skinDirPath / meta.headTextureFilename, headPng) ||
        !writeBytes(skinDirPath / meta.bodyTextureFilename, bodyPng)) {
        if (errorOut) *errorOut = "Failed to write PNG textures into .skin directory.";
        return false;
    }

    const std::string json = buildSkinManifestJson(meta);
    std::ofstream jfs(skinDirPath / "skin.json", std::ios::binary | std::ios::trunc);
    if (!jfs.is_open()) {
        if (errorOut) *errorOut = "Failed to write skin.json into .skin directory.";
        return false;
    }
    jfs.write(json.data(), static_cast<std::streamsize>(json.size()));
    return jfs.good();
}

bool SkinPackageExporter::exportSkinArchive(
    const std::filesystem::path& skinArchivePath,
    const uv::TwoPartExportResult& textures,
    const SkinExportMetadata& meta,
    std::string* errorOut) {
    std::vector<std::uint8_t> headPng;
    std::vector<std::uint8_t> bodyPng;
    if (!encodeRgbaPng(textures.headImage, headPng) || !encodeRgbaPng(textures.bodyImage, bodyPng)) {
        if (errorOut) *errorOut = "Invalid HeadSkin or BodySkin image for .skin archive.";
        return false;
    }

    const std::string jsonStr = buildSkinManifestJson(meta);
    std::vector<std::uint8_t> jsonBytes(jsonStr.begin(), jsonStr.end());

    const std::vector<ZipEntryInput> entries = {
        ZipEntryInput{"skin.json", std::move(jsonBytes)},
        ZipEntryInput{meta.headTextureFilename, std::move(headPng)},
        ZipEntryInput{meta.bodyTextureFilename, std::move(bodyPng)},
    };
    if (!writeStoredZip(skinArchivePath, entries)) {
        if (errorOut) *errorOut = "Failed to write .skin ZIP archive.";
        return false;
    }
    return true;
}

} // namespace makeskin::exporting
