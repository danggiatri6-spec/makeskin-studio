#include "AIStyleTextureBackend.h"

#include "StylePromptPolicy.h"

#include <utility>

namespace makeskin {

AIStyleTextureBackend::AIStyleTextureBackend(
    const IImageToImageProvider *provider, AIStyleTextureBackendConfig config)
    : m_provider(provider), m_config(std::move(config))
{
}

QString AIStyleTextureBackend::backendId() const
{
    return QStringLiteral("makeskin.ai-image-to-image.adapter.v1");
}

bool AIStyleTextureBackend::supports(const QString &styleId,
                                     StyleAssetCategory category) const
{
    if (!m_provider || styleId != QStringLiteral("semi_realistic") ||
        category == StyleAssetCategory::Shape)
        return false;
    const StylePromptPolicyResult policy = StylePromptPolicy::build(
        StylePromptPolicyRequest{category, styleId, 65, true});
    return policy.supported;
}

bool AIStyleTextureBackend::transform(const StyleTextureTransformRequest &request,
                                      StyleTextureTransformResult *result) const
{
    if (!result)
        return false;
    *result = StyleTextureTransformResult{};

    if (!m_provider) {
        result->error = QStringLiteral("No image-to-image provider was configured.");
        return false;
    }

    const StylePromptPolicyResult policy = StylePromptPolicy::build(
        StylePromptPolicyRequest{request.category, request.styleId,
                                 request.strength, request.preserveOriginalDesign});
    if (!policy.supported) {
        result->error = policy.error;
        return false;
    }

    QString availabilityReason;
    if (!m_provider->isAvailable(&availabilityReason)) {
        result->error = availabilityReason.isEmpty()
            ? QStringLiteral("The configured image-to-image provider is unavailable.")
            : availabilityReason;
        return false;
    }

    ImageToImageProviderRequest providerRequest;
    providerRequest.referenceImage = request.sourceBaseColor;
    providerRequest.regionMask = request.regionMask;
    providerRequest.hasRegionMask = request.hasRegionMask;
    providerRequest.modelId = m_config.modelId;
    providerRequest.positivePrompt = policy.positivePrompt;
    providerRequest.negativePrompt = policy.negativePrompt;
    providerRequest.strength = request.strength;
    providerRequest.seed = m_config.seed;
    providerRequest.useFixedSeed = m_config.useFixedSeed;

    ImageToImageProviderResult providerResult;
    if (!m_provider->generate(providerRequest, &providerResult) ||
        !providerResult.success || providerResult.image.isNull()) {
        result->error = providerResult.error.isEmpty()
            ? QStringLiteral("Image-to-image provider failed to return an image.")
            : providerResult.error;
        return false;
    }

    result->success = true;
    result->image = providerResult.image;
    result->algorithmId = providerResult.providerId.isEmpty()
        ? m_provider->providerId() : providerResult.providerId;
    if (!providerResult.modelId.isEmpty())
        result->algorithmId += QLatin1Char('/') + providerResult.modelId;
    result->warnings = providerResult.warnings;
    result->warnings.append(QStringLiteral(
        "AI image-to-image output is provider-generated; UV alignment and design fidelity still require visual review."));
    return true;
}

} // namespace makeskin
