#include "UVFeatureMappingProfile.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QtGlobal>
#include <cmath>
namespace makeskin::uv {
namespace {
bool validRect(const QRectF &r) {
    return std::isfinite(r.x()) && std::isfinite(r.y()) && std::isfinite(r.width()) &&
           std::isfinite(r.height()) && r.width() > 0.0 && r.height() > 0.0 &&
           r.x() >= 0.0 && r.y() >= 0.0 && r.right() <= 1.0 && r.bottom() <= 1.0;
}
QJsonObject rectToJson(const QRectF &r) {
    return {{"x",r.x()},{"y",r.y()},{"width",r.width()},{"height",r.height()}};
}
bool rectFromJson(const QJsonValue &v, QRectF *r) {
    if (!r || !v.isObject()) return false;
    const auto o=v.toObject();
    *r=QRectF(o.value("x").toDouble(qQNaN()),o.value("y").toDouble(qQNaN()),
              o.value("width").toDouble(qQNaN()),o.value("height").toDouble(qQNaN()));
    return validRect(*r);
}
}
void UVFeatureMappingProfile::setTargetBinding(const QString &modelId, const QString &uvSetId, const QString &textureTargetId) {
    m_modelId=modelId.trimmed(); m_uvSetId=uvSetId.trimmed(); m_textureTargetId=textureTargetId.trimmed();
}
bool UVFeatureMappingProfile::validate(const UVFeatureMapping &m, QString *error) {
    const bool sym=m.symmetry==FeatureSymmetryMode::LinkedMirror ||
                   m.symmetry==FeatureSymmetryMode::Independent;
    if (m.featureId.trimmed().isEmpty() || !validRect(m.photoSourceRect) ||
        !validRect(m.uvAnchorRect) || !std::isfinite(m.scaleX) || !std::isfinite(m.scaleY) ||
        !std::isfinite(m.offsetX) || !std::isfinite(m.offsetY) ||
        !std::isfinite(m.rotationDegrees) || !std::isfinite(m.featherFraction) ||
        m.scaleX<0.1 || m.scaleX>5.0 || m.scaleY<0.1 || m.scaleY>5.0 ||
        std::abs(m.offsetX)>1.0 || std::abs(m.offsetY)>1.0 ||
        std::abs(m.rotationDegrees)>180.0 || m.featherFraction<0.0 ||
        m.featherFraction>0.5 || !sym) {
        if(error) *error="Feature mapping contains invalid IDs, rectangles, or transform values.";
        return false;
    }
    return true;
}
bool UVFeatureMappingProfile::add(const UVFeatureMapping &m, QString *error) {
    if(!validate(m,error)) return false;
    if(m_mappings.contains(m.featureId)) { if(error)*error="Feature mapping ID already exists."; return false; }
    m_mappings.insert(m.featureId,m); return true;
}
bool UVFeatureMappingProfile::update(const UVFeatureMapping &m, QString *error) {
    if(!validate(m,error)) return false;
    if(!m_mappings.contains(m.featureId)) { if(error)*error="Feature mapping ID does not exist."; return false; }
    m_mappings.insert(m.featureId,m); return true;
}
bool UVFeatureMappingProfile::contains(const QString &id) const { return m_mappings.contains(id); }
UVFeatureMapping UVFeatureMappingProfile::mapping(const QString &id) const { return m_mappings.value(id); }
QRectF UVFeatureMappingProfile::destinationRect(const QString &id, QString *error) const {
    const auto it=m_mappings.constFind(id);
    if(it==m_mappings.cend()) { if(error)*error=QString("No UV feature mapping exists for '%1'.").arg(id); return {}; }
    const auto &m=it.value();
    const QPointF center(m.uvAnchorRect.center().x()+m.offsetX,m.uvAnchorRect.center().y()+m.offsetY);
    const QSizeF size(m.uvAnchorRect.width()*m.scaleX,m.uvAnchorRect.height()*m.scaleY);
    const QRectF rect(center.x()-size.width()/2.0,center.y()-size.height()/2.0,size.width(),size.height());
    if(rect.isEmpty() || rect.left()<0.0 || rect.top()<0.0 || rect.right()>1.0 || rect.bottom()>1.0) {
        if(error)*error=QString("Transformed UV region for '%1' extends outside the texture.").arg(id);
        return {};
    }
    return rect;
}
QJsonObject UVFeatureMappingProfile::toJson() const {
    QJsonArray features;
    for(auto it=m_mappings.cbegin();it!=m_mappings.cend();++it) {
        const auto &m=it.value();
        features.append(QJsonObject{{"featureId",m.featureId},{"photoSourceRect",rectToJson(m.photoSourceRect)},
          {"uvAnchorRect",rectToJson(m.uvAnchorRect)},{"scaleX",m.scaleX},{"scaleY",m.scaleY},
          {"offsetX",m.offsetX},{"offsetY",m.offsetY},{"rotationDegrees",m.rotationDegrees},
          {"featherFraction",m.featherFraction},
          {"symmetry",m.symmetry==FeatureSymmetryMode::LinkedMirror?"linked-mirror":"independent"}});
    }
    return {{"schemaVersion",CurrentSchemaVersion},{"profileType","make-skin-uv-feature-mapping"},
            {"modelId",m_modelId},{"uvSetId",m_uvSetId},{"textureTargetId",m_textureTargetId},
            {"features",features}};
}
bool UVFeatureMappingProfile::fromJson(const QJsonObject &json, UVFeatureMappingProfile *profile, QString *error) {
    if(!profile || json.value("schemaVersion").toInt(-1)!=CurrentSchemaVersion ||
       json.value("profileType").toString()!="make-skin-uv-feature-mapping" ||
       !json.value("features").isArray() ||
       json.value("modelId").toString().trimmed().isEmpty() ||
       json.value("uvSetId").toString().trimmed().isEmpty() ||
       json.value("textureTargetId").toString().trimmed().isEmpty()) {
        if(error)*error="Unsupported or malformed UV feature mapping profile."; return false;
    }
    UVFeatureMappingProfile parsed;
    parsed.setTargetBinding(json.value("modelId").toString(), json.value("uvSetId").toString(),
                            json.value("textureTargetId").toString());
    for(const auto &v:json.value("features").toArray()) {
        if(!v.isObject()){if(error)*error="Feature mapping entry must be an object.";return false;}
        const auto o=v.toObject(); UVFeatureMapping m; m.featureId=o.value("featureId").toString();
        if(!rectFromJson(o.value("photoSourceRect"),&m.photoSourceRect) ||
           !rectFromJson(o.value("uvAnchorRect"),&m.uvAnchorRect)) {
            if(error)*error="Feature mapping rectangles are missing or invalid."; return false;
        }
        m.scaleX=o.value("scaleX").toDouble(qQNaN()); m.scaleY=o.value("scaleY").toDouble(qQNaN());
        m.offsetX=o.value("offsetX").toDouble(qQNaN()); m.offsetY=o.value("offsetY").toDouble(qQNaN());
        m.rotationDegrees=o.value("rotationDegrees").toDouble(qQNaN());
        m.featherFraction=o.value("featherFraction").toDouble(qQNaN());
        const QString symmetry=o.value("symmetry").toString();
        if(symmetry=="linked-mirror")m.symmetry=FeatureSymmetryMode::LinkedMirror;
        else if(symmetry=="independent")m.symmetry=FeatureSymmetryMode::Independent;
        else {if(error)*error="Unknown feature symmetry mode.";return false;}
        if(!parsed.add(m,error))return false;
    }
    *profile=parsed; return true;
}
} // namespace makeskin::uv
