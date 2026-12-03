#pragma once

#include <memory>
#include <string>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/AnimationPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>
#include <uvw/runtime/avatar/FacialAnimator.hpp>

#include "IRigSession.hpp"

namespace makeskin::rig {

/// Default MakeSkinStudio rig/animation backend powered directly by UVW's pure C++20 runtime.
class UvwRigBackend final : public IRigSession {
public:
    bool initialize(
        std::shared_ptr<const uvw::asset::AvatarAsset> asset,
        std::string* errorOut = nullptr);

    void setAnimationClip(
        std::shared_ptr<const uvw::runtime::avatar::AnimationClip> clip,
        bool looping = true) noexcept;
    void playAnimation() noexcept { _player.play(); }
    void pauseAnimation() noexcept { _player.pause(); }
    void stopAnimation() noexcept { _player.stop(); }

    [[nodiscard]] uvw::runtime::avatar::AvatarInstance& instance() noexcept { return _instance; }
    [[nodiscard]] const uvw::runtime::avatar::AvatarInstance& instance() const noexcept { return _instance; }
    [[nodiscard]] uvw::runtime::avatar::FacialAnimator& facialAnimator() noexcept { return _facial; }

    [[nodiscard]] std::string_view rigSystemId() const noexcept override { return "uvw-canonical-64"; }
    [[nodiscard]] bool isReady() const noexcept override { return _instance.isReady(); }
    [[nodiscard]] bool canUseAnimation() const noexcept override { return _instance.canUseAnimation(); }

    [[nodiscard]] std::span<const glm::mat4> skinMatrices() const noexcept override;
    void collectDebugBoneSegments(std::vector<DebugBoneSegment>& outSegments) const override;
    bool updateAnimation(float deltaSeconds) override;

private:
    uvw::runtime::avatar::AvatarInstance _instance;
    uvw::runtime::avatar::AnimationPlayer _player;
    uvw::runtime::avatar::FacialAnimator _facial;
};

} // namespace makeskin::rig
