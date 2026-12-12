#include "uv/HeadBodySeamAnalyzer.hpp"
#define CHECK(condition) do { if (!(condition)) return 1; } while (false)

#include <iostream>
using namespace makeskin::uv;
int main() {
    const std::string obj=
        "v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\n"
        "v -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\n"
        "g body\nf 1 2 6 5\nf 2 3 7 6\nf 3 4 8 7\nf 4 1 5 8\n"
        "g helper-hair\nf 5 6 7\n";
    SeamDiagnostic d; std::string error;
    CHECK(HeadBodySeamAnalyzer::analyze(obj,"body",SeamAxis::Y,0.0,1e-6,d,&error));
    CHECK(d.sourceFaceCount==4);
    CHECK(d.segmentCount==4);
    CHECK(d.isSingleClosedLoop);
    CHECK(d.connectedComponentCount==1);
    CHECK(!HeadBodySeamAnalyzer::analyze(obj,"body",SeamAxis::Y,0.0,0.0,d,&error));
    CHECK(!HeadBodySeamAnalyzer::analyze(obj,"missing",SeamAxis::Y,0.0,1e-6,d,&error));
    std::cout<<"HeadBodySeamAnalyzerTests passed\n";
}
