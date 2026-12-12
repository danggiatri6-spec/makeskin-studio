#pragma once

#include "IImageToImageProvider.h"

#include <QString>

namespace makeskin {

struct ComfyUIImageToImageConfig {
    QString baseUrl = QStringLiteral("http://127.0.0.1:8188");
    QString workflowTemplatePath;
    QString checkpointLoaderNodeId = QStringLiteral("1");
    QString checkpointInputName = QStringLiteral("ckpt_name");
    QString loadImageNodeId;
    QString positivePromptNodeId;
    QString negativePromptNodeId;
    QString samplerNodeId;
    QString saveImageNodeId;
    QString maskImageNodeId;
    int timeoutMs = 600000;
    bool allowRemoteServer = false;
};

// Local ComfyUI HTTP API provider. Supply an API-format workflow JSON and
// bind its LoadImage, CLIPTextEncode, KSampler and SaveImage node IDs.
// generate() is synchronous; invoke it from a worker thread.
class ComfyUIImageToImageProvider final : public IImageToImageProvider {
public:
    explicit ComfyUIImageToImageProvider(ComfyUIImageToImageConfig config);

    QString providerId() const override;
    bool isAvailable(QString *reason = nullptr) const override;
    bool generate(const ImageToImageProviderRequest &request,
                  ImageToImageProviderResult *result) const override;

private:
    ComfyUIImageToImageConfig m_config;
};

} // namespace makeskin
