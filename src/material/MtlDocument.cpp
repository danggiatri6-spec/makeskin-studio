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

namespace {
std::vector<std::string> tokenizeMapValue(const std::string& value, std::string* error)
{
    std::vector<std::string> tokens;
    std::string token;
    char quote = 0;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char ch = value[i];
        if (ch == '\\' && i + 1 < value.size()) {
            const char next = value[i + 1];
            if (std::isspace(static_cast<unsigned char>(next)) ||
                next == '"' || next == '\'' || next == '\\') {
                token.push_back(next);
                ++i;
                continue;
            }
            token.push_back(ch);
            continue;
        }
        if (quote) {
            if (ch == quote) quote = 0;
            else token.push_back(ch);
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (std::isspace(static_cast<unsigned char>(ch))) {
            if (!token.empty()) { tokens.push_back(token); token.clear(); }
            continue;
        }
        token.push_back(ch);
    }
    if (quote) {
        if (error) *error = "Unterminated quote in texture map value.";
        return {};
    }
    if (!token.empty()) tokens.push_back(token);
    return tokens;
}
bool isNumberToken(const std::string& token)
{
    if (token.empty()) return false;
    char* end = nullptr;
    std::strtod(token.c_str(), &end);
    return end != token.c_str() && *end == '\0';
}
int mapOptionArgumentCount(const std::string& option)
{
    if (option == "-blendu" || option == "-blendv" || option == "-boost" ||
        option == "-texres" || option == "-clamp" || option == "-bm" ||
        option == "-imfchan" || option == "-type" || option == "-cc" ||
        option == "-colorspace") return 1;
    if (option == "-mm") return 2;
    if (option == "-o" || option == "-s" || option == "-t") return -3;
    return -1;
}
} // namespace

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

std::string MtlDocument::extractTextureReference(const std::string& mapValue,
                                                   std::string* error)
{
    const auto tokens = tokenizeMapValue(mapValue, error);
    if (tokens.empty()) {
        if (error && error->empty()) *error = "Texture map value is empty.";
        return {};
    }
    std::size_t index = 0;
    while (index < tokens.size() && !tokens[index].empty() && tokens[index][0] == '-') {
        const std::string option = normalizeKey(tokens[index++]);
        const int count = mapOptionArgumentCount(option);
        if (count == -1) {
            if (error) *error = "Unsupported or malformed texture map option: " + option;
            return {};
        }
        if (count == -3) {
            int consumed = 0;
            while (index < tokens.size() && consumed < 3 && isNumberToken(tokens[index])) {
                ++index; ++consumed;
            }
            if (consumed == 0) {
                if (error) *error = "Texture map option " + option + " requires numeric arguments.";
                return {};
            }
        } else {
            if (index + static_cast<std::size_t>(count) > tokens.size()) {
                if (error) *error = "Texture map option " + option + " has too few arguments.";
                return {};
            }
            index += static_cast<std::size_t>(count);
        }
    }
    if (index >= tokens.size()) {
        if (error) *error = "Texture map value does not contain a filename.";
        return {};
    }
    std::string filename = tokens[index++];
    while (index < tokens.size()) filename += " " + tokens[index++];
    if (error) error->clear();
    return filename;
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
