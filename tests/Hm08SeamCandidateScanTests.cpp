#include "uv/HeadBodySeamAnalyzer.hpp"
#include "uv/HeadBodySeamProfile.hpp"
#include "uv/HeadBodySeamClipper.hpp"
#include "uv/HeadBodySeamVertexRegistry.hpp"
#include "uv/HeadBodySeamAssembler.hpp"
#include "uv/ObjUvTriangleReader.hpp"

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
    // Exercise the actual hm08 OBJ through the current planar split pipeline.
    // This validates geometry/UV interpolation and reassembly, not anatomical
    // approval of the candidate plane or production-quality watertightness.
    std::vector<GeometricUvTriangle> sourceTriangles;
    ObjUvReadOptions readOptions;
    readOptions.requiredGroup = "body";
    std::string stageError;
    if (!ObjUvTriangleReader::parseGeometric(obj, readOptions, sourceTriangles, &stageError)) {
        std::cerr << "Could not read hm08 geometric UV triangles: " << stageError << "\\n";
        return 8;
    }
    if (sourceTriangles.empty()) {
        std::cerr << "hm08 body group produced no geometric UV triangles.\\n";
        return 9;
    }

    SeamClipConfig clipConfig;
    clipConfig.axis = SeamAxis::Y;
    clipConfig.coordinate = best.coordinate;
    clipConfig.tolerance = 1e-6;
    clipConfig.positiveSideIsHead = true;
    SeamClipResult clipped;
    if (!HeadBodySeamClipper::clip(sourceTriangles, clipConfig, clipped, &stageError)) {
        std::cerr << "hm08 planar split failed: " << stageError << "\\n";
        return 10;
    }
    if (clipped.headTriangleCount == 0 || clipped.bodyTriangleCount == 0 ||
        clipped.splitSourceTriangleCount == 0) {
        std::cerr << "hm08 split did not produce both parts and intersected triangles.\\n";
        return 11;
    }

    SeamVertexRegistryResult registered;
    if (!HeadBodySeamVertexRegistry::build(clipped, SeamAxis::Y, best.coordinate,
                                            1e-6, registered, &stageError)) {
        std::cerr << "hm08 seam vertex registration failed: " << stageError << "\\n";
        return 12;
    }
    AssembledSeamMesh assembled;
    SeamAssemblyReport audit;
    if (!HeadBodySeamAssembler::assemble(registered, 1e-6, assembled, audit, &stageError)) {
        std::cerr << "hm08 reassembly failed: " << stageError << "\\n";
        return 13;
    }
    if (!audit.valid) {
        std::cerr << "hm08 reassembly topology audit failed: " << stageError
                  << " (open=" << audit.seamBoundaryEdgeCount
                  << ", nonmanifold=" << audit.seamNonManifoldEdgeCount
                  << ", duplicate=" << audit.duplicateFaceCount
                  << ", degenerate=" << audit.degenerateTriangleCount << ")\\n";
        return 14;
    }
    if (assembled.triangles.size() != clipped.outputTriangleCount) {
        std::cerr << "hm08 reassembly triangle count does not match clipped parts.\\n";
        return 15;
    }
    std::cout << "hm08 real-mesh split/reassembly passed: source=" << sourceTriangles.size()
              << ", head=" << clipped.headTriangleCount
              << ", body=" << clipped.bodyTriangleCount
              << ", seam vertices=" << registered.sharedVertices.size()
              << ", assembled=" << assembled.triangles.size()
              << ", audit=clean.\\n";
    std::cout << "Candidate remains unapproved; anatomical review and UI integration are still required.\\n";
    return 0;
}
