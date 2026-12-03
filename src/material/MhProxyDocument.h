#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace makeskin {

struct MhProxyVertexMapping {
    bool exactMatch = false;
    int exactVertex = -1;
    std::array<int, 3> baseVertices{{-1, -1, -1}};
    std::array<float, 3> weights{{0.f, 0.f, 0.f}};
    std::array<float, 3> offset{{0.f, 0.f, 0.f}};
};

struct MhProxyScaleReference {
    int minimumVertex = -1;
    int maximumVertex = -1;
    float factor = 1.f;
};

class MhProxyDocument {
public:
    bool loadFromFile(const std::string& path, std::string* error = nullptr);

    const std::string& name() const noexcept { return m_name; }
    const std::string& uuid() const noexcept { return m_uuid; }
    const std::string& objFile() const noexcept { return m_objFile; }
    const std::string& materialFile() const noexcept { return m_materialFile; }
    const std::string& baseMesh() const noexcept { return m_baseMesh; }
    const std::string& author() const noexcept { return m_author; }
    const std::string& license() const noexcept { return m_license; }
    const std::string& description() const noexcept { return m_description; }
    const std::string& vertexBoneWeightsFile() const noexcept { return m_vertexBoneWeightsFile; }
    const std::vector<std::string>& tags() const noexcept { return m_tags; }
    const std::vector<MhProxyVertexMapping>& vertexMappings() const noexcept { return m_vertexMappings; }
    const std::vector<int>& deletedVertices() const noexcept { return m_deletedVertices; }
    const MhProxyScaleReference& xScale() const noexcept { return m_xScale; }
    const MhProxyScaleReference& yScale() const noexcept { return m_yScale; }
    const MhProxyScaleReference& zScale() const noexcept { return m_zScale; }
    int zDepth() const noexcept { return m_zDepth; }
    bool hasFittingData() const noexcept { return !m_vertexMappings.empty(); }

    static std::string resolveReferencePath(const std::string& proxyFile,
                                            const std::string& reference,
                                            const std::string& defaultExtension = {});

private:
    std::string m_name, m_uuid, m_objFile, m_materialFile, m_baseMesh;
    std::string m_author, m_license, m_description, m_vertexBoneWeightsFile;
    std::vector<std::string> m_tags;
    std::vector<MhProxyVertexMapping> m_vertexMappings;
    std::vector<int> m_deletedVertices;
    MhProxyScaleReference m_xScale, m_yScale, m_zScale;
    int m_zDepth = 50;
};

} // namespace makeskin
