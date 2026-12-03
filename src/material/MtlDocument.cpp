#include "MtlDocument.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <sstream>
#include <utility>

namespace makeskin {
namespace {
std::string trim(const std::string& value)
{
    const auto first = std::find_if_not(value.begin(), value.end(),
        [](unsigned char c) { return std::isspace(c) != 0; });
    if (first == value.end()) return {};
    const auto last = std::find_if_not(value.rbegin(), value.rend(),
        [](unsigned char c) { return std::isspace(c) != 0; }).base();
    return std::string(first, last);
}
}

std::string MtlDocument::normalizeKey(const std::string& key)
{
    std::string result = trim(key);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::vector<std::string> MtlMaterial::values(const std::string& key) const
{
    const auto wanted = MtlDocument::normalizeKey(key);
    std::vector<std::string> result;
    for (const auto& property : properties)
        if (MtlDocument::normalizeKey(property.key) == wanted)
            result.push_back(property.value);
    return result;
}

std::string MtlMaterial::value(const std::string& key, const std::string& fallback) const
{
    const auto found = values(key);
    return found.empty() ? fallback : found.back();
}

bool MtlDocument::parse(const std::string& text, std::string* error)
{
    m_materials.clear();
    std::istringstream input(text);
    std::string line;
    std::size_t lineNumber = 0;
    MtlMaterial* active = nullptr;

    while (std::getline(input, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string cleaned = trim(line);
        if (cleaned.empty() || cleaned[0] == '#') continue;

        const auto split = cleaned.find_first_of(" \t");
        const std::string key = split == std::string::npos
            ? cleaned : cleaned.substr(0, split);
        const std::string value = split == std::string::npos
            ? std::string() : trim(cleaned.substr(split + 1));

        if (normalizeKey(key) == "newmtl") {
            if (value.empty()) {
                if (error) *error = "Line " + std::to_string(lineNumber) +
                    ": newmtl requires a material name.";
                m_materials.clear();
                return false;
            }
            m_materials.push_back({value, {}});
            active = &m_materials.back();
            continue;
        }
        if (!active) {
            if (error) *error = "Line " + std::to_string(lineNumber) +
                ": material property appears before the first newmtl.";
            m_materials.clear();
            return false;
        }
        if (value.empty()) {
            if (error) *error = "Line " + std::to_string(lineNumber) +
                ": empty value for material property '" + key + "'.";
            m_materials.clear();
            return false;
        }
        // Keep the original key and complete value. This deliberately retains
        // vendor extensions and map options that this version does not interpret.
        active->properties.push_back({key, value});
    }

    if (error) error->clear();
    return true;
}

bool MtlDocument::loadFromFile(const std::string& path, std::string* error)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error) *error = "Cannot open MTL file: " + path;
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        if (error) *error = "Failed while reading MTL file: " + path;
        return false;
    }
    return parse(buffer.str(), error);
}

const MtlMaterial* MtlDocument::material(const std::string& name) const
{
    const auto wanted = normalizeKey(name);
    const auto found = std::find_if(m_materials.begin(), m_materials.end(),
        [&](const MtlMaterial& item) { return normalizeKey(item.name) == wanted; });
    return found == m_materials.end() ? nullptr : &*found;
}

std::string MtlDocument::resolveTexturePath(const std::string& materialFile,
                                             const std::string& textureReference)
{
    if (textureReference.empty()) return {};
    std::filesystem::path reference(textureReference);
    if (reference.is_absolute()) return reference.lexically_normal().generic_string();
    return (std::filesystem::path(materialFile).parent_path() / reference)
        .lexically_normal().generic_string();
}

} // namespace makeskin
