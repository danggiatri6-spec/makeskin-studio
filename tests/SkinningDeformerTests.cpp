#include "material/SkinningDeformer.h"

#include <QCoreApplication>

#include <cmath>
#include <iostream>

namespace {
bool check(bool ok, const char *message) {
    if (!ok) std::cerr << "FAILED: " << message << "\n";
    return ok;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QVector<QVector3D> bind{{0,0,0},{1,0,0},{2,0,0}};
    makeskin::VertexBoneWeights::Groups weights;
    weights["root"].insert(0, 1.0f);
    weights["root"].insert(1, 0.25f);
    weights["arm"].insert(1, 0.75f);
    QHash<QString, QMatrix4x4> matrices;
    QMatrix4x4 root;
    root.translate(0, 2, 0);
    QMatrix4x4 arm;
    arm.translate(0, 0, 4);
    matrices.insert("root", root);
    matrices.insert("arm", arm);

    QVector<QVector3D> output;
    QString error;
    if (!check(makeskin::SkinningDeformer::deform(bind, weights, matrices, &output, &error),
               "weighted vertices deform")) return 1;
    if (!check(output.size() == 3, "output size")) return 1;
    if (!check((output[0] - QVector3D(0,2,0)).length() < 1e-5f, "single-bone full weight")) return 1;
    if (!check((output[1] - QVector3D(1,0.5f,3)).length() < 1e-5f, "multi-bone blend")) return 1;
    if (!check((output[2] - bind[2]).length() < 1e-5f, "unweighted vertex remains unchanged")) return 1;

    auto missing = matrices;
    missing.remove("arm");
    if (!check(!makeskin::SkinningDeformer::deform(bind, weights, missing, &output, &error),
               "missing bone matrix rejected")) return 1;

    weights["root"].insert(2, 0.8f);
    weights["arm"].insert(2, 0.4f);
    if (!check(!makeskin::SkinningDeformer::deform(bind, weights, matrices, &output, &error),
               "overweighted vertex rejected")) return 1;

    std::cout << "SkinningDeformer tests passed\n";
    return 0;
}
