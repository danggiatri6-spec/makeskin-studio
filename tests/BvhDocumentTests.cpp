#include "material/BvhDocument.h"

#include <QCoreApplication>
#include <cmath>
#include <iostream>

namespace {
bool check(bool value, const char *message) {
    if (!value) std::cerr << "FAILED: " << message << "\n";
    return value;
}
const QByteArray sample = R"BVH(HIERARCHY
ROOT Hips
{
 OFFSET 0 0 0
 CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
 JOINT Chest
 {
  OFFSET 0 10 0
  CHANNELS 3 Zrotation Xrotation Yrotation
  End Site
  {
   OFFSET 0 5 0
  }
 }
}
MOTION
Frames: 2
Frame Time: 0.5
0 0 0 0 0 0 0 0 0
2 0 0 90 0 0 0 0 0
)BVH";
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    makeskin::BvhDocument clip;
    QString error;
    if (!check(clip.loadFromData(sample, &error), "parse BVH hierarchy and motion")) return 1;
    if (!check(clip.frameCount() == 2 && clip.joints().size() == 2, "frame and joint counts")) return 1;
    if (!check(std::abs(clip.frameTime() - 0.5) < 1e-8, "frame time")) return 1;\n    if (!check(std::abs(clip.duration() - 1.0) < 1e-8, "duration includes final frame interval")) return 1;

    QHash<QString, QMatrix4x4> pose;
    if (!check(clip.sampleLocalTransforms(0.25, false, &pose, &error), "sample interpolated pose")) return 1;
    if (!check(pose.contains("Hips") && pose.contains("Chest"), "named local transforms")) return 1;
    const QVector3D rootPosition = pose.value("Hips").map(QVector3D());
    if (!check((rootPosition - QVector3D(1, 0, 0)).length() < 1e-4f, "root translation interpolation")) return 1;
    const QVector3D rotated = pose.value("Hips").mapVector(QVector3D(1, 0, 0));
    if (!check((rotated - QVector3D(0.7071068f, 0.7071068f, 0.0f)).length() < 1e-3f, "rotation interpolation")) return 1;

    if (!check(clip.sampleLocalTransforms(1.0, false, &pose, &error), "sample final frame")) return 1;
    if (!check(clip.sampleLocalTransforms(1.0, true, &pose, &error), "loop sample")) return 1;
    const QByteArray broken = sample + "junk";
    if (!check(!clip.loadFromData(broken, &error), "reject trailing tokens")) return 1;
    std::cout << "BvhDocument tests passed\n";
    return 0;
}
