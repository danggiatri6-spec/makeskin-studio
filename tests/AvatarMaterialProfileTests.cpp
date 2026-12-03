#include "material/AvatarMaterialProfile.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace {
void require(bool value, const char* message)
{
    if (!value) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main()
{
    using makeskin::AvatarMaterialProfile;
    using makeskin::AvatarMaterialRole;

    require(AvatarMaterialProfile::classifyMaterial("head_skin") == AvatarMaterialRole::Head,
            "head slot is identified");
    require(AvatarMaterialProfile::classifyMaterial("body_torso") == AvatarMaterialRole::Body,
            "body slot is identified");
    require(AvatarMaterialProfile::classifyMaterial("eyeball_material") == AvatarMaterialRole::Eyes,
            "eye material is identified");
    require(AvatarMaterialProfile::classifyMaterial("upper_teeth") == AvatarMaterialRole::Teeth,
            "teeth material is identified");
    require(AvatarMaterialProfile::classifyMaterial("fabric_shirt") == AvatarMaterialRole::Clothing,
            "clothing material is identified");
    require(AvatarMaterialProfile::classifyMaterial("mat_001") == AvatarMaterialRole::Unknown,
            "opaque material names remain unknown");

    makeskin::MhMatDocument material;
    std::string error;
    require(material.parse("name Human Skin\ndiffuseTexture textures/skin.png\nnormalTexture textures/normal.png\n", &error),
            "MHMAT fixture parses");

    const auto profile = AvatarMaterialProfile::fromMakeHuman(
        "Female Base", "alpha_7", &material,
        {"head_skin", "body_torso", "mat_001"});
    require(profile.profileName == "Female Base", "profile name retained");
    require(profile.baseMesh == "alpha_7", "base mesh retained");
    require(profile.materialName == "Human Skin", "MHMAT name extracted");
    require(profile.diffuseTexture == "textures/skin.png", "diffuse reference extracted");
    require(profile.normalTexture == "textures/normal.png", "normal reference extracted");
    require(profile.detectedRole == AvatarMaterialRole::Skin,
            "generic skin MHMAT classified as skin");
    require(profile.suggestions.size() == 2, "only recognizable OBJ slots suggested");
    require(profile.suggestions[0].role == AvatarMaterialRole::Head &&
                profile.suggestions[0].confidence >= 80,
            "head slot receives explicit high-confidence suggestion");
    require(profile.suggestions[1].role == AvatarMaterialRole::Body &&
                profile.suggestions[1].confidence >= 80,
            "body slot receives explicit high-confidence suggestion");

    const auto generic = AvatarMaterialProfile::fromMakeHuman(
        "Base Proxy", "alpha_7", &material, {"material_0", "material_1"});
    require(generic.suggestions.empty(),
            "generic slot names are never guessed from material order");

    std::cout << "AvatarMaterialProfile tests passed\n";
    return 0;
}
