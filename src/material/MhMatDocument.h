#pragma once

#include <array>
#include <string>
#include <vector>

namespace makeskin {

struct MhMatEntry {
    std::string key;
    std::string value;
    std::string originalLine;
    bool isComment = false;
    bool isBlank = false;
};

struct MhMatTextureReference {
    std::string key;
    std::string authoredPath;
    std::string resolvedPath;
};

class MhMatDocument {
public:
    bool loadFromFile(const std::string& path, std::string* error = nullptr);
    bool saveToFile(const std::string& path, std::string* error = nullptr) const;
    bool parse(const std::string& text, std::string* error = nullptr);
    std::string serialize() const;

    const std::vector<MhMatEntry>& entries() const noexcept { return m_entries; }
    std::vector<std::string> values(const std::string& key) const;
    std::string value(const std::string& key, const std::string& fallback = {}) const;
    void setValue(const std::string& key, const std::string& value);
    void remove(const std::string& key);

    std::string name() const { return value("name"); }
    std::string description() const { return value("description"); }
    std::string license() const { return value("license"); }
    std::string author() const { return value("author"); }
    std::vector<std::string> tags() const { return values("tag"); }
    bool color3(const std::string& key, std::array<float, 3>* out) const;
    bool scalar(const std::string& key, float* out) const;
    bool boolean(const std::string& key, bool* out) const;
    std::vector<MhMatTextureReference> textureReferences(const std::string& materialFile) const;

    static std::string normalizeKey(const std::string& key);
    static std::string resolveTexturePath(const std::string& materialFile,
                                          const std::string& texturePath);

private:
    std::vector<MhMatEntry> m_entries;
};

} // namespace makeskin
