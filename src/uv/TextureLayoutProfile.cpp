#include "TextureLayoutProfile.h"

#include <QSet>

namespace makeskin {

TextureLayoutProfile TextureLayoutProfile::singleAtlas(const QSize &resolution)
{
    TextureLayoutProfile profile;
    profile.mode = TextureLayoutMode::SingleAtlas;
    profile.profileId = QStringLiteral("single-atlas");
    profile.targets.append({QStringLiteral("atlas"), QStringLiteral("Single Atlas"),
                            resolution, QStringLiteral("uv0"), QStringLiteral("skin"),
                            QString(), QString()});
    return profile;
}

TextureLayoutProfile TextureLayoutProfile::splitHeadBody(
    const QSize &headResolution, const QSize &bodyResolution)
{
    TextureLayoutProfile profile;
    profile.mode = TextureLayoutMode::SplitHeadBody;
    profile.profileId = QStringLiteral("split-head-body");
    profile.targets.append({QStringLiteral("head"), QStringLiteral("Head"),
                            headResolution, QStringLiteral("uv-head"),
                            QStringLiteral("head"), QString(), QString()});
    profile.targets.append({QStringLiteral("body"), QStringLiteral("Body"),
                            bodyResolution, QStringLiteral("uv-body"),
                            QStringLiteral("body"), QString(), QString()});
    return profile;
}

bool TextureLayoutProfile::validate(QString *error) const
{
    auto fail = [error](const QString &message) {
        if (error) *error = message;
        return false;
    };

    if (profileId.trimmed().isEmpty())
        return fail(QStringLiteral("Texture layout profile ID is empty."));

    const int expectedCount = mode == TextureLayoutMode::SingleAtlas ? 1 : 2;
    if (targets.size() != expectedCount)
        return fail(QStringLiteral("Texture layout has an incorrect number of targets."));

    QSet<QString> ids;
    for (const TextureTarget &entry : targets) {
        if (entry.id.trimmed().isEmpty() || ids.contains(entry.id))
            return fail(QStringLiteral("Texture target IDs must be non-empty and unique."));
        ids.insert(entry.id);
        if (entry.resolution.width() < 16 || entry.resolution.height() < 16)
            return fail(QStringLiteral("Each texture target must be at least 16 x 16 pixels."));
    }

    if (mode == TextureLayoutMode::SingleAtlas) {
        if (!ids.contains(QStringLiteral("atlas")))
            return fail(QStringLiteral("Single Atlas profile must contain the atlas target."));
    } else {
        if (!ids.contains(QStringLiteral("head")) || !ids.contains(QStringLiteral("body")))
            return fail(QStringLiteral("Split profile must contain both head and body targets."));
    }

    if (error) error->clear();
    return true;
}

const TextureTarget *TextureLayoutProfile::target(const QString &id) const
{
    for (const TextureTarget &entry : targets)
        if (entry.id == id) return &entry;
    return nullptr;
}

TextureTarget *TextureLayoutProfile::target(const QString &id)
{
    for (TextureTarget &entry : targets)
        if (entry.id == id) return &entry;
    return nullptr;
}

} // namespace makeskin
