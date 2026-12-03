#pragma once
#include <QJsonObject>
#include <QMap>
#include <QRectF>
#include <QString>
namespace makeskin::uv {
enum class FeatureSymmetryMode { LinkedMirror, Independent };
struct UVFeatureMapping {
    QString featureId;
    QRectF photoSourceRect;
    QRectF uvAnchorRect;
    double scaleX = 1.0;
    double scaleY = 1.0;
    double offsetX = 0.0;
    double offsetY = 0.0;
    double rotationDegrees = 0.0;
    double featherFraction = 0.08;
    FeatureSymmetryMode symmetry = FeatureSymmetryMode::LinkedMirror;
};
class UVFeatureMappingProfile {
public:
    static constexpr int CurrentSchemaVersion = 1;
    void setTargetBinding(const QString &modelId, const QString &uvSetId, const QString &textureTargetId);
    QString modelId() const { return m_modelId; }
    QString uvSetId() const { return m_uvSetId; }
    QString textureTargetId() const { return m_textureTargetId; }
    bool add(const UVFeatureMapping &mapping, QString *error = nullptr);
    bool update(const UVFeatureMapping &mapping, QString *error = nullptr);
    bool contains(const QString &featureId) const;
    UVFeatureMapping mapping(const QString &featureId) const;
    QRectF destinationRect(const QString &featureId, QString *error = nullptr) const;
    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json, UVFeatureMappingProfile *profile, QString *error = nullptr);
    int size() const { return m_mappings.size(); }
private:
    static bool validate(const UVFeatureMapping &mapping, QString *error);
    QString m_modelId;
    QString m_uvSetId;
    QString m_textureTargetId;
    QMap<QString, UVFeatureMapping> m_mappings;
};
} // namespace makeskin::uv
