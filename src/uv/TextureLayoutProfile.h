#pragma once

#include <QSize>
#include <QString>
#include <QVector>

namespace makeskin {

enum class TextureLayoutMode {
    SingleAtlas,
    SplitHeadBody
};

struct TextureTarget {
    QString id;
    QString displayName;
    QSize resolution = QSize(2048, 2048);
    QString uvSetId;
    QString materialSlotId;
    QString baseTexturePath;
    QString uvGuidePath;
};

class TextureLayoutProfile final
{
public:
    TextureLayoutMode mode = TextureLayoutMode::SingleAtlas;
    QString profileId;
    QString sourceMeshId;
    QVector<TextureTarget> targets;

    static TextureLayoutProfile singleAtlas(const QSize &resolution = QSize(2048, 2048));
    static TextureLayoutProfile splitHeadBody(
        const QSize &headResolution = QSize(2048, 2048),
        const QSize &bodyResolution = QSize(2048, 2048));

    bool validate(QString *error = nullptr) const;
    const TextureTarget *target(const QString &id) const;
    TextureTarget *target(const QString &id);
};

} // namespace makeskin
