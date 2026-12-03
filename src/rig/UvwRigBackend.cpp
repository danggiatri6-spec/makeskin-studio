#include "UvwRigBackend.hpp"

namespace makeskin::rig {

bool UvwRigBackend::initialize(
    std::shared_ptr<const uvw::asset::AvatarAsset> asset,
    std::string* errorOut) {
    _instance = uvw::runtime::avatar::AvatarInstance::create(std::move(asset), errorOut);
    return _instance.isReady();
}

void UvwRigBackend::setAnimationClip(
    std::shared_ptr<const uvw::runtime::avatar::AnimationClip> clip,
    bool looping) noexcept {
    _player.setClip(std::move(clip), looping);
}

std::span<const glm::mat4> UvwRigBackend::skinMatrices() const noexcept {
    if (!_instance.isReady() || !_instance.canUseAnimation()) {
        return {};
    }
    return _instance.poseState().poseBuffer().skinMatrices();
}

void UvwRigBackend::collectDebugBoneSegments(std::vector<DebugBoneSegment>& outSegments) const {
    outSegments.clear();
    if (!_instance.isReady() || !_instance.asset()) {
        return;
    }

    const auto& skel = _instance.asset()->deformSkeleton;
    const auto& poseBuf = _instance.poseState().poseBuffer();
    const std::size_t n = skel.jointCount();
    if (n == 0 || poseBuf.jointCount() != n) {
        return;
    }

    outSegments.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& j = skel.joints()[i];
        if (j.parentIndex == uvw::avatar::kInvalidJointIndex ||
            static_cast<std::size_t>(j.parentIndex) >= n) {
            continue;
        }
        const glm::mat4& pMat = poseBuf.modelMatrix(j.parentIndex);
        const glm::mat4& cMat = poseBuf.modelMatrix(static_cast<uvw::avatar::JointIndex>(i));
        outSegments.push_back(DebugBoneSegment{
            glm::vec3(pMat[3]),
            glm::vec3(cMat[3]),
            static_cast<std::int32_t>(i),
        });
    }
}

bool UvwRigBackend::updateAnimation(float deltaSeconds) {
    if (!_instance.isReady() || !_instance.canUseAnimation()) {
        return false;
    }
    const bool animApplied = _player.update(deltaSeconds, _instance);
    _facial.update(deltaSeconds, _instance);
    return animApplied;
}

} // namespace makeskin::rig
