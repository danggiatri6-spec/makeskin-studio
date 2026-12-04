#include "BodyModelExporter.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace makeskin::exporting {

namespace {

void ensureParentDir(const std::filesystem::path& p) {
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
}

std::vector<ExportSubmesh> normalizedSubmeshes(const ExportMeshData& mesh) {
    if (!mesh.submeshes.empty()) {
        return mesh.submeshes;
    }
    return {ExportSubmesh{0u, static_cast<std::uint32_t>(mesh.indices.size()), "BodySkin"}};
}

void appendU32LE(std::vector<std::uint8_t>& buf, std::uint32_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
}

void appendBytes(std::vector<std::uint8_t>& buf, const void* data, std::size_t size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    buf.insert(buf.end(), p, p + size);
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

} // namespace

bool BodyModelExporter::exportObj(
    const std::filesystem::path& objPath,
    const ExportMeshData& mesh,
    std::string* errorOut) {
    if (!mesh.isValid()) {
        if (errorOut) *errorOut = "Invalid ExportMeshData for OBJ export.";
        return false;
    }
    for (const auto idx : mesh.indices) {
        if (idx >= mesh.positions.size()) {
            if (errorOut) *errorOut = "ExportMeshData contains out-of-range vertex index.";
            return false;
        }
    }

    ensureParentDir(objPath);
    const std::filesystem::path mtlPath = std::filesystem::path(objPath).replace_extension(".mtl");
    const std::vector<ExportSubmesh> subs = normalizedSubmeshes(mesh);

    {
        std::ofstream mtl(mtlPath, std::ios::binary | std::ios::trunc);
        if (!mtl.is_open()) {
            if (errorOut) *errorOut = "Failed to open MTL file for writing.";
            return false;
        }
        std::unordered_map<std::string, bool> written;
        for (const auto& s : subs) {
            const std::string matName = s.materialName.empty() ? "BodySkin" : s.materialName;
            if (written.emplace(matName, true).second) {
                mtl << "newmtl " << matName << "\n"
                    << "Kd 1.0000 1.0000 1.0000\n"
                    << "Ka 0.0000 0.0000 0.0000\n"
                    << "Ks 0.0500 0.0500 0.0500\n"
                    << "d 1.0000\n\n";
            }
        }
    }

    std::ofstream obj(objPath, std::ios::binary | std::ios::trunc);
    if (!obj.is_open()) {
        if (errorOut) *errorOut = "Failed to open OBJ file for writing.";
        return false;
    }

    obj << "# Exported by MakeSkin Studio\n"
        << "mtllib " << mtlPath.filename().string() << "\n"
        << "o " << (mesh.name.empty() ? "MakeSkinBody" : mesh.name) << "\n";

    for (const auto& p : mesh.positions) {
        obj << "v " << p[0] << " " << p[1] << " " << p[2] << "\n";
    }
    const bool hasUv = !mesh.texCoords.empty();
    if (hasUv) {
        for (const auto& uv : mesh.texCoords) {
            obj << "vt " << uv[0] << " " << uv[1] << "\n";
        }
    }
    const bool hasNorm = !mesh.normals.empty();
    if (hasNorm) {
        for (const auto& n : mesh.normals) {
            obj << "vn " << n[0] << " " << n[1] << " " << n[2] << "\n";
        }
    }

    for (const auto& s : subs) {
        if (static_cast<std::size_t>(s.firstIndex) + s.indexCount > mesh.indices.size()) {
            if (errorOut) *errorOut = "Submesh index range exceeds mesh indices.";
            return false;
        }
        const std::string matName = s.materialName.empty() ? "BodySkin" : s.materialName;
        obj << "usemtl " << matName << "\n";
        for (std::uint32_t i = s.firstIndex; i + 2u < s.firstIndex + s.indexCount; i += 3u) {
            obj << "f";
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t vi = mesh.indices[i + static_cast<std::uint32_t>(k)] + 1u;
                obj << " " << vi;
                if (hasUv && hasNorm) {
                    obj << "/" << vi << "/" << vi;
                } else if (hasUv) {
                    obj << "/" << vi;
                } else if (hasNorm) {
                    obj << "//" << vi;
                }
            }
            obj << "\n";
        }
    }

    return obj.good();
}

bool BodyModelExporter::exportGlb(
    const std::filesystem::path& glbPath,
    const ExportMeshData& mesh,
    std::string* errorOut) {
    if (!mesh.isValid()) {
        if (errorOut) *errorOut = "Invalid ExportMeshData for GLB export.";
        return false;
    }
    for (const auto idx : mesh.indices) {
        if (idx >= mesh.positions.size()) {
            if (errorOut) *errorOut = "ExportMeshData contains out-of-range vertex index.";
            return false;
        }
    }

    const std::vector<ExportSubmesh> subs = normalizedSubmeshes(mesh);
    std::vector<std::uint8_t> bin;

    std::array<float, 3> minPos{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()};
    std::array<float, 3> maxPos{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest()};
    for (const auto& p : mesh.positions) {
        for (int c = 0; c < 3; ++c) {
            minPos[c] = std::min(minPos[c], p[c]);
            maxPos[c] = std::max(maxPos[c], p[c]);
        }
    }

    const std::size_t posOffset = bin.size();
    const std::size_t posBytes = mesh.positions.size() * sizeof(float) * 3u;
    appendBytes(bin, mesh.positions.data(), posBytes);

    const bool hasNorm = !mesh.normals.empty();
    std::size_t normOffset = 0;
    std::size_t normBytes = 0;
    if (hasNorm) {
        normOffset = bin.size();
        normBytes = mesh.normals.size() * sizeof(float) * 3u;
        appendBytes(bin, mesh.normals.data(), normBytes);
    }

    const bool hasUv = !mesh.texCoords.empty();
    std::size_t uvOffset = 0;
    std::size_t uvBytes = 0;
    if (hasUv) {
        uvOffset = bin.size();
        uvBytes = mesh.texCoords.size() * sizeof(float) * 2u;
        appendBytes(bin, mesh.texCoords.data(), uvBytes);
    }

    const std::size_t idxOffset = bin.size();
    const std::size_t idxBytes = mesh.indices.size() * sizeof(std::uint32_t);
    for (const auto idx : mesh.indices) {
        appendU32LE(bin, idx);
    }
    while ((bin.size() % 4u) != 0u) {
        bin.push_back(0u);
    }

    std::vector<std::string> matNames;
    std::unordered_map<std::string, std::uint32_t> matIndexByName;
    for (const auto& s : subs) {
        const std::string mName = s.materialName.empty() ? "BodySkin" : s.materialName;
        if (matIndexByName.find(mName) == matIndexByName.end()) {
            matIndexByName[mName] = static_cast<std::uint32_t>(matNames.size());
            matNames.push_back(mName);
        }
    }

    std::ostringstream js;
    js << "{";
    js << "\"asset\":{\"version\":\"2.0\",\"generator\":\"MakeSkinStudio\"},";
    js << "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],";
    js << "\"nodes\":[{\"mesh\":0,\"name\":\"" << escapeJson(mesh.name.empty() ? "MakeSkinBody" : mesh.name) << "\"}],";
    js << "\"buffers\":[{\"byteLength\":" << bin.size() << "}],";

    // bufferViews & accessors
    std::ostringstream bvs;
    std::ostringstream accs;
    std::uint32_t nextIdx = 0;

    // 0: POSITION
    bvs << "{\"buffer\":0,\"byteOffset\":" << posOffset << ",\"byteLength\":" << posBytes << ",\"target\":34962}";
    accs << "{\"bufferView\":" << nextIdx << ",\"componentType\":5126,\"count\":" << mesh.positions.size()
         << ",\"type\":\"VEC3\",\"min\":[" << minPos[0] << "," << minPos[1] << "," << minPos[2] << "]"
         << ",\"max\":[" << maxPos[0] << "," << maxPos[1] << "," << maxPos[2] << "]}";
    const std::uint32_t posAcc = nextIdx++;

    std::uint32_t normAcc = 0;
    if (hasNorm) {
        bvs << ",{\"buffer\":0,\"byteOffset\":" << normOffset << ",\"byteLength\":" << normBytes << ",\"target\":34962}";
        accs << ",{\"bufferView\":" << nextIdx << ",\"componentType\":5126,\"count\":" << mesh.normals.size() << ",\"type\":\"VEC3\"}";
        normAcc = nextIdx++;
    }

    std::uint32_t uvAcc = 0;
    if (hasUv) {
        bvs << ",{\"buffer\":0,\"byteOffset\":" << uvOffset << ",\"byteLength\":" << uvBytes << ",\"target\":34962}";
        accs << ",{\"bufferView\":" << nextIdx << ",\"componentType\":5126,\"count\":" << mesh.texCoords.size() << ",\"type\":\"VEC2\"}";
        uvAcc = nextIdx++;
    }

    const std::uint32_t idxView = nextIdx;
    bvs << ",{\"buffer\":0,\"byteOffset\":" << idxOffset << ",\"byteLength\":" << idxBytes << ",\"target\":34963}";

    std::ostringstream prims;
    for (std::size_t si = 0; si < subs.size(); ++si) {
        const auto& s = subs[si];
        if (static_cast<std::size_t>(s.firstIndex) + s.indexCount > mesh.indices.size()) {
            if (errorOut) *errorOut = "Submesh index range exceeds mesh indices.";
            return false;
        }
        const std::uint32_t subAcc = nextIdx++;
        accs << ",{\"bufferView\":" << idxView << ",\"byteOffset\":" << (static_cast<std::size_t>(s.firstIndex) * 4u)
             << ",\"componentType\":5125,\"count\":" << s.indexCount << ",\"type\":\"SCALAR\"}";

        if (si > 0) prims << ",";
        prims << "{\"attributes\":{\"POSITION\":" << posAcc;
        if (hasNorm) prims << ",\"NORMAL\":" << normAcc;
        if (hasUv) prims << ",\"TEXCOORD_0\":" << uvAcc;
        const std::string mName = s.materialName.empty() ? "BodySkin" : s.materialName;
        prims << "},\"indices\":" << subAcc << ",\"material\":" << matIndexByName[mName] << "}";
    }

    js << "\"bufferViews\":[" << bvs.str() << "],";
    js << "\"accessors\":[" << accs.str() << "],";
    js << "\"materials\":[";
    for (std::size_t mi = 0; mi < matNames.size(); ++mi) {
        if (mi > 0) js << ",";
        js << "{\"name\":\"" << escapeJson(matNames[mi]) << "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1],\"metallicFactor\":0,\"roughnessFactor\":0.8}}";
    }
    js << "],";
    js << "\"meshes\":[{\"name\":\"" << escapeJson(mesh.name.empty() ? "MakeSkinBody" : mesh.name)
       << "\",\"primitives\":[" << prims.str() << "]}]";
    js << "}";

    std::string jsonStr = js.str();
    while ((jsonStr.size() % 4u) != 0u) {
        jsonStr.push_back(' ');
    }

    ensureParentDir(glbPath);
    std::ofstream ofs(glbPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        if (errorOut) *errorOut = "Failed to open GLB file for writing.";
        return false;
    }

    const std::uint32_t totalLen =
        12u + 8u + static_cast<std::uint32_t>(jsonStr.size()) + 8u + static_cast<std::uint32_t>(bin.size());

    std::vector<std::uint8_t> out;
    out.reserve(totalLen);
    appendU32LE(out, 0x46546C67u); // "glTF"
    appendU32LE(out, 2u);
    appendU32LE(out, totalLen);
    appendU32LE(out, static_cast<std::uint32_t>(jsonStr.size()));
    appendU32LE(out, 0x4E4F534Au); // "JSON"
    appendBytes(out, jsonStr.data(), jsonStr.size());
    appendU32LE(out, static_cast<std::uint32_t>(bin.size()));
    appendU32LE(out, 0x004E4942u); // "BIN"
    appendBytes(out, bin.data(), bin.size());

    ofs.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return ofs.good();
}

} // namespace makeskin::exporting
