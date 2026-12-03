#include "AvatarMaterialProfile.h"

#include <algorithm>
#include <cctype>

namespace makeskin {
namespace {

std::string lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool containsAny(const std::string& value,
                 std::initializer_list<const char*> terms)
{
    for (const char* term : terms)
        if (value.find(term) != std::string::npos) return true;
    return false;
}

} // namespace

AvatarMaterialRole AvatarMaterialProfile::classifyMaterial(const std::string& text)
{
    const auto value = lower(text);
    if (containsAny(value, {"eyeball", "eye_white", "iris", "pupil", "cornea", "sclera"}))
        return AvatarMaterialRole::Eyes;
    if (containsAny(value, {"teeth", "tooth", "gum", "tongue"}))
        return AvatarMaterialRole::Teeth;
    if (containsAny(value, {"hair", "eyebrow", "eyelash", "beard"}))
        return AvatarMaterialRole::Hair;
    if (containsAny(value, {"shirt", "pants", "cloth", "fabric", "dress", "shoe"}))
        return AvatarMaterialRole::Clothing;
    if (containsAny(value, {"head", "face", "skull"}))
        return AvatarMaterialRole::Head;
    if (containsAny(value, {"body", "torso", "limb", "arm", "leg", "hand", "foot"}))
        return AvatarMaterialRole::Body;
    if (containsAny(value, {"skin", "flesh", "human"}))
        return AvatarMaterialRole::Skin;
    return AvatarMaterialRole::Unknown;
}

const char* AvatarMaterialProfile::roleName(AvatarMaterialRole role) noexcept
{
    switch (role) {
    case AvatarMaterialRole::Skin: return "Skin";
    case AvatarMaterialRole::Head: return "Head";
    case AvatarMaterialRole::Body: return "Body";
    case AvatarMaterialRole::Eyes: return "Eyes";
    case AvatarMaterialRole::Teeth: return "Teeth";
    case AvatarMaterialRole::Hair: return "Hair";
    case AvatarMaterialRole::Clothing: return "Clothing";
    default: return "Unknown";
    }
}

AvatarMaterialProfile AvatarMaterialProfile::fromMakeHuman(
    const std::string& proxyName,
    const std::string& baseMesh,
    const MhMatDocument* material,
    const std::vector<std::string>& objMaterialSlots)
{
    AvatarMaterialProfile profile;
    profile.proxyName = proxyName;
    profile.baseMesh = baseMesh;
    profile.profileName = proxyName.empty() ? "MakeHuman Avatar" : proxyName;

    if (material) {
        profile.materialName = material->value("name");
        profile.diffuseTexture = material->value("diffuseTexture");
        profile.normalTexture = material->value("normalTexture");
        std::string classificationText = profile.materialName + " " +
            profile.diffuseTexture + " " + proxyName;
        profile.detectedRole = classifyMaterial(classificationText);
    }

    for (const auto& slot : objMaterialSlots) {
        const auto role = classifyMaterial(slot);
        if (role == AvatarMaterialRole::Unknown) continue;
        int confidence = 65;
        std::string reason = "OBJ material slot name contains a recognized role keyword.";
        if (role == AvatarMaterialRole::Head || role == AvatarMaterialRole::Body) {
            confidence = 85;
            reason = "Explicit Head/Body keyword in OBJ usemtl slot.";
        }
        profile.suggestions.push_back({role, slot, confidence, reason});
    }

    // A generic MakeHuman skin material is not enough evidence to choose a
    // separate Head or Body slot. Keep it as a material role, not a binding.
    return profile;
}

} // namespace makeskin
