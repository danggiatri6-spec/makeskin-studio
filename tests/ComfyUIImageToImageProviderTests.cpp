#include "material/ComfyUIImageToImageProvider.h"

// Configuration validation is isolated from a live ComfyUI server.

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryFile>
#include <QDebug>

using namespace makeskin;

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    ComfyUIImageToImageConfig config;
    ComfyUIImageToImageProvider provider(config);
    QString reason;
    CHECK(!provider.isAvailable(&reason));
    CHECK(!reason.isEmpty());

    QTemporaryFile workflow;
    CHECK(workflow.open());
    const QByteArray templateJson = R"({
      "0":{"class_type":"CheckpointLoaderSimple","inputs":{"ckpt_name":"checkpoint.safetensors"}},
      "1":{"class_type":"LoadImage","inputs":{"image":"input.png"}},
      "2":{"class_type":"CLIPTextEncode","inputs":{"text":"positive"}},
      "3":{"class_type":"CLIPTextEncode","inputs":{"text":"negative"}},
      "4":{"class_type":"KSampler","inputs":{"seed":1,"denoise":0.65,"latent_image":["8",0]}},
      "5":{"class_type":"SaveImage","inputs":{"filename_prefix":"makeskin","images":["4",0]}},
      "6":{"class_type":"LoadImage","inputs":{"image":"mask.png"}},
      "7":{"class_type":"ImageToMask","inputs":{"image":["6",0],"channel":"red"}},
      "8":{"class_type":"VAEEncodeForInpaint","inputs":{"pixels":["1",0],"vae":["0",2],"mask":["7",0],"grow_mask_by":6}}
    })";
    CHECK(workflow.write(templateJson) == templateJson.size());
    workflow.flush();

    config.workflowTemplatePath = workflow.fileName();
    config.checkpointLoaderNodeId = QStringLiteral("0");
    config.loadImageNodeId = QStringLiteral("1");
    config.positivePromptNodeId = QStringLiteral("2");
    config.negativePromptNodeId = QStringLiteral("3");
    config.samplerNodeId = QStringLiteral("4");
    config.saveImageNodeId = QStringLiteral("5");
    ComfyUIImageToImageProvider configured(config);
    CHECK(configured.isAvailable(&reason));
    CHECK(configured.providerId() == QStringLiteral("comfyui.local"));

    config.maskImageNodeId = QStringLiteral("6");
    ComfyUIImageToImageProvider maskConfigured(config);
    CHECK(maskConfigured.isAvailable(&reason));

    // The configured mask binding must be a LoadImage node, not merely any
    // node with an input named "image" (e.g. ImageToMask).
    config.maskImageNodeId = QStringLiteral("7");
    ComfyUIImageToImageProvider wrongMaskNode(config);
    CHECK(!wrongMaskNode.isAvailable(&reason));
    CHECK(reason.contains(QStringLiteral("missing one or more configured nodes")));
    config.maskImageNodeId = QStringLiteral("6");

    // A LoadImage node alone is not enough: reject a mask disconnected from
    // VAEEncodeForInpaint even though the configured node and image input exist.
    QByteArray disconnected = templateJson;
    disconnected.replace("\"image\":[\"6\",0]", "\"image\":[\"1\",0]");
    CHECK(workflow.resize(0));
    CHECK(workflow.write(disconnected) == disconnected.size());
    workflow.flush();
    ComfyUIImageToImageProvider disconnectedMask(config);
    CHECK(!disconnectedMask.isAvailable(&reason));
    CHECK(reason.contains(QStringLiteral("VAEEncodeForInpaint")));
    CHECK(workflow.resize(0));
    CHECK(workflow.write(templateJson) == templateJson.size());
    workflow.flush();

    config.maskImageNodeId = QStringLiteral("missing-mask-node");
    ComfyUIImageToImageProvider missingMaskBinding(config);
    CHECK(!missingMaskBinding.isAvailable(&reason));
    config.maskImageNodeId.clear();

    config.checkpointInputName = QStringLiteral("missing_checkpoint_input");
    ComfyUIImageToImageProvider missingBinding(config);
    CHECK(!missingBinding.isAvailable(&reason));
    config.checkpointInputName = QStringLiteral("ckpt_name");

    config.baseUrl = QStringLiteral("file:///tmp/not-http");
    ComfyUIImageToImageProvider invalidUrl(config);
    CHECK(!invalidUrl.isAvailable(&reason));

    config.baseUrl = QStringLiteral("http://comfy.example:8188");
    config.allowRemoteServer = false;
    ComfyUIImageToImageProvider remoteDenied(config);
    CHECK(!remoteDenied.isAvailable(&reason));

    config.baseUrl = QStringLiteral("https://comfy.example");
    config.allowRemoteServer = true;
    ComfyUIImageToImageProvider remoteTls(config);
    CHECK(remoteTls.isAvailable(&reason));

    config.baseUrl = QStringLiteral("http://127.0.0.1:8188");
    config.allowRemoteServer = false;
    config.timeoutMs = 500;
    ComfyUIImageToImageProvider invalidTimeout(config);
    CHECK(!invalidTimeout.isAvailable(&reason));

    return 0;
}
