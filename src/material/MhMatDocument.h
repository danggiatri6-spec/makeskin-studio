#pragma once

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

    static std::string normalizeKey(const std::string& key);
    static std::string resolveTexturePath(const std::string& materialFile,
                                          const std::string& texturePath);

private:
    std::vector<MhMatEntry> m_entries;
};

} // namespace makeskin
