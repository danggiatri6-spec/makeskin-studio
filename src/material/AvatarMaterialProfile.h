#pragma once

#include "MhMatDocument.h"

#include <string>
#include <vector>

namespace makeskin {

enum class AvatarMaterialRole {
    Skin,
    Head,
    Body,
    Eyes,
    Teeth,
    Hair,
    Clothing,
    Unknown
};

struct MaterialSlotSuggestion {
    AvatarMaterialRole role = AvatarMaterialRole::Unknown;
    std::string slotName;
    int confidence = 0;
    std::string reason;
};

struct AvatarMaterialProfile {
    std::string profileName;
    std::string proxyName;
    std::string baseMesh;
    std::string materialName;
    std::string diffuseTexture;
    std::string normalTexture;
    AvatarMaterialRole detectedRole = AvatarMaterialRole::Unknown;
    std::vector<MaterialSlotSuggestion> suggestions;

    static AvatarMaterialProfile fromMakeHuman(
        const std::string& proxyName,
        const std::string& baseMesh,
        const MhMatDocument* material,
        const std::vector<std::string>& objMaterialSlots);
    static AvatarMaterialRole classifyMaterial(const std::string& text);
    static const char* roleName(AvatarMaterialRole role) noexcept;
};

} // namespace makeskin
