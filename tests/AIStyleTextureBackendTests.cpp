#include "material/AIStyleTextureBackend.h"

#include <QCoreApplication>
#include <QDebug>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

using namespace makeskin;

class FakeImageProvider final : public IImageToImageProvider {
public:
    mutable ImageToImageProviderRequest captured;
    bool available = true;
    bool fail = false;

    QString providerId() const override { return QStringLiteral("test.fake-image-provider"); }
    bool isAvailable(QString *reason = nullptr) const override
    {
        if (!available && reason)
            *reason = QStringLiteral("disabled for test");
        return available;
    }
    bool generate(const ImageToImageProviderRequest &request,
                  ImageToImageProviderResult *result) const override
    {
        captured = request;
        if (fail) {
            result->error = QStringLiteral("simulated provider failure");
            return false;
        }
        result->success = true;
        result->image = request.referenceImage;
        result->providerId = providerId();
        result->modelId = request.modelId;
        return true;
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    FakeImageProvider provider;
    AIStyleTextureBackendConfig config;
    config.modelId = QStringLiteral("test-model");
    config.seed = 1234;
    config.useFixedSeed = true;
    AIStyleTextureBackend backend(&provider, config);

    CHECK(backend.supports(QStringLiteral("semi_realistic"), StyleAssetCategory::Skin));
    CHECK(!backend.supports(QStringLiteral("semi_realistic"), StyleAssetCategory::Shape));

    StyleTextureTransformRequest request;
    request.sourceBaseColor = QImage(32, 32, QImage::Format_RGBA8888);
    request.sourceBaseColor.fill(Qt::white);
    request.category = StyleAssetCategory::Cloth;
    request.styleId = QStringLiteral("semi_realistic");
    request.strength = 65;

    StyleTextureTransformResult result;
    CHECK(backend.transform(request, &result));
    CHECK(result.success);
    CHECK(result.image.size() == QSize(32, 32));
    CHECK(provider.captured.strength == 65);
    CHECK(provider.captured.modelId == QStringLiteral("test-model"));
    CHECK(provider.captured.useFixedSeed);
    CHECK(provider.captured.seed == 1234);
    CHECK(provider.captured.positivePrompt.contains(QStringLiteral("garment fabric")));
    CHECK(provider.captured.positivePrompt.contains(QStringLiteral("Preserve source identity")));
    CHECK(provider.captured.negativePrompt.contains(QStringLiteral("UV layout")));

    request.preserveOriginalDesign = false;
    CHECK(backend.transform(request, &result));
    CHECK(!provider.captured.positivePrompt.contains(QStringLiteral("Preserve source identity")));

    provider.available = false;
    CHECK(!backend.transform(request, &result));
    CHECK(result.error == QStringLiteral("disabled for test"));

    provider.available = true;
    provider.fail = true;
    CHECK(!backend.transform(request, &result));
    CHECK(result.error == QStringLiteral("simulated provider failure"));

    return 0;
}
