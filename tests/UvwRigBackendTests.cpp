#include "rig/UvwRigBackend.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

#include <glm/gtc/constants.hpp>

using namespace makeskin::rig;
using namespace uvw::asset;
using namespace uvw::avatar;
using namespace uvw::runtime::avatar;

namespace {

std::shared_ptr<AvatarAsset> makeTestNativeAsset() {
    auto asset = std::make_shared<AvatarAsset>();
    asset->origin = AvatarOrigin::NativeMakeHuman;
    asset->sourceProvenance.sourceFormat = "native";
    asset->identity.avatarUuid = "00000000-0000-4000-8000-000000001234";
    asset->identity.schemaVersion = "1.0.0";
    asset->nativeManifest.manifestId = "mh_makeskin_v1";
    asset->nativeManifest.topologyStandard = "makehuman-hm08-v1";
    asset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    asset->nativeManifest.morphTargetSetVersion = "1.0.0";

    auto& skel = asset->deformSkeleton;
    const JointIndex hips = skel.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = skel.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = skel.addJoint("Head", spine, Transform{{0.0f, 0.4f, 0.0f}});
    const JointIndex lua = skel.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.3f, 0.0f}});
    const JointIndex lla = skel.addJoint("LeftLowerArm", lua, Transform{{0.3f, 0.0f, 0.0f}});
    const JointIndex lh = skel.addJoint("LeftHand", lla, Transform{{0.25f, 0.0f, 0.0f}});
    const JointIndex rua = skel.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.3f, 0.0f}});
    const JointIndex rla = skel.addJoint("RightLowerArm", rua, Transform{{-0.3f, 0.0f, 0.0f}});
    const JointIndex rh = skel.addJoint("RightHand", rla, Transform{{-0.25f, 0.0f, 0.0f}});
    const JointIndex lul = skel.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex lll = skel.addJoint("LeftLowerLeg", lul, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex lf = skel.addJoint("LeftFoot", lll, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rul = skel.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.05f, 0.0f}});
    const JointIndex rll = skel.addJoint("RightLowerLeg", rul, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rf = skel.addJoint("RightFoot", rll, Transform{{0.0f, -0.45f, 0.0f}});

    asset->canonicalRig.bind(CanonicalBones::Hips, hips);
    asset->canonicalRig.bind(CanonicalBones::Spine, spine);
    asset->canonicalRig.bind(CanonicalBones::Head, head);
    asset->canonicalRig.bind(CanonicalBones::LeftUpperArm, lua);
    asset->canonicalRig.bind(CanonicalBones::LeftLowerArm, lla);
    asset->canonicalRig.bind(CanonicalBones::LeftHand, lh);
    asset->canonicalRig.bind(CanonicalBones::RightUpperArm, rua);
    asset->canonicalRig.bind(CanonicalBones::RightLowerArm, rla);
    asset->canonicalRig.bind(CanonicalBones::RightHand, rh);
    asset->canonicalRig.bind(CanonicalBones::LeftUpperLeg, lul);
    asset->canonicalRig.bind(CanonicalBones::LeftLowerLeg, lll);
    asset->canonicalRig.bind(CanonicalBones::LeftFoot, lf);
    asset->canonicalRig.bind(CanonicalBones::RightUpperLeg, rul);
    asset->canonicalRig.bind(CanonicalBones::RightLowerLeg, rll);
    asset->canonicalRig.bind(CanonicalBones::RightFoot, rf);

    assert(asset->bindPose.buildFromSkeleton(asset->deformSkeleton));
    assert(asset->canonicalRefPose.buildFromSkeleton(asset->deformSkeleton, asset->canonicalRig));

    MaterialData mat;
    mat.name = "BodySkin";
    mat.semanticRole = MaterialSemanticRole::BodySkin;
    asset->materials.push_back(mat);

    MeshData m;
    m.name = "BodyMesh";
    m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    m.indices = {0, 1, 2};
    m.submeshes = {SubmeshRange{0, 3, 0}};
    m.recomputeBoundingBox();
    asset->meshes.push_back(m);

    SkinningData skin;
    skin.meshIndex = 0;
    for (int v = 0; v < 3; ++v) {
        const SkinInfluence inf[1] = {{hips, 1.0f}};
        skin.addVertexInfluences(inf);
    }
    asset->skinning.push_back(skin);
    return asset;
}

} // namespace

int main() {
    auto backend = std::make_unique<UvwRigBackend>();
    IRigSession* session = backend.get();

    std::string err;
    assert(backend->initialize(makeTestNativeAsset(), &err));
    assert(session->isReady());
    assert(session->canUseAnimation());
    assert(session->rigSystemId() == "uvw-canonical-64");
    assert(session->skinMatrices().size() == 15);

    std::vector<DebugBoneSegment> segments;
    session->collectDebugBoneSegments(segments);
    assert(segments.size() == 14); // 15 joints with 1 root (Hips) => 14 segments

    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = "makeskin.preview.wave";
    clip->durationSeconds = 1.0f;
    BoneTrack track;
    track.targetBoneId = CanonicalBones::LeftUpperArm;
    track.rotations = {
        {0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}},
        {1.0f, glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f})},
    };
    clip->tracks.push_back(track);

    backend->setAnimationClip(clip, true);
    backend->playAnimation();
    assert(session->updateAnimation(0.5f));

    const JointIndex lArm = backend->instance().poseState().findJoint(CanonicalBones::LeftUpperArm);
    const glm::mat4 skinMat = session->skinMatrices()[static_cast<std::size_t>(lArm)];
    assert(std::abs(skinMat[0][0] - 1.0f) > 0.1f);

    std::cout << "UvwRigBackendTests passed.\n";
    return 0;
}
