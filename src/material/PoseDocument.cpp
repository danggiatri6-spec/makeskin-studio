#include "PoseDocument.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QQuaternion>
#include <QStringList>
#include <QtMath>

#include <cmath>
#include <utility>

namespace makeskin {
namespace {
bool readFiniteVector(const QJsonValue &value, int expected, QVector<float> *out)
{
    if (!out || !value.isArray()) return false;
    const QJsonArray array=value.toArray();
    if (array.size()!=expected) return false;
    QVector<float> parsed;
    parsed.reserve(expected);
    for (const QJsonValue &item : array) {
        if (!item.isDouble() || !std::isfinite(item.toDouble())) return false;
        parsed.push_back(float(item.toDouble()));
    }
    *out=std::move(parsed);
    return true;
}

bool validMode(const QString &mode)
{
    static const QStringList modes{
        QStringLiteral("XYZ"),QStringLiteral("XZY"),QStringLiteral("YXZ"),
        QStringLiteral("YZX"),QStringLiteral("ZXY"),QStringLiteral("ZYX"),
        QStringLiteral("QUATERNION"),QStringLiteral("AXIS_ANGLE")
    };
    return modes.contains(mode);
}

QQuaternion rotationFromValues(const QString &mode,const QVector<float> &v)
{
    if (mode==QStringLiteral("QUATERNION"))
        return QQuaternion(v[0],v[1],v[2],v[3]).normalized();
    if (mode==QStringLiteral("AXIS_ANGLE")) {
        const QVector3D axis(v[1],v[2],v[3]);
        if (axis.lengthSquared()<1e-12f) return QQuaternion();
        return QQuaternion::fromAxisAndAngle(axis.normalized(),qRadiansToDegrees(v[0]));
    }
    QQuaternion result;
    for (QChar axis : mode) {
        const int index=axis=='X'?0:(axis=='Y'?1:2);
        QVector3D vector;
        if(index==0) vector.setX(1.0f);
        else if(index==1) vector.setY(1.0f);
        else vector.setZ(1.0f);
        result=result*QQuaternion::fromAxisAndAngle(vector,qRadiansToDegrees(v[index]));
    }
    return result.normalized();
}
}

bool PoseDocument::loadFromFile(const QString &path,QString *error)
{
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) {
        if(error)*error=QStringLiteral("Cannot open MPFB pose file: %1").arg(path);
        return false;
    }
    return loadFromJson(file.readAll(),error);
}

bool PoseDocument::loadFromJson(const QByteArray &json,QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document=QJsonDocument::fromJson(json,&parseError);
    if(parseError.error!=QJsonParseError::NoError || !document.isObject()) {
        if(error)*error=QStringLiteral("Invalid MPFB pose JSON: %1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject root=document.object();
    const QString skeletonType=root.value(QStringLiteral("skeleton_type")).toString();
    const QJsonValue rotationsValue=root.value(QStringLiteral("bone_rotations"));
    const QJsonValue translationsValue=root.value(QStringLiteral("bone_translations"));
    const QJsonValue ikValue=root.value(QStringLiteral("has_ik_bones"));
    const QJsonValue spineValue=root.value(QStringLiteral("original_spine_length"));
    const QJsonValue shoulderValue=root.value(QStringLiteral("original_shoulder_width"));
    if(skeletonType.isEmpty() || !rotationsValue.isObject() || !translationsValue.isObject() ||
       !ikValue.isBool() || !spineValue.isDouble() || !shoulderValue.isDouble() ||
       !std::isfinite(spineValue.toDouble()) || !std::isfinite(shoulderValue.toDouble()) ||
       spineValue.toDouble()<0.0 || shoulderValue.toDouble()<0.0) {
        if(error)*error=QStringLiteral("MPFB pose is missing required metadata or contains invalid scale values.");
        return false;
    }

    QHash<QString,Rotation> rotations;
    if (root.contains(QStringLiteral("bone_rotation_modes")) &&
        !root.value(QStringLiteral("bone_rotation_modes")).isObject()) {
        if(error)*error=QStringLiteral("bone_rotation_modes must be an object when present.");
        return false;
    }
    const QJsonObject modes=root.value(QStringLiteral("bone_rotation_modes")).toObject();
    const QJsonObject rotationObject=rotationsValue.toObject();
    for(auto it=rotationObject.begin();it!=rotationObject.end();++it) {
        QVector<float> values;
        if(!it.value().isArray()) {
            if(error)*error=QStringLiteral("Rotation for bone '%1' must be an array.").arg(it.key());
            return false;
        }
        const int count=it.value().toArray().size();
        if(count!=3 && count!=4) {
            if(error)*error=QStringLiteral("Rotation for bone '%1' must have 3 or 4 values.").arg(it.key());
            return false;
        }
        if(!readFiniteVector(it.value(),count,&values)) {
            if(error)*error=QStringLiteral("Rotation for bone '%1' contains invalid values.").arg(it.key());
            return false;
        }
        const QString mode=modes.value(it.key()).toString(count==3?QStringLiteral("XYZ"):QStringLiteral("QUATERNION")).toUpper();
        if(!validMode(mode) || (mode==QStringLiteral("QUATERNION") && count!=4) ||
           (mode==QStringLiteral("AXIS_ANGLE") && count!=4) ||
           (mode!=QStringLiteral("QUATERNION") && mode!=QStringLiteral("AXIS_ANGLE") && count!=3)) {
            if(error)*error=QStringLiteral("Rotation mode '%1' does not match bone '%2' values.")
                                .arg(mode,it.key());
            return false;
        }
        if(mode==QStringLiteral("QUATERNION")) {
            const float norm=values[0]*values[0]+values[1]*values[1]+values[2]*values[2]+values[3]*values[3];
            if(norm<1e-12f) {
                if(error)*error=QStringLiteral("Quaternion for bone '%1' has zero length.").arg(it.key());
                return false;
            }
        }
        if(mode==QStringLiteral("AXIS_ANGLE") &&
           QVector3D(values[1],values[2],values[3]).lengthSquared()<1e-12f &&
           qAbs(values[0])>1e-6f) {
            if(error)*error=QStringLiteral("Axis-angle rotation for bone '%1' has a zero axis.").arg(it.key());
            return false;
        }
        rotations.insert(it.key(),Rotation{mode,values});
    }

    QHash<QString,QVector3D> translations;
    const QJsonObject translationObject=translationsValue.toObject();
    for(auto it=translationObject.begin();it!=translationObject.end();++it) {
        QVector<float> values;
        if(!readFiniteVector(it.value(),3,&values)) {
            if(error)*error=QStringLiteral("Translation for bone '%1' must contain three finite values.").arg(it.key());
            return false;
        }
        translations.insert(it.key(),QVector3D(values[0],values[1],values[2]));
    }

    m_skeletonType=skeletonType;
    m_rotations=std::move(rotations);
    m_translations=std::move(translations);
    m_hasIkBones=ikValue.toBool();
    m_originalSpineLength=float(spineValue.toDouble());
    m_originalShoulderWidth=float(shoulderValue.toDouble());
    if(error)error->clear();
    return true;
}

bool PoseDocument::buildLocalPose(const SkeletonDocument &skeleton,
                                  QHash<QString,QMatrix4x4> *localPose,
                                  float spineLengthScale,float shoulderWidthScale,
                                  QString *error) const
{
    if(!localPose || !std::isfinite(spineLengthScale) || !std::isfinite(shoulderWidthScale) ||
       spineLengthScale<=0.0f || shoulderWidthScale<=0.0f) {
        if(error)*error=QStringLiteral("Pose output and positive finite scale corrections are required.");
        return false;
    }
    QHash<QString,QMatrix4x4> result;
    for(auto it=m_rotations.cbegin();it!=m_rotations.cend();++it) {
        if(!skeleton.contains(it.key())) {
            if(error)*error=QStringLiteral("Pose references unknown skeleton bone '%1'.").arg(it.key());
            return false;
        }
    }
    for(auto it=m_translations.cbegin();it!=m_translations.cend();++it) {
        if(!skeleton.contains(it.key())) {
            if(error)*error=QStringLiteral("Pose references unknown skeleton bone '%1'.").arg(it.key());
            return false;
        }
    }
    for(const SkeletonDocument::Bone &bone:skeleton.bones()) {
        const auto rotation=m_rotations.constFind(bone.name);
        const auto translation=m_translations.constFind(bone.name);
        if(rotation==m_rotations.cend() && translation==m_translations.cend()) continue;
        QMatrix4x4 basis;
        if(translation!=m_translations.cend()) {
            const QVector3D t=translation.value();
            const float xyScale=m_originalShoulderWidth>0.0f?shoulderWidthScale:1.0f;
            const float zScale=m_originalSpineLength>0.0f?spineLengthScale:1.0f;
            basis.translate(t.x()*xyScale,t.y()*xyScale,t.z()*zScale);
        }
        if(rotation!=m_rotations.cend())
            basis.rotate(rotationFromValues(rotation->mode,rotation->values));
        result.insert(bone.name,bone.bindLocal*basis);
    }
    *localPose=std::move(result);
    if(error)error->clear();
    return true;
}

} // namespace makeskin
