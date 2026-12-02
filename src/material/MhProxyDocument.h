#pragma once

#include <string>

namespace makeskin {

class MhProxyDocument {
public:
    bool loadFromFile(const std::string& path, std::string* error = nullptr);

    const std::string& name() const noexcept { return m_name; }
    const std::string& objFile() const noexcept { return m_objFile; }
    const std::string& materialFile() const noexcept { return m_materialFile; }
    const std::string& baseMesh() const noexcept { return m_baseMesh; }
    const std::string& author() const noexcept { return m_author; }
    const std::string& license() const noexcept { return m_license; }
    const std::string& description() const noexcept { return m_description; }
    bool hasFittingData() const noexcept { return m_hasFittingData; }

    static std::string resolveReferencePath(const std::string& proxyFile,
                                            const std::string& reference,
                                            const std::string& defaultExtension = {});

private:
    std::string m_name;
    std::string m_objFile;
    std::string m_materialFile;
    std::string m_baseMesh;
    std::string m_author;
    std::string m_license;
    std::string m_description;
    bool m_hasFittingData = false;
};

} // namespace makeskin
