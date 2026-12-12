#include "ui/Preview3D.h"
#include "material/SkeletonDocument.h"
#include "material/PoseDocument.h"
#include <memory>

#include <QApplication>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QStringList>

#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    if (!directory.isValid()) {
        std::cerr << "Could not create temporary fixture directory.\n";
        return 1;
    }

    QImage albedo(4, 4, QImage::Format_RGBA8888);
    albedo.fill(Qt::red);
    if (!albedo.save(directory.filePath("skin albedo.png"))) {
        std::cerr << "Could not create temporary material texture.\n";
        return 1;
    }

    QFile mtl(directory.filePath("avatar.mtl"));
    if (!mtl.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray materialData =
        "newmtl head_skin\n"
        "Kd 0.8 0.7 0.6\n"
        "map_Kd -clamp on -o 1 0 0 \"skin albedo.png\"\n"
        "newmtl body_skin\n"
        "Kd 0.7 0.6 0.5\n";
    if (mtl.write(materialData) != materialData.size()) return 1;
    mtl.close();

    QFile obj(directory.filePath("avatar.obj"));
    if (!obj.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray meshData =
        "# basemesh hm08\n"
        "mtllib avatar.mtl\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 1 1\n"
        "vt 0 1\n"
        "g joint-root\n"
        "usemtl head_skin\n"
        "f 1/1 2/2 3/3\n"
        "g joint-upper-arm\n"
        "usemtl body_skin\n"
        "f 1/1 3/3 4/4\n";
    if (obj.write(meshData) != meshData.size() || !obj.flush()) return 1;
    const QString objPath = obj.fileName();
    obj.close();

    Preview3D preview;
    QString error;
    if (!preview.loadObjMesh(objPath, &error)) {
        std::cerr << error.toStdString() << "\n";
        return 1;
    }

    const QString referencePath = directory.filePath("hm08-reference.obj");
    QFile reference(referencePath);
    if (!reference.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray referenceData =
        "# basemesh hm08\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n";
    if (reference.write(referenceData) != referenceData.size()) return 1;
    reference.close();
    if (!preview.validateAgainstBaseMesh(referencePath, &error)) {
        std::cerr << "Matching hm08 reference was rejected: " << error.toStdString() << "\n";
        return 1;
    }

    const QString macroTargetPath = directory.filePath("macro.target");
    QFile macroTarget(macroTargetPath);
    if (!macroTarget.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray macroData = "# basemesh hm08\n1 0.2 0 0\n";
    if (macroTarget.write(macroData) != macroData.size()) return 1;
    macroTarget.close();

    const QString ordinaryTargetPath = directory.filePath("ordinary.target");
    QFile ordinaryTarget(ordinaryTargetPath);
    if (!ordinaryTarget.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray ordinaryData = "# basemesh hm08\n1 0.3 0 0\n";
    if (ordinaryTarget.write(ordinaryData) != ordinaryData.size()) return 1;
    ordinaryTarget.close();

    QVector<QPair<QString, float>> macroStack;
    macroStack.append(qMakePair(macroTargetPath, 1.0f));
    if (!preview.setMacroTargetStack(macroStack, &error)) {
        std::cerr << "Macro target setup failed: " << error.toStdString() << "\n";
        return 1;
    }
    if (!preview.loadMorphTarget(ordinaryTargetPath, &error)) {
        std::cerr << "Ordinary target setup failed: " << error.toStdString() << "\n";
        return 1;
    }
    preview.setMorphWeight(1.0f);
    const QVector<QVector3D> deformed = preview.currentDeformedSourcePositions();
    if (deformed.size() != 4 || qAbs(deformed[1].x() - 1.5f) > 0.0001f) {
        std::cerr << "Morph snapshot did not combine macro and ordinary target offsets.\n";
        return 1;
    }


    const QByteArray rigData = R"JSON({
      "version":110,"is_subrig":false,"bones":{
        "root":{
          "head":{"strategy":"CUBE","cube_name":"joint-root","default_position":[0,0,0]},
          "tail":{"strategy":"VERTEX","vertex_index":3,"default_position":[0,1,0]},
          "roll":0.0,"parent":""
        },
        "upper_arm.L":{
          "head":{"strategy":"CUBE","cube_name":"joint-upper-arm","default_position":[0,0,0]},
          "tail":{"strategy":"VERTEX","vertex_index":1,"default_position":[1,0,0]},
          "roll":0.0,"parent":"root"
        }
      }
    })JSON";
    makeskin::SkeletonDocument skeleton;
    if (!skeleton.loadFromJson(rigData,&error)) {
        std::cerr << "Skeleton rig fixture failed: " << error.toStdString() << "\\n";
        return 1;
    }
    const QByteArray poseData = R"JSON({
      "skeleton_type":"default",
      "bone_rotations":{},
      "bone_translations":{"root":[0.25,0.0,0.0]},
      "has_ik_bones":false,
      "original_spine_length":0.5,
      "original_shoulder_width":0.3
    })JSON";
    makeskin::PoseDocument pose;
    QHash<QString,QMatrix4x4> localPose;
    if (!pose.loadFromJson(poseData,&error) ||
        !pose.buildLocalPose(skeleton,&localPose,1.0f,1.0f,&error)) {
        std::cerr << "MPFB pose could not be converted to local bone transforms: "
                  << error.toStdString() << "\\n";
        return 1;
    }
    QHash<QString,QMatrix4x4> boneMatrices;
    if (!preview.buildSkeletonSkinningMatrices(&skeleton,localPose,&boneMatrices,&error) ||
        !boneMatrices.contains("upper_arm.L")) {
        std::cerr << "Shaped hm08 mesh did not produce skeleton skinning matrices: "
                  << error.toStdString() << "\\n";
        return 1;
    }
    if (qAbs(skeleton.bones()[skeleton.indexOf("root")].head.x() - (2.5f / 3.0f)) > 0.0001f) {
        std::cerr << "Skeleton endpoint did not follow the combined macro + ordinary morph snapshot.\\n";
        return 1;
    }

    const QString garmentObjPath = directory.filePath("garment.obj");
    QFile garmentObj(garmentObjPath);
    if (!garmentObj.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray garmentData =
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "f 1 2 3 4\n";
    if (garmentObj.write(garmentData) != garmentData.size()) return 1;
    garmentObj.close();

    const QString weightsPath = directory.filePath("garment.mhw");
    QFile weightsFile(weightsPath);
    if (!weightsFile.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray weightsData = R"({"name":"Test garment weights","weights":{"upper_arm.L":[[0,0.75],[1,0.5],[2,0.25],[3,0.1]],"mhmask-preserve-volume":[]}})";
    if (weightsFile.write(weightsData) != weightsData.size()) return 1;
    weightsFile.close();

    const QString proxyPath = directory.filePath("garment.proxy");
    QFile proxyFile(proxyPath);
    if (!proxyFile.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray proxyData =
        "name Test Garment\n"
        "basemesh hm08\n"
        "obj_file garment\n"
        "vertexboneweights_file garment.mhw\n"
        "verts\n"
        "0\n1\n2\n3\n";
    if (proxyFile.write(proxyData) != proxyData.size()) return 1;
    proxyFile.close();

    std::unique_ptr<makeskin::GarmentComponent> garment;
    if (!preview.createFittedGarmentComponent(proxyPath, referencePath, &garment, &error)) {
        std::cerr << "Proxy garment assembly failed: " << error.toStdString() << "\\n";
        return 1;
    }
    if (!garment || !garment->isValid() || garment->sourcePositions().size() != 4) {
        std::cerr << "Proxy assembly did not create a separate valid garment component.\\n";
        return 1;
    }
    if (!garment->hasBoneWeights() ||
        !garment->boneWeights().hasGroup("upper_arm.L") ||
        !garment->boneWeights().hasGroup("mhmask-preserve-volume")) {
        std::cerr << "Custom MakeHuman .mhw weights were not attached to the garment.\\n";
        return 1;
    }
    const QString inheritedProxyPath = directory.filePath("garment-inherited.proxy");
    QFile inheritedProxy(inheritedProxyPath);
    if (!inheritedProxy.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray inheritedProxyData =
        "name Inherited Weight Garment\n"
        "basemesh hm08\n"
        "obj_file garment\n"
        "verts\n"
        "0\n1\n2\n3\n";
    if (inheritedProxy.write(inheritedProxyData) != inheritedProxyData.size()) return 1;
    inheritedProxy.close();

    makeskin::VertexBoneWeights::Groups baseWeights;
    baseWeights["upper_arm.L"].insert(0, 0.8f);
    baseWeights["upper_arm.L"].insert(1, 0.4f);
    baseWeights["spine01"].insert(0, 0.2f);
    baseWeights["spine01"].insert(1, 0.6f);
    preview.setBaseMeshBoneWeights(baseWeights, 4);
    std::unique_ptr<makeskin::GarmentComponent> inheritedGarment;
    if (!preview.createFittedGarmentComponent(inheritedProxyPath, referencePath,
                                               &inheritedGarment, &error) ||
        !inheritedGarment || !inheritedGarment->hasBoneWeights() ||
        qAbs(inheritedGarment->boneWeights().groups().value("upper_arm.L").value(1) - 0.4f) > 0.0001f) {
        std::cerr << "Base mesh bone weights were not inherited through proxy mappings: "
                  << error.toStdString() << "\\n";
        return 1;
    }
    if (qAbs(garment->sourcePositions()[1].x() - 1.5f) > 0.0001f) {
        std::cerr << "Garment did not use the combined macro + ordinary morph snapshot.\\n";
        return 1;
    }
    const QVector<QVector3D> avatarAfterFit = preview.currentDeformedSourcePositions();
    if (avatarAfterFit != deformed) {
        std::cerr << "Fitting mutated the active avatar source positions.\n";
        return 1;
    }

    const QString reorderedPath = directory.filePath("hm08-reordered.obj");
    QFile reordered(reorderedPath);
    if (!reordered.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    const QByteArray reorderedData =
        "# basemesh hm08\n"
        "v 1 0 0\n"
        "v 0 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n";
    if (reordered.write(reorderedData) != reorderedData.size()) return 1;
    reordered.close();
    if (preview.validateAgainstBaseMesh(reorderedPath, &error)) {
        std::cerr << "hm08 reference validator accepted a reordered vertex array.\n";
        return 1;
    }

    const QStringList expectedSlots = {QStringLiteral("head_skin"), QStringLiteral("body_skin")};
    if (preview.materialSlotNames() != expectedSlots) {
        std::cerr << "Unexpected OBJ material groups discovered.\n";
        return 1;
    }
    if (preview.importedMaterialTextureNames() != QStringList{QStringLiteral("head_skin")}) {
        std::cerr << "MTL diffuse texture was not resolved and loaded for its material.\n";
        return 1;
    }
    if (!preview.addFittedGarmentProxy(proxyPath, referencePath, &error) ||
        preview.fittedGarmentCount() != 1) {
        std::cerr << "Failed to attach an independent fitted garment: " << error.toStdString() << "\n";
        return 1;
    }
    if (!preview.addFittedGarmentProxy(proxyPath, referencePath, &error) ||
        preview.fittedGarmentCount() != 2) {
        std::cerr << "A second garment did not receive its own component slot.\n";
        return 1;
    }
    if (!preview.applyGarmentBonePose(boneMatrices,&error)) {
        std::cerr << "Garment did not accept the skeleton pose matrices: "
                  << error.toStdString() << "\\n";
        return 1;
    }

    preview.setMorphWeight(0.75f);
    if (preview.fittedGarmentCount() != 2) {
        std::cerr << "Morph refresh changed the number of attached garments.\n";
        return 1;
    }
    if (!preview.loadObjMesh(objPath, &error) || preview.fittedGarmentCount() != 0) {
        std::cerr << "Replacing the Avatar mesh did not clear stale fitted garments: "
                  << error.toStdString() << "\n";
        return 1;
    }
    return 0;
}
