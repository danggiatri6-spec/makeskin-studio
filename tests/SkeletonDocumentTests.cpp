#include "material/SkeletonDocument.h"

#include <QCoreApplication>

#include <cmath>
#include <iostream>

namespace {
bool check(bool ok, const char *message) {
    if (!ok) std::cerr << "FAILED: " << message << "\n";
    return ok;
}
const QByteArray rigJson = R"JSON({
  "version": 110,
  "is_subrig": false,
  "bones": {
    "root": {
      "head": {"strategy":"DEFAULT","default_position":[0,0,0]},
      "tail": {"strategy":"DEFAULT","default_position":[0,1,0]},
      "roll": 0.0, "parent":""
    },
    "child": {
      "head": {"strategy":"DEFAULT","default_position":[0,1,0]},
      "tail": {"strategy":"DEFAULT","default_position":[0,2,0]},
      "roll": 0.0, "parent":"root"
    }
  }
})JSON";
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    makeskin::SkeletonDocument skeleton;
    QString error;
    if (!check(skeleton.loadFromJson(rigJson,&error), "load v110 rig")) return 1;
    if (!check(skeleton.boneCount()==2 && skeleton.contains("child"), "bone index")) return 1;
    QHash<QString,QMatrix4x4> skinning;
    if (!check(skeleton.buildSkinningMatrices({},&skinning,&error), "bind pose matrices")) return 1;
    for (auto it=skinning.cbegin();it!=skinning.cend();++it) {
        if (!check(it.value().isIdentity(), "bind pose produces identity skinning matrix")) return 1;
    }

    QHash<QString,QMatrix4x4> pose;
    QMatrix4x4 rootLocal;
    rootLocal.translate(1,0,0);
    pose.insert("root",rootLocal);
    if (!check(skeleton.buildSkinningMatrices(pose,&skinning,&error), "animated hierarchy matrices")) return 1;
    const QVector3D moved=skinning.value("child").map(QVector3D(0,1,0));
    if (!check((moved-QVector3D(1,1,0)).length()<1e-4f, "child inherits parent transform")) return 1;

    const QByteArray legacy=R"JSON({
      "root": {"head":{"default_position":[0,0,0]},
               "tail":{"default_position":[0,1,0]},"roll":0.0,"parent":""}
    })JSON";
    if (!check(skeleton.loadFromJson(legacy,&error), "legacy top-level rig map")) return 1;

    const QByteArray broken=R"JSON({
      "version":110,"is_subrig":false,"bones":{
        "root":{"head":{"default_position":[0,0,0]},
                "tail":{"default_position":[0,1,0]},"roll":0.0,"parent":"missing"}
      }
    })JSON";
    if (!check(!skeleton.loadFromJson(broken,&error), "missing parent rejected")) return 1;

    const QByteArray cycle=R"JSON({
      "version":110,"is_subrig":false,"bones":{
        "a":{"head":{"default_position":[0,0,0]},"tail":{"default_position":[0,1,0]},"roll":0.0,"parent":"b"},
        "b":{"head":{"default_position":[0,1,0]},"tail":{"default_position":[0,2,0]},"roll":0.0,"parent":"a"}
      }
    })JSON";
    if (!check(!skeleton.loadFromJson(cycle,&error), "hierarchy cycle rejected")) return 1;


    const QByteArray strategies=R"JSON({
      "version":110,"is_subrig":false,"bones":{
        "root":{
          "head":{"strategy":"CUBE","cube_name":"joint-origin",
                  "default_position":[9,9,9],"offset":[0,0,1]},
          "tail":{"strategy":"VERTEX","vertex_index":1,
                  "default_position":[8,8,8],"offset":[0,1,0]},
          "roll":0.0,"parent":""
        },
        "child":{
          "head":{"strategy":"MEAN","vertex_indices":[0,1,2],
                  "default_position":[7,7,7]},
          "tail":{"strategy":"XYZ","vertex_indices":[0,1,2],
                  "default_position":[6,6,6]},
          "roll":0.0,"parent":"root"
        }
      }
    })JSON";
    if (!check(skeleton.loadFromJson(strategies,&error), "load endpoint strategy rig")) return 1;
    const QVector<QVector3D> mesh{{0,0,0},{2,2,2},{2,0,0}};
    QHash<QString,QVector<int>> joints;
    joints.insert("joint-origin",{0,2});
    if (!check(skeleton.resolveAgainstMesh(mesh,joints,2.0f,&error), "resolve endpoint strategies")) return 1;
    const auto &resolved=skeleton.bones();
    if (!check((resolved[skeleton.indexOf("root")].head-QVector3D(1,0,2)).length()<1e-5f,
               "CUBE center plus scaled offset")) return 1;
    if (!check((resolved[skeleton.indexOf("root")].tail-QVector3D(2,4,2)).length()<1e-5f,
               "VERTEX plus scaled offset")) return 1;
    if (!check((resolved[skeleton.indexOf("child")].head-QVector3D(4.0f/3.0f,2.0f/3.0f,2.0f/3.0f)).length()<1e-5f,
               "MEAN endpoint")) return 1;
    if (!check((resolved[skeleton.indexOf("child")].tail-QVector3D(0,2,0)).length()<1e-5f,
               "XYZ endpoint")) return 1;


    const QByteArray fallback=R"JSON({
      "version":110,"is_subrig":false,"bones":{
        "root":{
          "head":{"strategy":"CUBE","cube_name":"not-present",
                  "default_position":[3,4,5],"offset":[9,9,9]},
          "tail":{"strategy":"MEAN","vertex_indices":[],
                  "default_position":[3,5,5],"offset":[9,9,9]},
          "roll":0.0,"parent":""
        }
      }
    })JSON";
    if (!check(skeleton.loadFromJson(fallback,&error), "empty MEAN and missing CUBE parse")) return 1;
    if (!check(skeleton.resolveAgainstMesh(mesh,joints,2.0f,&error), "fallback endpoint resolution")) return 1;
    const auto &fallbackBone=skeleton.bones()[0];
    if (!check((fallbackBone.head-QVector3D(3,4,5)).length()<1e-5f,
               "CUBE default fallback does not apply offset")) return 1;
    if (!check((fallbackBone.tail-QVector3D(3,5,5)).length()<1e-5f,
               "empty MEAN default fallback does not apply offset")) return 1;

    const QByteArray mhskel=R"JSON({"joints":[]})JSON";
    if (!check(!skeleton.loadFromJson(mhskel,&error), "mhskel format not misidentified as MPFB rig")) return 1;

    std::cout << "SkeletonDocument tests passed\n";
    return 0;
}
