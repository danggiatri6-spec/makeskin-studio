#include "ObjUvTriangleReader.hpp"

#include <cmath>
#include <sstream>
#include <utility>
#include <string>
#include <vector>

namespace makeskin::uv {
namespace {
struct ObjCorner { int position = 0; int uv = 0; };
bool parseInteger(const std::string& text, int& value) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size() && value != 0;
    } catch (...) { return false; }
}
bool resolveIndex(int raw, std::size_t count, std::size_t& resolved) {
    const long long index = raw > 0 ? static_cast<long long>(raw) - 1
                                    : static_cast<long long>(count) + raw;
    if (index < 0 || index >= static_cast<long long>(count)) return false;
    resolved = static_cast<std::size_t>(index);
    return true;
}
bool parseCorner(const std::string& token, ObjCorner& corner) {
    const auto first = token.find('/');
    if (first == std::string::npos) return false;
    const auto second = token.find('/', first + 1);
    const std::string p = token.substr(0, first);
    const std::string t = token.substr(first + 1,
        second == std::string::npos ? std::string::npos : second - first - 1);
    // A v//vn corner has no texture coordinate and is intentionally rejected.
    return parseInteger(p, corner.position) && parseInteger(t, corner.uv);
}
}

bool ObjUvTriangleReader::parse(const std::string& objText,
                                const ObjUvReadOptions& options,
                                std::vector<SourceUvTriangle>& output,
                                std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    std::istringstream input(objText);
    std::vector<UvVec2> uvs;
    std::size_t positionCount = 0;
    std::vector<SourceUvTriangle> result;
    std::string activeGroup, line;
    std::uint64_t triangleId = 0;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream row(line);
        std::string command;
        if (!(row >> command) || command[0] == '#') continue;
        if (command == "v") {
            double x = 0.0, y = 0.0, z = 0.0;
            if (!(row >> x >> y >> z) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
                return fail("Invalid OBJ v at line " + std::to_string(lineNumber));
            ++positionCount;
        } else if (command == "vt") {
            float u = 0.0f, v = 0.0f;
            if (!(row >> u >> v) || !std::isfinite(u) || !std::isfinite(v))
                return fail("Invalid OBJ vt at line " + std::to_string(lineNumber));
            uvs.push_back({u, v});
        } else if (command == "g" || command == "o") {
            std::getline(row, activeGroup);
            const auto first = activeGroup.find_first_not_of(" \t");
            activeGroup = first == std::string::npos ? std::string() : activeGroup.substr(first);
        } else if (command == "f") {
            if (!options.requiredGroup.empty() && activeGroup != options.requiredGroup) continue;
            std::vector<ObjCorner> corners;
            std::string token;
            while (row >> token) {
                if (!token.empty() && token[0] == '#') break;
                ObjCorner corner;
                if (!parseCorner(token, corner))
                    return fail("OBJ face must provide valid position/UV indices at line " + std::to_string(lineNumber));
                corners.push_back(corner);
            }
            if (corners.size() < 3)
                return fail("OBJ face has fewer than three corners at line " + std::to_string(lineNumber));
            std::vector<UvVec2> faceUvs;
            for (const auto& corner : corners) {
                std::size_t pi = 0, ti = 0;
                if (!resolveIndex(corner.position, positionCount, pi))
                    return fail("OBJ face references an out-of-range position at line " + std::to_string(lineNumber));
                if (!resolveIndex(corner.uv, uvs.size(), ti))
                    return fail("OBJ face references an out-of-range UV at line " + std::to_string(lineNumber));
                faceUvs.push_back(uvs[ti]);
            }
            for (std::size_t i = 1; i + 1 < faceUvs.size(); ++i) {
                SourceUvTriangle triangle;
                triangle.sourceFaceId = triangleId++;
                triangle.atlasUv[0] = faceUvs[0];
                triangle.atlasUv[1] = faceUvs[i];
                triangle.atlasUv[2] = faceUvs[i + 1];
                result.push_back(triangle);
            }
        }
    }
    if (result.empty()) return fail("OBJ contains no readable textured faces for the requested group.");
    output = std::move(result);
    if (error) error->clear();
    return true;
}

bool ObjUvTriangleReader::parseGeometric(const std::string& objText,
                                         const ObjUvReadOptions& options,
                                         std::vector<GeometricUvTriangle>& output,
                                         std::string* error) {
    const auto fail = [error](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    std::istringstream input(objText);
    std::vector<SeamVec3> positions;
    std::vector<UvVec2> uvs;
    std::vector<GeometricUvTriangle> result;
    std::string activeGroup, line;
    std::uint64_t triangleId = 0;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream row(line);
        std::string command;
        if (!(row >> command) || command[0] == '#') continue;
        if (command == "v") {
            SeamVec3 p;
            if (!(row >> p.x >> p.y >> p.z) ||
                !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
                return fail("Invalid OBJ v at line " + std::to_string(lineNumber));
            positions.push_back(p);
        } else if (command == "vt") {
            float u = 0.0f, v = 0.0f;
            if (!(row >> u >> v) || !std::isfinite(u) || !std::isfinite(v))
                return fail("Invalid OBJ vt at line " + std::to_string(lineNumber));
            uvs.push_back({u, v});
        } else if (command == "g" || command == "o") {
            std::getline(row, activeGroup);
            const auto first = activeGroup.find_first_not_of(" \t");
            activeGroup = first == std::string::npos ? std::string() : activeGroup.substr(first);
        } else if (command == "f") {
            if (!options.requiredGroup.empty() && activeGroup != options.requiredGroup) continue;
            std::vector<ObjCorner> corners;
            std::string token;
            while (row >> token) {
                if (!token.empty() && token[0] == '#') break;
                ObjCorner corner;
                if (!parseCorner(token, corner))
                    return fail("OBJ face must provide valid position/UV indices at line " + std::to_string(lineNumber));
                corners.push_back(corner);
            }
            if (corners.size() < 3)
                return fail("OBJ face has fewer than three corners at line " + std::to_string(lineNumber));
            std::vector<SeamVec3> facePositions;
            std::vector<UvVec2> faceUvs;
            for (const auto& corner : corners) {
                std::size_t pi = 0, ti = 0;
                if (!resolveIndex(corner.position, positions.size(), pi))
                    return fail("OBJ face references an out-of-range position at line " + std::to_string(lineNumber));
                if (!resolveIndex(corner.uv, uvs.size(), ti))
                    return fail("OBJ face references an out-of-range UV at line " + std::to_string(lineNumber));
                facePositions.push_back(positions[pi]);
                faceUvs.push_back(uvs[ti]);
            }
            for (std::size_t i = 1; i + 1 < corners.size(); ++i) {
                GeometricUvTriangle triangle;
                triangle.sourceFaceId = triangleId++;
                const std::size_t indices[3] = {0, i, i + 1};
                for (int k = 0; k < 3; ++k) {
                    triangle.position[k] = facePositions[indices[k]];
                    triangle.atlasUv[k] = faceUvs[indices[k]];
                }
                result.push_back(triangle);
            }
        }
    }
    if (result.empty()) return fail("OBJ contains no readable textured faces for the requested group.");
    output = std::move(result);
    if (error) error->clear();
    return true;
}
} // namespace makeskin::uv
