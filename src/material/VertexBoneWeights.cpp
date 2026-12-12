#include "VertexBoneWeights.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QtGlobal>

#include <cmath>
#include <limits>
#include <utility>

namespace makeskin {

bool VertexBoneWeights::loadFromFile(const QString &path, int expectedVertexCount,
                                     QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open vertex bone-weight file: %1").arg(path);
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid vertex bone-weight JSON: %1")
                                .arg(parseError.errorString());
        return false;
    }
    const QJsonValue weightsValue = document.object().value(QStringLiteral("weights"));
    if (!weightsValue.isObject()) {
        if (error) *error = QStringLiteral("Weight file must contain a 'weights' object.");
        return false;
    }

    Groups parsed;
    int highestVertex = -1;
    const QJsonObject groups = weightsValue.toObject();
    for (auto group = groups.begin(); group != groups.end(); ++group) {
        if (!group.value().isArray()) {
            if (error) *error = QStringLiteral("Weight group '%1' must be an array.").arg(group.key());
            return false;
        }
        VertexWeights assignments;
        const QJsonArray rows = group.value().toArray();
        for (const QJsonValue &rowValue : rows) {
            if (!rowValue.isArray()) {
                if (error) *error = QStringLiteral("Weight entry in '%1' must be a pair.").arg(group.key());
                return false;
            }
            const QJsonArray row = rowValue.toArray();
            if (row.size() != 2 || !row[0].isDouble() || !row[1].isDouble()) {
                if (error) *error = QStringLiteral("Weight entry in '%1' must be [vertex, weight].")
                                        .arg(group.key());
                return false;
            }
            const double indexValue = row[0].toDouble();
            const double weightValue = row[1].toDouble();
            if (!std::isfinite(indexValue) || indexValue < 0.0 ||
                std::floor(indexValue) != indexValue ||
                indexValue > double(std::numeric_limits<int>::max()) ||
                !std::isfinite(weightValue) || weightValue < 0.0 || weightValue > 1.0) {
                if (error) *error = QStringLiteral("Invalid vertex index or weight in '%1'.")
                                        .arg(group.key());
                return false;
            }
            const int vertex = int(indexValue);
            if (expectedVertexCount >= 0 && vertex >= expectedVertexCount) {
                if (error) *error = QStringLiteral("Vertex %1 in '%2' exceeds mesh vertex count %3.")
                                        .arg(vertex).arg(group.key()).arg(expectedVertexCount);
                return false;
            }
            assignments[vertex] += float(weightValue); // MakeHuman uses ADD semantics.
            highestVertex = qMax(highestVertex, vertex);
        }
        parsed.insert(group.key(), assignments); // Keep empty groups.
    }

    m_groups = std::move(parsed);
    m_vertexCount = expectedVertexCount >= 0 ? expectedVertexCount : highestVertex + 1;
    if (error) error->clear();
    return true;
}

bool VertexBoneWeights::remapFromBase(const Groups &baseWeights,
                                      const QVector<ProxyVertexMapping> &mappings,
                                      QString *error, int baseVertexCount)
{
    if (mappings.isEmpty()) {
        if (error) *error = QStringLiteral("Cannot transfer bone weights without proxy vertex mappings.");
        return false;
    }
    Groups remapped;
    for (auto group = baseWeights.cbegin(); group != baseWeights.cend(); ++group) {
        VertexWeights assignments;
        for (int proxyVertex = 0; proxyVertex < mappings.size(); ++proxyVertex) {
            const ProxyVertexMapping &mapping = mappings[proxyVertex];
            const int cornerCount = mapping.exact ? 1 : 3;
            double value = 0.0;
            for (int corner = 0; corner < cornerCount; ++corner) {
                const std::size_t baseIndex = mapping.baseVertex[std::size_t(corner)];
                if (baseIndex > std::size_t(std::numeric_limits<int>::max()) ||
                    (baseVertexCount >= 0 && baseIndex >= std::size_t(baseVertexCount))) {
                    if (error) *error = QStringLiteral("Proxy mapping contains an out-of-range base vertex.");
                    return false;
                }
                const auto found = group.value().constFind(int(baseIndex));
                if (found != group.value().cend())
                    value += (mapping.exact ? 1.0 : mapping.weight[std::size_t(corner)]) * found.value();
            }
            if (!std::isfinite(value) || value < -1e-6 || value > 1.0001) {
                if (error) *error = QStringLiteral("Transferred weight is outside the valid range.");
                return false;
            }
            if (value >= 1e-4)
                assignments.insert(proxyVertex, float(qBound(0.0, value, 1.0)));
        }
        remapped.insert(group.key(), assignments);
    }
    m_groups = std::move(remapped);
    m_vertexCount = mappings.size();
    if (error) error->clear();
    return true;
}

} // namespace makeskin
