#include "uv/HeadBodySeamAnalyzer.hpp"
#include <cassert>
#include <iostream>
using namespace makeskin::uv;
int main() {
    const std::string obj=
        "v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\n"
        "v -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\n"
        "g body\nf 1 2 6 5\nf 2 3 7 6\nf 3 4 8 7\nf 4 1 5 8\n"
        "g helper-hair\nf 5 6 7\n";
    SeamDiagnostic d; std::string error;
    assert(HeadBodySeamAnalyzer::analyze(obj,"body",SeamAxis::Y,0.0,1e-6,d,&error));
    assert(d.sourceFaceCount==4);
    assert(d.segmentCount==4);
    assert(d.isSingleClosedLoop);
    assert(d.connectedComponentCount==1);
    assert(!HeadBodySeamAnalyzer::analyze(obj,"body",SeamAxis::Y,0.0,0.0,d,&error));
    assert(!HeadBodySeamAnalyzer::analyze(obj,"missing",SeamAxis::Y,0.0,1e-6,d,&error));
    std::cout<<"HeadBodySeamAnalyzerTests passed\n";
}
