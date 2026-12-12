#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace makeskin {

struct ProxyVertexMapping {
    std::array<std::size_t, 3> baseVertex{{0, 0, 0}};
    std::array<double, 3> weight{{1.0, 0.0, 0.0}};
    std::array<double, 3> offset{{0.0, 0.0, 0.0}};
    bool exact = true;
};

using ProxyVector3 = std::array<double, 3>;

class MhProxyDocument {
public:
    bool loadFromFile(const std::string& path, std::string* error = nullptr);

    const std::string& name() const noexcept { return m_name; }
    const std::string& objFile() const noexcept { return m_objFile; }
    const std::string& materialFile() const noexcept { return m_materialFile; }
    const std::string& vertexBoneWeightsFile() const noexcept { return m_vertexBoneWeightsFile; }
    const std::string& baseMesh() const noexcept { return m_baseMesh; }
    const std::string& author() const noexcept { return m_author; }
    const std::string& license() const noexcept { return m_license; }
    const std::string& description() const noexcept { return m_description; }
    bool hasFittingData() const noexcept { return m_hasFittingData; }
    const std::vector<ProxyVertexMapping>& vertexMappings() const noexcept { return m_vertexMappings; }
    const std::vector<std::size_t>& deletedBaseVertices() const noexcept { return m_deletedBaseVertices; }

    // CPU-only MakeHuman proxy mapping. The caller must supply the exact,
    // already-deformed basemesh vertex array in original vertex order.
    bool fitVertices(const std::vector<ProxyVector3>& baseCoordinates,
                     std::size_t expectedProxyVertexCount,
                     std::vector<ProxyVector3>* fittedCoordinates,
                     std::string* error = nullptr) const;

    static std::string resolveReferencePath(const std::string& proxyFile,
                                            const std::string& reference,
                                            const std::string& defaultExtension = {});

private:
    struct AxisScale {
        bool present = false;
        std::size_t firstVertex = 0;
        std::size_t secondVertex = 0;
        double referenceDistance = 1.0;
    };

    std::string m_name;
    std::string m_objFile;
    std::string m_materialFile;
    std::string m_vertexBoneWeightsFile;
    std::string m_baseMesh;
    std::string m_author;
    std::string m_license;
    std::string m_description;
    std::string m_uuid;
    std::vector<ProxyVertexMapping> m_vertexMappings;
    std::vector<std::size_t> m_deletedBaseVertices;
    std::array<AxisScale, 3> m_axisScales{};
    bool m_hasFittingData = false;
    bool m_hasUnsupportedShear = false;
};

} // namespace makeskin
