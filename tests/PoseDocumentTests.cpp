#include "material/PoseDocument.h"

#include <QCoreApplication>

#include <cmath>
#include <iostream>

namespace {
bool check(bool ok,const char *message) {
    if(!ok) std::cerr<<"FAILED: "<<message<<"\n";
    return ok;
}
const QByteArray rig=R"JSON({
  "version":110,"is_subrig":false,"bones":{
    "root":{
      "head":{"strategy":"DEFAULT","default_position":[0,0,0]},
      "tail":{"strategy":"DEFAULT","default_position":[0,1,0]},
      "roll":0.0,"parent":""
    }
  }
})JSON";
}

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    makeskin::SkeletonDocument skeleton;
    QString error;
    if(!check(skeleton.loadFromJson(rig,&error),"load rig"))return 1;

    const QByteArray poseJson=R"JSON({
      "skeleton_type":"default",
      "bone_rotations":{"root":[0.0,0.0,1.57079632679]},
      "bone_rotation_modes":{"root":"XYZ"},
      "bone_translations":{"root":[1.0,2.0,3.0]},
      "has_ik_bones":false,
      "original_spine_length":0.5,
      "original_shoulder_width":0.25
    })JSON";
    makeskin::PoseDocument pose;
    if(!check(pose.loadFromJson(poseJson,&error),"load MPFB pose"))return 1;
    QHash<QString,QMatrix4x4> local;
    if(!check(pose.buildLocalPose(skeleton,&local,2.0f,3.0f,&error),"build scaled local pose"))return 1;
    if(!check(local.contains("root"),"pose contains root transform"))return 1;
    const QVector3D origin=local.value("root").map(QVector3D());
    if(!check((origin-QVector3D(3,6,6)).length()<1e-4f,"translation scale correction"))return 1;
    const QVector3D rotated=local.value("root").mapVector(QVector3D(1,0,0));
    if(!check((rotated-QVector3D(0,1,0)).length()<1e-4f,"Euler XYZ rotation"))return 1;

    QHash<QString,QMatrix4x4> skinning;
    if(!check(skeleton.buildSkinningMatrices(local,&skinning,&error),"convert pose to skinning matrices"))return 1;
    if(!check(skinning.contains("root"),"skinning matrix emitted"))return 1;

    const QByteArray oldPose=R"JSON({
      "skeleton_type":"default",
      "bone_rotations":{"root":[1.0,0.0,0.0,0.0]},
      "bone_translations":{"root":[1.0,2.0,3.0]},
      "has_ik_bones":false,
      "original_spine_length":0.0,
      "original_shoulder_width":0.0
    })JSON";
    if(!check(pose.loadFromJson(oldPose,&error),"old pose format infers quaternion mode"))return 1;
    if(!check(pose.buildLocalPose(skeleton,&local,4.0f,5.0f,&error),"build unscaled legacy translation"))return 1;
    if(!check((local.value("root").map(QVector3D())-QVector3D(1,2,3)).length()<1e-4f,
              "zero source dimensions disable pose translation scale correction"))return 1;

    const QByteArray broken=R"JSON({
      "skeleton_type":"default","bone_rotations":{"ghost":[0,0,0]},
      "bone_translations":{},"has_ik_bones":false,
      "original_spine_length":0,"original_shoulder_width":0
    })JSON";
    if(!check(pose.loadFromJson(broken,&error),"parse unknown bone pose metadata"))return 1;
    if(!check(!pose.buildLocalPose(skeleton,&local,1,1,&error),"unknown bone rejected at rig binding"))return 1;

    std::cout<<"PoseDocument tests passed\n";
    return 0;
}
