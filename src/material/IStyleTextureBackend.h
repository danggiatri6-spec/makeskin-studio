#pragma once

#include "StyleConversionProfile.h"

#include <QImage>
#include <QString>
#include <QStringList>

namespace makeskin {

struct StyleTextureTransformRequest {
    QImage sourceBaseColor;
    QImage regionMask;
    bool hasRegionMask = false;
    StyleAssetCategory category = StyleAssetCategory::Skin;
    QString styleId = QStringLiteral("semi_realistic");
    int strength = 65;
    bool preserveOriginalDesign = true;
};

struct StyleTextureTransformResult {
    bool success = false;
    QImage image;
    QString algorithmId;
    QString error;
    QStringList warnings;
};

class IStyleTextureBackend {
public:
    virtual ~IStyleTextureBackend() = default;

    virtual QString backendId() const = 0;
    virtual bool supports(const QString &styleId,
                          StyleAssetCategory category) const = 0;
    virtual bool transform(const StyleTextureTransformRequest &request,
                           StyleTextureTransformResult *result) const = 0;
};

} // namespace makeskin
