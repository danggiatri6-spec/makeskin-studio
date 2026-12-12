#include "SkeletonDocument.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QQuaternion>
#include <QtMath>

#include <cmath>
#include <functional>

namespace makeskin {
namespace {
bool readVector3(const QJsonValue &value, QVector3D *out)
{
    if (!out || !value.isArray()) return false;
    const QJsonArray a = value.toArray();
    if (a.size() != 3 || !a[0].isDouble() || !a[1].isDouble() || !a[2].isDouble())
        return false;
    const double x=a[0].toDouble(), y=a[1].toDouble(), z=a[2].toDouble();
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    *out = QVector3D(float(x), float(y), float(z));
    return true;
}

QMatrix4x4 boneFrame(const QVector3D &head, const QVector3D &tail, float roll)
{
    const QVector3D direction = tail - head;
    QQuaternion orientation = QQuaternion::rotationTo(QVector3D(0, 1, 0), direction.normalized());
    if (std::abs(roll) > 1e-7f)
        orientation = orientation * QQuaternion::fromAxisAndAngle(0, 1, 0,
                                                                  qRadiansToDegrees(roll));
    QMatrix4x4 result;
    result.translate(head);
    result.rotate(orientation);
    return result;
}
}

bool SkeletonDocument::loadFromFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open MPFB rig file: %1").arg(path);
        return false;
    }
    return loadFromJson(file.readAll(), error);
}

bool SkeletonDocument::loadFromJson(const QByteArray &json, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid MPFB rig JSON: %1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = document.object();
    if (root.contains(QStringLiteral("joints"))) {
        if (error) *error = QStringLiteral("Legacy .mhskel joint files are not MPFB rig definitions.");
        return false;
    }
    QJsonObject definitions;
    if (root.value(QStringLiteral("bones")).isObject()) {
        definitions = root.value(QStringLiteral("bones")).toObject();
        const int version = root.value(QStringLiteral("version")).toInt(-1);
        if (version != 100 && version != 110) {
            if (error) *error = QStringLiteral("Unsupported MPFB rig version (expected 100 or 110).");
            return false;
        }
        if (root.value(QStringLiteral("is_subrig")).toBool(false)) {
            if (error) *error = QStringLiteral("Sub-rigs require a parent rig and are not loadable standalone.");
            return false;
        }
    } else {
        // MPFB2's bundled rig.default.json uses the legacy top-level bone map.
        definitions = root;
        definitions.remove(QStringLiteral("version"));
        definitions.remove(QStringLiteral("is_subrig"));
        definitions.remove(QStringLiteral("scale_factor"));
        definitions.remove(QStringLiteral("extra_bones"));
        definitions.remove(QStringLiteral("rigify_ui"));
        definitions.remove(QStringLiteral("collections"));
    }
    if (definitions.isEmpty()) {
        if (error) *error = QStringLiteral("MPFB rig contains no bone definitions.");
        return false;
    }

    QVector<Bone> parsed;
    QHash<QString, int> indices;
    for (auto it=definitions.begin(); it!=definitions.end(); ++it) {
        if (!it.value().isObject()) {
            if (error) *error = QStringLiteral("Bone '%1' definition must be an object.").arg(it.key());
            return false;
        }
        const QJsonObject object=it.value().toObject();
        const QJsonObject head=object.value(QStringLiteral("head")).toObject();
        const QJsonObject tail=object.value(QStringLiteral("tail")).toObject();
        Bone bone;
        bone.name=it.key();
        bone.parent=object.value(QStringLiteral("parent")).toString();
        if (!head.contains(QStringLiteral("default_position")) ||
            !tail.contains(QStringLiteral("default_position")) ||
            !readVector3(head.value(QStringLiteral("default_position")),&bone.head) ||
            !readVector3(tail.value(QStringLiteral("default_position")),&bone.tail)) {
            if (error) *error = QStringLiteral("Bone '%1' requires finite head/tail default_position vectors.")
                                    .arg(bone.name);
            return false;
        }
        if ((bone.tail-bone.head).lengthSquared() < 1e-12f) {
            if (error) *error = QStringLiteral("Bone '%1' has zero length.").arg(bone.name);
            return false;
        }
        const QJsonValue rollValue=object.value(QStringLiteral("roll"));
        if (!rollValue.isDouble() || !std::isfinite(rollValue.toDouble())) {
            if (error) *error = QStringLiteral("Bone '%1' has an invalid roll.").arg(bone.name);
            return false;
        }
        bone.roll=float(rollValue.toDouble());
        if (indices.contains(bone.name)) {
            if (error) *error = QStringLiteral("Duplicate bone name '%1'.").arg(bone.name);
            return false;
        }
        indices.insert(bone.name,parsed.size());
        parsed.push_back(bone);
    }

    m_bones=std::move(parsed);
    m_indices=std::move(indices);
    if (!buildBindHierarchy(error)) {
        m_bones.clear();
        m_indices.clear();
        return false;
    }
    if (error) error->clear();
    return true;
}

bool SkeletonDocument::buildBindHierarchy(QString *error)
{
    QVector<int> state(m_bones.size(),0);
    std::function<bool(int)> visit = [&](int index) {
        if (state[index]==2) return true;
        if (state[index]==1) {
            if (error) *error=QStringLiteral("Cycle detected in MPFB bone hierarchy at '%1'.")
                                  .arg(m_bones[index].name);
            return false;
        }
        state[index]=1;
        Bone &bone=m_bones[index];
        QMatrix4x4 world=boneFrame(bone.head,bone.tail,bone.roll);
        if (!bone.parent.isEmpty()) {
            const int parentIndex=m_indices.value(bone.parent,-1);
            if (parentIndex<0) {
                if (error) *error=QStringLiteral("Bone '%1' references missing parent '%2'.")
                                      .arg(bone.name,bone.parent);
                return false;
            }
            if (!visit(parentIndex)) return false;
            bool invertible=false;
            const QMatrix4x4 parentInverse=m_bones[parentIndex].bindGlobal.inverted(&invertible);
            if (!invertible) {
                if (error) *error=QStringLiteral("Parent bind matrix for '%1' is singular.").arg(bone.name);
                return false;
            }
            bone.bindLocal=parentInverse*world;
        } else {
            bone.bindLocal=world;
        }
        bone.bindGlobal=world;
        bool invertible=false;
        bone.inverseBindGlobal=world.inverted(&invertible);
        if (!invertible) {
            if (error) *error=QStringLiteral("Bind matrix for '%1' is singular.").arg(bone.name);
            return false;
        }
        state[index]=2;
        return true;
    };
    for (int i=0;i<m_bones.size();++i)
        if (!visit(i)) return false;
    return true;
}

bool SkeletonDocument::buildSkinningMatrices(
    const QHash<QString,QMatrix4x4> &localPose,
    QHash<QString,QMatrix4x4> *matrices, QString *error) const
{
    if (!matrices) {
        if (error) *error=QStringLiteral("Skinning matrix output is null.");
        return false;
    }
    if (m_bones.isEmpty()) {
        if (error) *error=QStringLiteral("Cannot evaluate an empty skeleton.");
        return false;
    }
    for (auto it=localPose.cbegin();it!=localPose.cend();++it) {
        if (!m_indices.contains(it.key())) {
            if (error) *error=QStringLiteral("Pose contains unknown bone '%1'.").arg(it.key());
            return false;
        }
        const float *values=it.value().constData();
        for (int i=0;i<16;++i) {
            if (!std::isfinite(values[i])) {
                if (error) *error=QStringLiteral("Pose matrix for bone '%1' contains non-finite values.")
                                      .arg(it.key());
                return false;
            }
        }
    }
    QHash<QString,QMatrix4x4> globals;
    QHash<QString,QMatrix4x4> result;
    QVector<int> state(m_bones.size(),0);
    std::function<bool(int)> visit = [&](int index) {
        if (state[index]==2) return true;
        if (state[index]==1) {
            if (error) *error=QStringLiteral("Cycle encountered while evaluating skeleton.");
            return false;
        }
        state[index]=1;
        const Bone &bone=m_bones[index];
        const QMatrix4x4 local=localPose.value(bone.name,bone.bindLocal);
        QMatrix4x4 global=local;
        if (!bone.parent.isEmpty()) {
            const int parentIndex=m_indices.value(bone.parent,-1);
            if (parentIndex<0 || !visit(parentIndex)) return false;
            global=globals.value(bone.parent)*local;
        }
        globals.insert(bone.name,global);
        result.insert(bone.name,global*bone.inverseBindGlobal);
        state[index]=2;
        return true;
    };
    for (int i=0;i<m_bones.size();++i)
        if (!visit(i)) return false;
    *matrices=std::move(result);
    if (error) error->clear();
    return true;
}

} // namespace makeskin
