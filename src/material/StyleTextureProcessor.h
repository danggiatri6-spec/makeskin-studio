#pragma once

#include "StyleConversionProfile.h"
#include "StyleTextureInput.h"
#include "IStyleTextureBackend.h"

#include <QString>
#include <QStringList>

namespace makeskin {

struct StyleTextureProcessRequest {
    StyleTextureInput input;
    StyleConversionProfile profile;
    StyleAssetCategory category = StyleAssetCategory::Skin;
    QString outputRoot;
    QString regionMaskPath;
};

struct StyleTextureProcessResult {
    bool success = false;
    QString outputDirectory;
    QString outputManifestPath;
    QString outputBaseColorPath;
    QString sourceBaseColorSha256;
    QString outputBaseColorSha256;
    QString algorithmId;
    QString error;
    QStringList warnings;
};

class StyleTextureProcessor {
public:
    static QString algorithmId();
    static bool process(const StyleTextureProcessRequest &request,
                        StyleTextureProcessResult *result,
                        const IStyleTextureBackend *backend = nullptr);
};

} // namespace makeskin
