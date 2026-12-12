#include "material/AvatarStyleProfile.h"

#include <QByteArray>
#include <cassert>

int main()
{
    makeskin::AvatarStyleProfile profile;
    QString error;
    const QByteArray valid = R"json({
      "schema_version":1,
      "id":"semi-realistic",
      "display_name":"Semi-realistic",
      "family":"semi_realistic",
      "compatible_base_meshes":["mpfb2-hm08-v1"],
      "topology_fingerprint":"hm08-test-hash",
      "semantic_target_bindings":{"jaw_width":["jaw-left","jaw-right"]},
      "unavailable_controls":["eye_scale"],
      "materials":{"skin_shader":"pbr_skin","skin_roughness":{"default":0.6}}
    })json";
    assert(makeskin::AvatarStyleProfile::fromJson(valid, &profile, &error));
    assert(profile.isValid());
    assert(profile.isCompatible("mpfb2-hm08-v1", "hm08-test-hash"));
    assert(!profile.isCompatible("makeskin-anime-human-v1", "hm08-test-hash"));
    assert(!profile.isCompatible("mpfb2-hm08-v1", "different-hash"));
    assert(profile.semanticTargetBindings.value("jaw_width").size() == 2);
    assert(profile.unavailableControls.contains("eye_scale"));
    assert(profile.skinShader == "pbr_skin");

    makeskin::AvatarStyleProfile shippedSemi;
    assert(makeskin::AvatarStyleProfile::loadFromFile(
        "assets/avatar-styles/semi-realistic.json", &shippedSemi, &error));
    assert(shippedSemi.semanticTargetBindings.value("head_shape").size() >= 4);
    assert(shippedSemi.semanticTargetBindings.value("eye_shape").size() >= 4);
    assert(shippedSemi.semanticTargetBindings.contains("nose_shape"));
    assert(shippedSemi.unavailableControls.contains("independent_eye_geometry"));

    makeskin::AvatarStyleProfile shippedAnime;
    assert(makeskin::AvatarStyleProfile::loadFromFile(
        "assets/avatar-styles/anime.json", &shippedAnime, &error));
    assert(shippedAnime.family == "anime");
    assert(shippedAnime.compatibleBaseMeshes.contains("makeskin-anime-human-v1"));
    assert(shippedAnime.semanticTargetBindings.isEmpty());

    const QByteArray badSchema = R"json({"schema_version":99,"id":"bad"})json";
    assert(!makeskin::AvatarStyleProfile::fromJson(badSchema, &profile, &error));
    assert(!makeskin::AvatarStyleProfile::fromJson("{broken", &profile, &error));
    assert(!makeskin::AvatarStyleProfile::fromJson(valid, nullptr, &error));
    return 0;
}
