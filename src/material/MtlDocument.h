#pragma once

#include <string>
#include <vector>

namespace makeskin {

struct MtlProperty {
    std::string key;
    std::string value;
};

struct MtlMaterial {
    std::string name;
    std::vector<MtlProperty> properties;

    std::vector<std::string> values(const std::string& key) const;
    std::string value(const std::string& key, const std::string& fallback = {}) const;
};

class MtlDocument {
public:
    bool parse(const std::string& text, std::string* error = nullptr);
    bool loadFromFile(const std::string& path, std::string* error = nullptr);

    const std::vector<MtlMaterial>& materials() const noexcept { return m_materials; }
    const MtlMaterial* material(const std::string& name) const;
    static std::string normalizeKey(const std::string& key);
    static std::string extractTextureReference(const std::string& mapValue,
                                               std::string* error = nullptr);
    static std::string resolveTexturePath(const std::string& materialFile,
                                          const std::string& textureReference);

private:
    std::vector<MtlMaterial> m_materials;
};

} // namespace makeskin
