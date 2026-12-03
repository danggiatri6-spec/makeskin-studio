#include "uv/HeadBodySeamAnalyzer.hpp"
#include "uv/HeadBodySeamProfile.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace makeskin::uv;

int main() {
    const char* path = "assets/makehuman/models/makehuman_base_reference.obj";
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "Bundled hm08 OBJ is unavailable at " << path << "\n";
        return 2;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    const std::string obj = buffer.str();
    if (obj.find("# basemesh hm08") == std::string::npos) {
        std::cerr << "The seam scan input is not the expected hm08 asset.\n";
        return 3;
    }

    std::size_t validCandidates = 0;
    SeamDiagnostic best;
    // Diagnostic sweep only; this does not approve a production seam.
    for (int step = 0; step <= 100; ++step) {
        const double y = 5.50 + static_cast<double>(step) * 0.01;
        SeamDiagnostic current;
        std::string error;
        if (!HeadBodySeamAnalyzer::analyze(
                obj, "body", SeamAxis::Y, y, 1e-6, current, &error)) {
            std::cerr << "Candidate scan failed at y=" << y << ": " << error << "\n";
            return 4;
        }
        if (current.isSingleClosedLoop) {
            ++validCandidates;
            best = current;
        }
    }

    std::cout << "hm08 seam scan: closed-loop candidates=" << validCandidates << "\n";
    if (validCandidates == 0) {
        std::cerr << "No single closed-loop candidate found in diagnostic range.\n";
        return 5;
    }
    std::cout << "Last valid candidate y=" << best.coordinate
              << ", segments=" << best.segmentCount
              << ", contour bounds=(" << best.minFirst << "," << best.maxFirst
              << ") x (" << best.minSecond << "," << best.maxSecond << ")\n";
    HeadBodySeamProfile candidate;
    std::string profileError;
    if (!HeadBodySeamProfileFactory::createCandidateFromObj(
            obj, "body", SeamAxis::Y, best.coordinate, 1e-6, true,
            candidate, &profileError)) {
        std::cerr << "Could not create hm08 Candidate profile: " << profileError << "\n";
        return 6;
    }
    if (candidate.reviewStatus != SeamReviewStatus::Candidate ||
        candidate.seamLoop.size() != best.seamLoop.size()) {
        std::cerr << "Generated hm08 profile did not preserve Candidate contour data.\n";
        return 7;
    }
    std::cout << "Generated hm08 Candidate profile: sha256=" << candidate.sourceMeshSha256
              << ", vertices=" << candidate.sourceVertexCount
              << ", body polygons=" << candidate.sourceFaceCount
              << ", ordered contour points=" << candidate.seamLoop.size() << "\n";
    std::cout << "Candidate only: visual/anatomical review is still required.\n";
    return 0;
}
