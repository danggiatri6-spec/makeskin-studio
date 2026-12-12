#include "MhProxyDocument.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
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

bool parseNumber(const std::string& token, double* value)
{
    try {
        std::size_t consumed = 0;
        const double parsed = std::stod(token, &consumed);
        if (consumed != token.size() || !std::isfinite(parsed)) return false;
        *value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool parseIndex(const std::string& token, std::size_t* value)
{
    if (token.empty() || token[0] == '-') return false;
    try {
        std::size_t consumed = 0;
        const auto parsed = std::stoull(token, &consumed);
        if (consumed != token.size()) return false;
        *value = static_cast<std::size_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> splitWords(const std::string& line)
{
    std::istringstream stream(line);
    std::vector<std::string> words;
    std::string word;
    while (stream >> word) words.push_back(word);
    return words;
}

bool isNumericToken(const std::string& token)
{
    double value = 0.0;
    return parseNumber(token, &value);
}
}

bool MhProxyDocument::loadFromFile(const std::string& path, std::string* error)
{
    std::ifstream input(path);
    if (!input) {
        if (error) *error = "Cannot open proxy file: " + path;
        return false;
    }

    m_name.clear();
    m_objFile.clear();
    m_materialFile.clear();
    m_vertexBoneWeightsFile.clear();
    m_baseMesh.clear();
    m_author.clear();
    m_license.clear();
    m_description.clear();
    m_uuid.clear();
    m_vertexMappings.clear();
    m_deletedBaseVertices.clear();
    m_axisScales = {};
    m_hasFittingData = false;
    m_hasUnsupportedShear = false;

    enum class Section { None, VertexMappings, DeleteVertices, LegacyWeights };
    Section section = Section::None;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        const std::string cleaned = trim(line);

        if (cleaned.empty()) {
            // MakeHuman's text parser deliberately keeps the active data section
            // across blank lines; real proxy files commonly contain whitespace
            // between the header and mapping rows.
            continue;
        }

        if (cleaned[0] == '#') {
            const auto words = splitWords(cleaned);
            if (words.size() >= 3 && words[0] == "#") {
                std::string key = words[1];
                std::transform(key.begin(), key.end(), key.begin(),
                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                const auto firstSpace = cleaned.find(words[1]);
                const std::string value = firstSpace == std::string::npos
                    ? std::string() : trim(cleaned.substr(firstSpace + words[1].size()));
                if (key.find("author") != std::string::npos && m_author.empty())
                    m_author = value;
                else if (key.find("license") != std::string::npos && m_license.empty())
                    m_license = value;
                else if (key.find("description") != std::string::npos && m_description.empty())
                    m_description = value;
            }
            continue;
        }

        const auto words = splitWords(cleaned);
        if (words.empty()) continue;
        const std::string& key = words[0];

        // These metadata keys are legal inside a verts block in real MakeHuman assets.
        if (key == "material" && words.size() >= 2) {
            m_materialFile = words[1];
            continue;
        }
        if (key.rfind("vertexboneweights", 0) == 0 && words.size() >= 2) {
            m_vertexBoneWeightsFile = words[1];
            continue;
        }

        if (section == Section::VertexMappings) {
            if (std::all_of(words.begin(), words.end(), isNumericToken)) {
                if (words.size() != 1 && words.size() != 6 && words.size() != 9) {
                    if (error) *error = "Invalid proxy vertex mapping at line " +
                        std::to_string(lineNumber) + ": expected 1, 6, or 9 numeric fields.";
                    return false;
                }
                ProxyVertexMapping mapping;
                if (words.size() == 1) {
                    if (!parseIndex(words[0], &mapping.baseVertex[0])) {
                        if (error) *error = "Invalid exact-match vertex index at line " +
                            std::to_string(lineNumber) + ".";
                        return false;
                    }
                    mapping.exact = true;
                } else {
                    for (int i = 0; i < 3; ++i) {
                        if (!parseIndex(words[static_cast<std::size_t>(i)],
                                        &mapping.baseVertex[static_cast<std::size_t>(i)])) {
                            if (error) *error = "Invalid basemesh vertex index at line " +
                                std::to_string(lineNumber) + ".";
                            return false;
                        }
                        if (!parseNumber(words[static_cast<std::size_t>(i + 3)],
                                         &mapping.weight[static_cast<std::size_t>(i)])) {
                            if (error) *error = "Invalid proxy interpolation weight at line " +
                                std::to_string(lineNumber) + ".";
                            return false;
                        }
                        if (words.size() == 9 &&
                            !parseNumber(words[static_cast<std::size_t>(i + 6)],
                                         &mapping.offset[static_cast<std::size_t>(i)])) {
                            if (error) *error = "Invalid proxy vertex offset at line " +
                                std::to_string(lineNumber) + ".";
                            return false;
                        }
                    }
                    mapping.exact = false;
                    const double weightSum = mapping.weight[0] + mapping.weight[1] + mapping.weight[2];
                    if (!std::isfinite(weightSum) || std::abs(weightSum) < 1e-12) {
                        if (error) *error = "Proxy interpolation weights sum to zero at line " +
                            std::to_string(lineNumber) + ".";
                        return false;
                    }
                }
                m_vertexMappings.push_back(mapping);
                continue;
            }
            // A recognized directive ends the data block. Reprocess that same
            // line below as a header directive (the upstream parser does this).
            section = Section::None;
        }

        if (section == Section::DeleteVertices) {
            const bool startsNewDirective =
                key == "verts" || key == "weights" || key == "delete_verts" ||
                key == "obj_file" || key == "material" || key == "basemesh" ||
                key == "name" || key == "uuid" || key == "description" ||
                key == "author" || key == "license" || key == "x_scale" ||
                key == "y_scale" || key == "z_scale" || key == "shear_x" ||
                key == "shear_y" || key == "shear_z" || key == "l_shear_x" ||
                key == "l_shear_y" || key == "l_shear_z" || key == "r_shear_x" ||
                key == "r_shear_y" || key == "r_shear_z";
            if (startsNewDirective) {
                section = Section::None;
            } else {
            for (std::size_t i = 0; i < words.size();) {
                std::size_t first = 0;
                if (!parseIndex(words[i], &first)) {
                    if (error) *error = "Malformed delete_verts index at line " +
                        std::to_string(lineNumber) + ".";
                    return false;
                }
                if (i + 1 < words.size() && words[i + 1] == "-") {
                    if (i + 2 >= words.size()) {
                        if (error) *error = "Incomplete delete_verts range at line " +
                            std::to_string(lineNumber) + ".";
                        return false;
                    }
                    std::size_t last = 0;
                    if (!parseIndex(words[i + 2], &last) || last < first ||
                        last - first > 10000000) {
                        if (error) *error = "Invalid or excessively large delete_verts range at line " +
                            std::to_string(lineNumber) + ".";
                        return false;
                    }
                    for (std::size_t v = first; v <= last; ++v)
                        m_deletedBaseVertices.push_back(v);
                    i += 3;
                } else {
                    m_deletedBaseVertices.push_back(first);
                    ++i;
                }
            }
            continue;
            }
        }

        if (section == Section::LegacyWeights) {
            // Legacy bone-weight blocks are retained as a detected capability only.
            if (words.size() >= 2 && isNumericToken(words[0]) && isNumericToken(words[1]))
                continue;
            section = Section::None;
        }

        if (key == "verts") {
            section = Section::VertexMappings;
            m_hasFittingData = true;
        } else if (key == "delete_verts") {
            section = Section::DeleteVertices;
            m_hasFittingData = true;
        } else if (key == "weights") {
            section = Section::LegacyWeights;
            m_hasFittingData = true;
        } else if (key == "obj_file" && words.size() >= 2) {
            m_objFile = words[1];
        } else if (key == "material" && words.size() >= 2) {
            m_materialFile = words[1];
        } else if (key.rfind("vertexboneweights", 0) == 0 && words.size() >= 2) {
            m_vertexBoneWeightsFile = words[1];
        } else if (key == "basemesh" && words.size() >= 2) {
            m_baseMesh = words[1];
        } else if (key == "name" && words.size() >= 2) {
            m_name = cleaned.substr(key.size() + 1);
        } else if (key == "uuid" && words.size() >= 2) {
            m_uuid = words[1];
        } else if (key == "author" && words.size() >= 2 && m_author.empty()) {
            m_author = cleaned.substr(key.size() + 1);
        } else if (key == "license" && words.size() >= 2 && m_license.empty()) {
            m_license = cleaned.substr(key.size() + 1);
        } else if (key == "description" && words.size() >= 2 && m_description.empty()) {
            m_description = cleaned.substr(key.size() + 1);
        } else if ((key == "x_scale" || key == "y_scale" || key == "z_scale") &&
                   words.size() >= 4) {
            const std::size_t axis = key == "x_scale" ? 0u : (key == "y_scale" ? 1u : 2u);
            AxisScale scale;
            if (!parseIndex(words[1], &scale.firstVertex) ||
                !parseIndex(words[2], &scale.secondVertex) ||
                !parseNumber(words[3], &scale.referenceDistance) ||
                std::abs(scale.referenceDistance) < 1e-12) {
                if (error) *error = "Invalid " + key + " directive at line " +
                    std::to_string(lineNumber) + ".";
                return false;
            }
            scale.present = true;
            m_axisScales[axis] = scale;
        } else if (key == "shear_x" || key == "shear_y" || key == "shear_z" ||
                   key == "l_shear_x" || key == "l_shear_y" || key == "l_shear_z" ||
                   key == "r_shear_x" || key == "r_shear_y" || key == "r_shear_z") {
            m_hasUnsupportedShear = true;
        }
    }

    if (m_objFile.empty()) {
        if (error) *error = "Proxy file has no obj_file entry.";
        return false;
    }
    if (error) error->clear();
    return true;
}

bool MhProxyDocument::fitVertices(const std::vector<ProxyVector3>& baseCoordinates,
                                  std::size_t expectedProxyVertexCount,
                                  std::vector<ProxyVector3>* fittedCoordinates,
                                  std::string* error) const
{
    if (!fittedCoordinates) {
        if (error) *error = "Output coordinate buffer is null.";
        return false;
    }
    if (m_vertexMappings.empty()) {
        if (error) *error = "Proxy contains no verts mapping block; it cannot be fitted.";
        return false;
    }
    if (m_vertexMappings.size() != expectedProxyVertexCount) {
        if (error) *error = "Proxy mapping count (" + std::to_string(m_vertexMappings.size()) +
            ") does not match proxy OBJ position count (" +
            std::to_string(expectedProxyVertexCount) + ").";
        return false;
    }
    if (m_hasUnsupportedShear) {
        if (error) *error = "This proxy uses MakeHuman shear directives; shear fitting is not implemented yet.";
        return false;
    }

    ProxyVector3 scale{{1.0, 1.0, 1.0}};
    for (std::size_t axis = 0; axis < m_axisScales.size(); ++axis) {
        const AxisScale& item = m_axisScales[axis];
        if (!item.present) continue;
        if (item.firstVertex >= baseCoordinates.size() ||
            item.secondVertex >= baseCoordinates.size()) {
            if (error) *error = "Proxy scale reference exceeds the loaded basemesh vertex count.";
            return false;
        }
        scale[axis] = std::abs(baseCoordinates[item.firstVertex][axis] -
                               baseCoordinates[item.secondVertex][axis]) /
                      item.referenceDistance;
        if (!std::isfinite(scale[axis]) || scale[axis] <= 0.0) {
            if (error) *error = "Proxy scale produced an invalid axis factor.";
            return false;
        }
    }

    std::vector<ProxyVector3> result;
    result.reserve(m_vertexMappings.size());
    for (std::size_t i = 0; i < m_vertexMappings.size(); ++i) {
        const ProxyVertexMapping& mapping = m_vertexMappings[i];
        ProxyVector3 point{{0.0, 0.0, 0.0}};
        for (std::size_t corner = 0; corner < (mapping.exact ? 1u : 3u); ++corner) {
            const std::size_t baseIndex = mapping.baseVertex[corner];
            if (baseIndex >= baseCoordinates.size()) {
                if (error) *error = "Proxy mapping at vertex " + std::to_string(i) +
                    " references basemesh vertex " + std::to_string(baseIndex) +
                    " outside the loaded basemesh.";
                return false;
            }
            const double weight = mapping.exact ? 1.0 : mapping.weight[corner];
            for (std::size_t axis = 0; axis < 3; ++axis)
                point[axis] += baseCoordinates[baseIndex][axis] * weight;
        }
        if (!mapping.exact) {
            for (std::size_t axis = 0; axis < 3; ++axis)
                point[axis] += mapping.offset[axis] * scale[axis];
        }
        result.push_back(point);
    }

    *fittedCoordinates = std::move(result);
    if (error) error->clear();
    return true;
}

std::string MhProxyDocument::resolveReferencePath(const std::string& proxyFile,
                                                   const std::string& reference,
                                                   const std::string& defaultExtension)
{
    if (reference.empty()) return {};
    std::filesystem::path candidate(reference);
    if (candidate.is_relative())
        candidate = std::filesystem::path(proxyFile).parent_path() / candidate;
    if (!std::filesystem::exists(candidate) && candidate.extension().empty() &&
        !defaultExtension.empty()) {
        auto withExtension = candidate;
        withExtension += defaultExtension;
        if (std::filesystem::exists(withExtension)) candidate = withExtension;
    }
    return candidate.lexically_normal().string();
}

} // namespace makeskin
