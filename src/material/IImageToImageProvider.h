#pragma once

#include <QImage>
#include <QString>
#include <QStringList>

namespace makeskin {

// Provider-neutral request. Authentication and transport belong to a concrete
// provider implementation and must never be serialized into asset profiles.
struct ImageToImageProviderRequest {
    QImage referenceImage;
    QImage regionMask;
    bool hasRegionMask = false;
    QString modelId;
    QString positivePrompt;
    QString negativePrompt;
    int strength = 65;
    quint32 seed = 0;
    bool useFixedSeed = false;
};

struct ImageToImageProviderResult {
    bool success = false;
    QImage image;
    QString providerId;
    QString modelId;
    QString error;
    QStringList warnings;
};

class IImageToImageProvider {
public:
    virtual ~IImageToImageProvider() = default;
    virtual QString providerId() const = 0;
    virtual bool isAvailable(QString *reason = nullptr) const = 0;
    virtual bool generate(const ImageToImageProviderRequest &request,
                          ImageToImageProviderResult *result) const = 0;
};

} // namespace makeskin
