#include "MhProxyDocument.h"

#include <algorithm>
#include <cctype>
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
    m_baseMesh.clear();
    m_author.clear();
    m_license.clear();
    m_description.clear();
    m_hasFittingData = false;

    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        const auto cleaned = trim(line);
        if (cleaned.empty() || cleaned[0] == '#') continue;

        std::istringstream row(cleaned);
        std::string key;
        row >> key;
        std::string value;
        std::getline(row, value);
        value = trim(value);

        if (key == "verts" || key == "weights" || key == "delete_verts") {
            m_hasFittingData = true;
            break;
        }
        if (key == "obj_file") m_objFile = value;
        else if (key == "material") m_materialFile = value;
        else if (key == "basemesh") m_baseMesh = value;
        else if (key == "name") m_name = value;
        else if (key == "author") m_author = value;
        else if (key == "license") m_license = value;
        else if (key == "description") m_description = value;
    }

    if (m_objFile.empty()) {
        if (error) *error = "Proxy file has no obj_file entry before fitting data.";
        return false;
    }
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
