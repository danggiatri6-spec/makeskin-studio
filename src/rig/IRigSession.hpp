#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>

namespace makeskin::rig {

struct DebugBoneSegment {
    glm::vec3 start{0.0f, 0.0f, 0.0f};
    glm::vec3 end{0.0f, 0.0f, 0.0f};
    std::int32_t jointIndex = -1;
};

/// Abstract skeleton/animation session interface so MakeSkinStudio can support
/// UVW Canonical 64-bone and future external rig backends without changing UI/renderer code.
class IRigSession {
public:
    virtual ~IRigSession() = default;

    [[nodiscard]] virtual std::string_view rigSystemId() const noexcept = 0;
    [[nodiscard]] virtual bool isReady() const noexcept = 0;
    [[nodiscard]] virtual bool canUseAnimation() const noexcept = 0;

    [[nodiscard]] virtual std::span<const glm::mat4> skinMatrices() const noexcept = 0;
    virtual void collectDebugBoneSegments(std::vector<DebugBoneSegment>& outSegments) const = 0;
    virtual bool updateAnimation(float deltaSeconds) = 0;
};

} // namespace makeskin::rig
