#pragma once

#include <QByteArray>
#include <QSize>
#include <QString>
#include <QVector>

namespace makeskin {

enum class StyleTextureChannel {
    BaseColor,
    Normal,
    Roughness,
    Metallic,
    AmbientOcclusion,
    Emissive,
    Opacity
};

struct StyleTextureMapInput {
    StyleTextureChannel channel = StyleTextureChannel::BaseColor;
    QString relativePath;
    QString canonicalPath;
    QSize dimensions;
    QString sha256;
};

struct StyleTextureInput {
    QString assetId;
    QString uvLayoutId;
    QString materialSlot;
    QSize dimensions;
    QVector<StyleTextureMapInput> maps;
    QString regionMaskPath;
    QString regionMaskSha256;

    bool isValid(QString *error = nullptr) const;
    const StyleTextureMapInput *find(StyleTextureChannel channel) const noexcept;

    static bool fromJson(const QByteArray &json,
                         const QString &assetRoot,
                         StyleTextureInput *input,
                         QString *error = nullptr);
};

const char *styleTextureChannelName(StyleTextureChannel channel) noexcept;

} // namespace makeskin
