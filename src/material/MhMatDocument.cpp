#include "MhMatDocument.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace makeskin {
namespace {
std::string trim(const std::string& input)
{
    const auto first = std::find_if_not(input.begin(), input.end(),
        [](unsigned char c) { return std::isspace(c) != 0; });
    if (first == input.end()) return {};
    const auto last = std::find_if_not(input.rbegin(), input.rend(),
        [](unsigned char c) { return std::isspace(c) != 0; }).base();
    return std::string(first, last);
}
bool startsComment(const std::string& line)
{
    const auto s = trim(line);
    return !s.empty() && (s[0] == '#' ||
        (s.size() > 1 && s[0] == '/' && s[1] == '/'));
}
bool parseFloat(const std::string& text, float* out)
{
    if (!out) return false;
    try {
        std::size_t used = 0;
        const float value = std::stof(text, &used);
        if (used != text.size() || !std::isfinite(value)) return false;
        *out = value;
        return true;
    } catch (...) { return false; }
}
std::string lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}\nbool isTextureKey(const std::string& key)
{
    const auto k = MhMatDocument::normalizeKey(key);
    return k.find("texture") != std::string::npos ||
           k.find("map") != std::string::npos && k.find("map") == 0;
}
}

std::string MhMatDocument::normalizeKey(const std::string& key)
{
    std::string result = trim(key);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool MhMatDocument::parse(const std::string& text, std::string* error)
{
    m_entries.clear();
    std::istringstream stream(text);
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(stream, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        MhMatEntry entry;
        entry.originalLine = line;
        const std::string cleaned = trim(line);
        if (cleaned.empty()) {
            entry.isBlank = true;
            m_entries.push_back(std::move(entry));
            continue;
        }
        if (startsComment(cleaned)) {
            entry.isComment = true;
            m_entries.push_back(std::move(entry));
            continue;
        }
        const auto split = cleaned.find_first_of(" \t");
        if (split == std::string::npos) {
            if (error) *error = "Line " + std::to_string(lineNumber) +
                ": expected a key followed by a value.";
            m_entries.clear();
            return false;
        }
        entry.key = cleaned.substr(0, split);
        entry.value = trim(cleaned.substr(split + 1));
        if (entry.value.empty()) {
            if (error) *error = "Line " + std::to_string(lineNumber) +
                ": empty value for key '" + entry.key + "'.";
            m_entries.clear();
            return false;
        }
        m_entries.push_back(std::move(entry));
    }
    if (error) error->clear();
    return true;
}

std::string MhMatDocument::serialize() const
{
    std::ostringstream output;
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        const auto& entry = m_entries[i];
        if (entry.isBlank || entry.isComment) output << entry.originalLine;
        else output << entry.key << ' ' << entry.value;
        if (i + 1 < m_entries.size()) output << '\n';
    }
    return output.str();
}

bool MhMatDocument::loadFromFile(const std::string& path, std::string* error)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error) *error = "Cannot open file: " + path;
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        if (error) *error = "Failed while reading file: " + path;
        return false;
    }
    return parse(buffer.str(), error);
}

bool MhMatDocument::saveToFile(const std::string& path, std::string* error) const
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        if (error) *error = "Cannot write file: " + path;
        return false;
    }
    const auto data = serialize();
    output.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!output) {
        if (error) *error = "Failed while writing file: " + path;
        return false;
    }
    if (error) error->clear();
    return true;
}

std::vector<std::string> MhMatDocument::values(const std::string& key) const
{
    const auto normalized = normalizeKey(key);
    std::vector<std::string> result;
    for (const auto& entry : m_entries)
        if (!entry.isComment && !entry.isBlank && normalizeKey(entry.key) == normalized)
            result.push_back(entry.value);
    return result;
}

std::string MhMatDocument::value(const std::string& key, const std::string& fallback) const
{
    const auto found = values(key);
    return found.empty() ? fallback : found.back();
}

void MhMatDocument::setValue(const std::string& key, const std::string& value)
{
    const auto normalized = normalizeKey(key);
    for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it) {
        if (!it->isComment && !it->isBlank && normalizeKey(it->key) == normalized) {
            it->key = key;
            it->value = value;
            it->originalLine.clear();
            return;
        }
    }
    m_entries.push_back({key, value, {}, false, false});
}

void MhMatDocument::remove(const std::string& key)
{
    const auto normalized = normalizeKey(key);
    m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
        [&](const MhMatEntry& entry) {
            return !entry.isComment && !entry.isBlank && normalizeKey(entry.key) == normalized;
        }), m_entries.end());
}

bool MhMatDocument::color3(const std::string& key, std::array<float, 3>* out) const
{
    if (!out) return false;
    std::istringstream row(value(key));
    std::array<float, 3> parsed{};
    std::string extra;
    if (!(row >> parsed[0] >> parsed[1] >> parsed[2]) || (row >> extra)) return false;
    if (!std::isfinite(parsed[0]) || !std::isfinite(parsed[1]) || !std::isfinite(parsed[2]))
        return false;
    *out = parsed;
    return true;
}

bool MhMatDocument::scalar(const std::string& key, float* out) const
{
    return parseFloat(value(key), out);
}

bool MhMatDocument::boolean(const std::string& key, bool* out) const
{
    if (!out) return false;
    const auto v = normalizeKey(value(key));
    if (v == "true" || v == "t" || v == "1") { *out = true; return true; }
    if (v == "false" || v == "f" || v == "0") { *out = false; return true; }
    return false;
}

std::vector<MhMatTextureReference> MhMatDocument::textureReferences(
    const std::string& materialFile) const
{
    std::vector<MhMatTextureReference> result;
    for (const auto& entry : m_entries) {
        if (entry.isComment || entry.isBlank) continue;
        if (normalizeKey(entry.key) == "shaderparam") {
            std::istringstream shader(entry.value);
            std::string parameter;
            shader >> parameter;
            std::string texturePath;
            std::getline(shader, texturePath);
            texturePath = trim(texturePath);
            if (lower(parameter).find("texture") != std::string::npos && !texturePath.empty())
                result.push_back({entry.key + " " + parameter, texturePath,
                                  resolveTexturePath(materialFile, texturePath)});
            continue;
        }
        if (!isTextureKey(entry.key)) continue;
        result.push_back({entry.key, entry.value,
                          resolveTexturePath(materialFile, entry.value)});
    }
    return result;
}

std::string MhMatDocument::resolveTexturePath(const std::string& materialFile,
                                               const std::string& texturePath)
{
    if (texturePath.empty()) return {};
    const std::filesystem::path texture(texturePath);
    if (texture.is_absolute()) return texture.lexically_normal().generic_string();
    return (std::filesystem::path(materialFile).parent_path() / texture)
        .lexically_normal().generic_string();
}
} // namespace makeskin
