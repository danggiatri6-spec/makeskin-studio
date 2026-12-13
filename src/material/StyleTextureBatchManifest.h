#pragma once

#include "StyleTextureInput.h"
#include "StyleConversionProfile.h"

#include <QByteArray>
#include <QString>
#include <QVector>

namespace makeskin {

struct StyleTextureBatchManifest {
    int schemaVersion = 1;
    QString assetId;
    QString uvLayoutId;
    StyleAssetCategory category = StyleAssetCategory::Skin;
    QVector<StyleTextureInput> materials;

    static bool fromJson(const QByteArray &json,
                         const QString &assetRoot,
                         StyleTextureBatchManifest *manifest,
                         QString *error = nullptr);
};

} // namespace makeskin
