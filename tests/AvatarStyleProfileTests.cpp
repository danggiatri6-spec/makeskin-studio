#include "material/AvatarStyleProfile.h"
#define CHECK(condition) do { if (!(condition)) return 1; } while (false)


#include <QByteArray>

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
    CHECK(makeskin::AvatarStyleProfile::fromJson(valid, &profile, &error));
    CHECK(profile.isValid());
    CHECK(profile.isCompatible("mpfb2-hm08-v1", "hm08-test-hash"));
    CHECK(!profile.isCompatible("makeskin-anime-human-v1", "hm08-test-hash"));
    CHECK(!profile.isCompatible("mpfb2-hm08-v1", "different-hash"));
    CHECK(profile.semanticTargetBindings.value("jaw_width").size() == 2);
    CHECK(profile.unavailableControls.contains("eye_scale"));
    CHECK(profile.skinShader == "pbr_skin");

    makeskin::AvatarStyleProfile shippedSemi;
    CHECK(makeskin::AvatarStyleProfile::loadFromFile(
        "assets/avatar-styles/semi-realistic.json", &shippedSemi, &error));
    CHECK(shippedSemi.semanticTargetBindings.value("head_shape").size() >= 4);
    CHECK(shippedSemi.semanticTargetBindings.value("eye_shape").size() >= 4);
    CHECK(shippedSemi.semanticTargetBindings.contains("nose_shape"));
    CHECK(shippedSemi.unavailableControls.contains("independent_eye_geometry"));

    makeskin::AvatarStyleProfile shippedAnime;
    CHECK(makeskin::AvatarStyleProfile::loadFromFile(
        "assets/avatar-styles/anime.json", &shippedAnime, &error));
    CHECK(shippedAnime.family == "anime");
    CHECK(shippedAnime.compatibleBaseMeshes.contains("makeskin-anime-human-v1"));
    CHECK(shippedAnime.semanticTargetBindings.isEmpty());

    const QByteArray badSchema = R"json({"schema_version":99,"id":"bad"})json";
    CHECK(!makeskin::AvatarStyleProfile::fromJson(badSchema, &profile, &error));
    CHECK(!makeskin::AvatarStyleProfile::fromJson("{broken", &profile, &error));
    CHECK(!makeskin::AvatarStyleProfile::fromJson(valid, nullptr, &error));
    return 0;
}
