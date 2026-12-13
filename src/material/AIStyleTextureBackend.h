#pragma once

#include "IImageToImageProvider.h"
#include "IStyleTextureBackend.h"

namespace makeskin {

struct AIStyleTextureBackendConfig {
    QString modelId;
    quint32 seed = 0;
    bool useFixedSeed = false;
};

// Adapter from MakeSkin's category/preservation policy to an injected
// image-to-image provider. No network stack or credentials are embedded here.
class AIStyleTextureBackend final : public IStyleTextureBackend {
public:
    explicit AIStyleTextureBackend(const IImageToImageProvider *provider,
                                   AIStyleTextureBackendConfig config = {});

    QString backendId() const override;
    bool supports(const QString &styleId,
                  StyleAssetCategory category) const override;
    bool transform(const StyleTextureTransformRequest &request,
                   StyleTextureTransformResult *result) const override;

private:
    const IImageToImageProvider *m_provider = nullptr;
    AIStyleTextureBackendConfig m_config;
};

} // namespace makeskin
