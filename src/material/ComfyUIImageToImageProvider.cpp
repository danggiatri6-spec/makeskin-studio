#include "ComfyUIImageToImageProvider.h"

#include <QBuffer>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <utility>

namespace makeskin {
namespace {

bool waitForReply(QNetworkReply *reply, int timeoutMs, QByteArray *body, QString *error)
{
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&] {
        if (!reply->isFinished())
            reply->abort();
        loop.quit();
    });
    timeout.start(qMax(1, timeoutMs));
    if (!reply->isFinished())
        loop.exec();
    if (!reply->isFinished()) {
        if (error) *error = QStringLiteral("ComfyUI request timed out.");
        reply->deleteLater();
        return false;
    }
    if (reply->error() != QNetworkReply::NoError) {
        if (error) *error = QStringLiteral("ComfyUI HTTP request failed: ") + reply->errorString();
        reply->deleteLater();
        return false;
    }
    if (body) *body = reply->readAll();
    reply->deleteLater();
    return true;
}

QUrl endpoint(const QString &baseUrl, const QString &path)
{
    QUrl url(baseUrl);
    QString prefix = url.path();
    while (prefix.endsWith(QLatin1Char('/')))
        prefix.chop(1);
    url.setPath(prefix + path);
    return url;
}

bool postJson(QNetworkAccessManager &manager, const QUrl &url,
              const QJsonObject &payload, int timeoutMs,
              QJsonObject *response, QString *error)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = manager.post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QByteArray bytes;
    if (!waitForReply(reply, timeoutMs, &bytes, error))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(bytes);
    if (!document.isObject()) {
        if (error) *error = QStringLiteral("ComfyUI returned an invalid JSON response.");
        return false;
    }
    if (response) *response = document.object();
    return true;
}

bool getBytes(QNetworkAccessManager &manager, const QUrl &url,
              int timeoutMs, QByteArray *bytes, QString *error)
{
    return waitForReply(manager.get(QNetworkRequest(url)), timeoutMs, bytes, error);
}

bool uploadImage(QNetworkAccessManager &manager, const QString &baseUrl,
                 const QImage &image, const QString &filename,
                 int timeoutMs, QString *uploadedName, QString *error)
{
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        if (error) *error = QStringLiteral("Could not encode source image for ComfyUI.");
        return false;
    }

    auto *multipart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart imagePart;
    imagePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                        QStringLiteral("form-data; name=\"image\"; filename=\"%1\"").arg(filename));
    imagePart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("image/png"));
    imagePart.setBody(png);
    multipart->append(imagePart);

    QHttpPart typePart;
    typePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                        QStringLiteral("form-data; name=\"type\""));
    typePart.setBody("input");
    multipart->append(typePart);

    QHttpPart overwritePart;
    overwritePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                            QStringLiteral("form-data; name=\"overwrite\""));
    overwritePart.setBody("true");
    multipart->append(overwritePart);

    QNetworkReply *reply = manager.post(
        QNetworkRequest(endpoint(baseUrl, QStringLiteral("/upload/image"))), multipart);
    multipart->setParent(reply);
    QByteArray responseBytes;
    if (!waitForReply(reply, timeoutMs, &responseBytes, error))
        return false;
    const QJsonDocument response = QJsonDocument::fromJson(responseBytes);
    if (!response.isObject() ||
        response.object().value(QStringLiteral("name")).toString().isEmpty()) {
        if (error) *error = QStringLiteral("ComfyUI image upload response was invalid.");
        return false;
    }
    if (uploadedName)
        *uploadedName = response.object().value(QStringLiteral("name")).toString();
    return true;
}

bool inputDependsOnNode(const QJsonObject &workflow, const QJsonValue &value,
                       const QString &targetNodeId, QSet<QString> *visited)
{
    if (!value.isArray()) return false;
    const QJsonArray connection = value.toArray();
    if (connection.size() < 2 || !connection.at(0).isString()) return false;
    const QString nodeId = connection.at(0).toString();
    if (nodeId == targetNodeId) return true;
    if (!visited || visited->contains(nodeId)) return false;
    visited->insert(nodeId);
    const QJsonObject node = workflow.value(nodeId).toObject();
    const QJsonObject inputs = node.value(QStringLiteral("inputs")).toObject();
    for (auto it = inputs.begin(); it != inputs.end(); ++it) {
        if (inputDependsOnNode(workflow, it.value(), targetNodeId, visited))
            return true;
    }
    return false;
}

bool maskFeedsInpaintSampler(const QJsonObject &workflow,
                             const QString &maskNodeId,
                             const QString &samplerNodeId)
{
    const QJsonObject sampler = workflow.value(samplerNodeId).toObject();
    const QJsonValue latentInput = sampler.value(QStringLiteral("inputs"))
                                       .toObject().value(QStringLiteral("latent_image"));
    if (latentInput.isUndefined()) return false;

    for (auto nodeIt = workflow.begin(); nodeIt != workflow.end(); ++nodeIt) {
        if (!nodeIt.value().isObject()) continue;
        const QJsonObject node = nodeIt.value().toObject();
        if (node.value(QStringLiteral("class_type")).toString() !=
            QStringLiteral("VAEEncodeForInpaint"))
            continue;
        const QJsonObject inputs = node.value(QStringLiteral("inputs")).toObject();
        const QJsonValue maskInput = inputs.value(QStringLiteral("mask"));
        QSet<QString> maskVisited;
        if (!inputDependsOnNode(workflow, maskInput, maskNodeId, &maskVisited))
            continue;
        QSet<QString> samplerVisited;
        if (inputDependsOnNode(workflow, latentInput, nodeIt.key(), &samplerVisited))
            return true;
    }
    return false;
}

bool setNodeInput(QJsonObject *workflow, const QString &nodeId,
                  const QString &inputName, const QJsonValue &value,
                  QString *error)
{
    if (!workflow || nodeId.isEmpty() || !workflow->value(nodeId).isObject()) {
        if (error) *error = QStringLiteral("Workflow template is missing configured node: ") + nodeId;
        return false;
    }
    QJsonObject node = workflow->value(nodeId).toObject();
    QJsonObject inputs = node.value(QStringLiteral("inputs")).toObject();
    if (!inputs.contains(inputName)) {
        if (error) *error = QStringLiteral("Workflow node %1 has no input named %2.").arg(nodeId, inputName);
        return false;
    }
    inputs.insert(inputName, value);
    node.insert(QStringLiteral("inputs"), inputs);
    workflow->insert(nodeId, node);
    return true;
}

} // namespace

ComfyUIImageToImageProvider::ComfyUIImageToImageProvider(ComfyUIImageToImageConfig config)
    : m_config(std::move(config))
{
}

QString ComfyUIImageToImageProvider::providerId() const
{
    return QStringLiteral("comfyui.local");
}

bool ComfyUIImageToImageProvider::isAvailable(QString *reason) const
{
    const QUrl url(m_config.baseUrl);
    if (!url.isValid() ||
        (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https")) ||
        url.host().isEmpty()) {
        if (reason) *reason = QStringLiteral("ComfyUI base URL must be a valid HTTP(S) URL.");
        return false;
    }
    const QString host = url.host().toLower();
    const bool loopbackHost = host == QStringLiteral("localhost") ||
                              host == QStringLiteral("127.0.0.1") ||
                              host == QStringLiteral("::1");
    if (!loopbackHost && !m_config.allowRemoteServer) {
        if (reason) *reason = QStringLiteral("Remote ComfyUI access is disabled; explicitly enable it to send textures to another host.");
        return false;
    }
    if (!loopbackHost && url.scheme() != QStringLiteral("https")) {
        if (reason) *reason = QStringLiteral("Remote ComfyUI servers must use HTTPS.");
        return false;
    }
    if (m_config.workflowTemplatePath.trimmed().isEmpty() ||
        !QFile::exists(m_config.workflowTemplatePath)) {
        if (reason) *reason = QStringLiteral("A ComfyUI API workflow template file is required.");
        return false;
    }
    if (m_config.checkpointLoaderNodeId.isEmpty() || m_config.checkpointInputName.isEmpty() ||
        m_config.loadImageNodeId.isEmpty() || m_config.positivePromptNodeId.isEmpty() ||
        m_config.negativePromptNodeId.isEmpty() || m_config.samplerNodeId.isEmpty() ||
        m_config.saveImageNodeId.isEmpty()) {
        if (reason) *reason = QStringLiteral("ComfyUI workflow node bindings are incomplete.");
        return false;
    }
    if (m_config.timeoutMs < 1000) {
        if (reason) *reason = QStringLiteral("ComfyUI timeout must be at least one second.");
        return false;
    }

    QFile workflowFile(m_config.workflowTemplatePath);
    if (!workflowFile.open(QIODevice::ReadOnly)) {
        if (reason) *reason = QStringLiteral("Cannot read ComfyUI workflow template.");
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument workflowDocument =
        QJsonDocument::fromJson(workflowFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !workflowDocument.isObject()) {
        if (reason) *reason = QStringLiteral("ComfyUI workflow template must be an API-format JSON object.");
        return false;
    }
    const QJsonObject workflow = workflowDocument.object();
    const auto hasInput = [&workflow](const QString &nodeId, const QString &inputName) {
        const QJsonValue nodeValue = workflow.value(nodeId);
        return nodeValue.isObject() &&
               nodeValue.toObject().value(QStringLiteral("inputs")).toObject().contains(inputName);
    };
    if (!hasInput(m_config.checkpointLoaderNodeId, m_config.checkpointInputName) ||
        !hasInput(m_config.loadImageNodeId, QStringLiteral("image")) ||
        !hasInput(m_config.positivePromptNodeId, QStringLiteral("text")) ||
        !hasInput(m_config.negativePromptNodeId, QStringLiteral("text")) ||
        !hasInput(m_config.samplerNodeId, QStringLiteral("seed")) ||
        !hasInput(m_config.samplerNodeId, QStringLiteral("denoise")) ||
        !hasInput(m_config.saveImageNodeId, QStringLiteral("images")) ||
        (!m_config.maskImageNodeId.isEmpty() &&
         (!hasInput(m_config.maskImageNodeId, QStringLiteral("image")) ||
          workflow.value(m_config.maskImageNodeId).toObject()
              .value(QStringLiteral("class_type")).toString() != QStringLiteral("LoadImage")))) {
        if (reason) *reason = QStringLiteral("ComfyUI workflow is missing one or more configured nodes or required inputs.");
        return false;
    }
    if (!m_config.maskImageNodeId.isEmpty() &&
        !maskFeedsInpaintSampler(workflow, m_config.maskImageNodeId,
                                 m_config.samplerNodeId)) {
        if (reason) *reason = QStringLiteral(
            "The configured mask LoadImage node must feed a VAEEncodeForInpaint mask input, "
            "and that inpaint latent must feed the configured KSampler latent_image input.");
        return false;
    }
    return true;
}

bool ComfyUIImageToImageProvider::generate(const ImageToImageProviderRequest &request,
                                           ImageToImageProviderResult *result) const
{
    if (!result)
        return false;
    *result = ImageToImageProviderResult{};

    QString error;
    if (!isAvailable(&error)) {
        result->error = error;
        return false;
    }
    if (request.referenceImage.isNull() || request.strength < 0 || request.strength > 100 ||
        request.modelId.trimmed().isEmpty()) {
        result->error = QStringLiteral("ComfyUI request has an invalid reference image or strength.");
        return false;
    }
    if (request.hasRegionMask &&
        (request.regionMask.isNull() || request.regionMask.size() != request.referenceImage.size())) {
        result->error = QStringLiteral("ComfyUI region mask must match the reference image dimensions.");
        return false;
    }

    QFile workflowFile(m_config.workflowTemplatePath);
    if (!workflowFile.open(QIODevice::ReadOnly)) {
        result->error = QStringLiteral("Cannot read ComfyUI workflow template.");
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument workflowDocument =
        QJsonDocument::fromJson(workflowFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !workflowDocument.isObject()) {
        result->error = QStringLiteral("ComfyUI workflow template must be an API-format JSON object.");
        return false;
    }
    QJsonObject workflow = workflowDocument.object();

    QNetworkAccessManager manager;
    QElapsedTimer elapsed;
    elapsed.start();
    const int totalTimeout = m_config.timeoutMs;
    const auto remaining = [&]() {
        return qMax(1, totalTimeout - int(elapsed.elapsed()));
    };

    const QString requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString sourceName;
    if (!uploadImage(manager, m_config.baseUrl, request.referenceImage,
                     QStringLiteral("makeskin_reference_%1.png").arg(requestId), remaining(), &sourceName, &error)) {
        result->error = error;
        return false;
    }
    if (!setNodeInput(&workflow, m_config.checkpointLoaderNodeId, m_config.checkpointInputName,
                      request.modelId, &error) ||
        !setNodeInput(&workflow, m_config.loadImageNodeId, QStringLiteral("image"),
                      sourceName, &error) ||
        !setNodeInput(&workflow, m_config.positivePromptNodeId, QStringLiteral("text"),
                      request.positivePrompt, &error) ||
        !setNodeInput(&workflow, m_config.negativePromptNodeId, QStringLiteral("text"),
                      request.negativePrompt, &error)) {
        result->error = error;
        return false;
    }

    if (request.hasRegionMask && m_config.maskImageNodeId.isEmpty()) {
        result->error = QStringLiteral("A mask was supplied but the workflow has no mask-image node binding.");
        return false;
    }
    if (!m_config.maskImageNodeId.isEmpty()) {
        // The starter workflow always uses VAEEncodeForInpaint. Supply an all-white
        // mask when the user did not paint one, otherwise ComfyUI would try to load
        // the template's placeholder filename and fail before inference.
        QImage effectiveMask = request.regionMask;
        if (!request.hasRegionMask) {
            effectiveMask = QImage(request.referenceImage.size(), QImage::Format_Grayscale8);
            effectiveMask.fill(255);
        }
        QString maskName;
        if (!uploadImage(manager, m_config.baseUrl, effectiveMask,
                         QStringLiteral("makeskin_region_mask_%1.png").arg(requestId), remaining(), &maskName, &error) ||
            !setNodeInput(&workflow, m_config.maskImageNodeId, QStringLiteral("image"),
                          maskName, &error)) {
            result->error = error;
            return false;
        }
    }

    const quint32 seed = request.useFixedSeed
        ? request.seed : QRandomGenerator::global()->generate();
    if (!setNodeInput(&workflow, m_config.samplerNodeId, QStringLiteral("seed"),
                      double(seed), &error) ||
        !setNodeInput(&workflow, m_config.samplerNodeId, QStringLiteral("denoise"),
                      double(request.strength) / 100.0, &error)) {
        result->error = error;
        return false;
    }

    const QString clientId = requestId;
    QJsonObject submitResponse;
    if (!postJson(manager, endpoint(m_config.baseUrl, QStringLiteral("/prompt")),
                  QJsonObject{{QStringLiteral("prompt"), workflow},
                              {QStringLiteral("client_id"), clientId}},
                  remaining(), &submitResponse, &error)) {
        result->error = error;
        return false;
    }
    const QString promptId = submitResponse.value(QStringLiteral("prompt_id")).toString();
    if (promptId.isEmpty()) {
        result->error = submitResponse.value(QStringLiteral("error")).toObject()
            .value(QStringLiteral("message")).toString(
                QStringLiteral("ComfyUI did not return a prompt ID."));
        return false;
    }

    QJsonObject historyEntry;
    while (elapsed.elapsed() < totalTimeout) {
        QByteArray historyBytes;
        if (!getBytes(manager, endpoint(m_config.baseUrl,
                         QStringLiteral("/history/") + promptId),
                      qMin(30000, remaining()), &historyBytes, &error)) {
            result->error = error;
            return false;
        }
        const QJsonDocument historyDocument = QJsonDocument::fromJson(historyBytes);
        if (historyDocument.isObject())
            historyEntry = historyDocument.object().value(promptId).toObject();
        if (!historyEntry.isEmpty())
            break;
        QEventLoop waitLoop;
        QTimer::singleShot(qMin(1000, remaining()), &waitLoop, &QEventLoop::quit);
        waitLoop.exec();
    }
    if (historyEntry.isEmpty()) {
        result->error = QStringLiteral("Timed out waiting for ComfyUI workflow completion.");
        return false;
    }

    const QJsonObject status = historyEntry.value(QStringLiteral("status")).toObject();
    if (status.value(QStringLiteral("status_str")).toString() == QStringLiteral("error")) {
        result->error = QStringLiteral("ComfyUI workflow execution failed.");
        return false;
    }
    const QJsonObject outputs = historyEntry.value(QStringLiteral("outputs")).toObject();
    const QJsonArray images = outputs.value(m_config.saveImageNodeId).toObject()
        .value(QStringLiteral("images")).toArray();
    if (images.isEmpty()) {
        result->error = QStringLiteral("ComfyUI completed without an image from the configured SaveImage node.");
        return false;
    }
    const QJsonObject imageInfo = images.first().toObject();
    QUrl viewUrl = endpoint(m_config.baseUrl, QStringLiteral("/view"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filename"),
                       imageInfo.value(QStringLiteral("filename")).toString());
    query.addQueryItem(QStringLiteral("subfolder"),
                       imageInfo.value(QStringLiteral("subfolder")).toString());
    query.addQueryItem(QStringLiteral("type"),
                       imageInfo.value(QStringLiteral("type")).toString(QStringLiteral("output")));
    viewUrl.setQuery(query);

    QByteArray outputBytes;
    if (!getBytes(manager, viewUrl, remaining(), &outputBytes, &error)) {
        result->error = error;
        return false;
    }
    QImage outputImage;
    if (!outputImage.loadFromData(outputBytes)) {
        result->error = QStringLiteral("ComfyUI output could not be decoded as an image.");
        return false;
    }

    result->success = true;
    result->image = outputImage;
    result->providerId = providerId();
    result->modelId = request.modelId;
    result->warnings.append(QStringLiteral(
        "ComfyUI output still requires processor dimension/alpha checks and visual UV-fidelity review."));
    return true;
}

} // namespace makeskin
