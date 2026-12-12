#include "BvhDocument.h"

#include <QFile>
#include <QFileInfo>
#include <QQuaternion>
#include <QRegularExpression>
#include <QStringList>
#include <QtMath>

#include <cmath>
#include <limits>
#include <utility>

namespace makeskin {
namespace {
QStringList tokenize(const QString &source)
{
    QStringList result;
    const QRegularExpression re(QStringLiteral(R"((\{|\}|[^\s{}]+))"));
    auto it = re.globalMatch(source);
    while (it.hasNext()) result.push_back(it.next().captured(1));
    return result;
}

bool number(const QString &token, double *value)
{
    bool ok = false;
    const double parsed = token.toDouble(&ok);
    if (!ok || !std::isfinite(parsed)) return false;
    *value = parsed;
    return true;
}

class Parser {
public:
    explicit Parser(QStringList tokens) : t(std::move(tokens)) {}

    bool parse(QVector<BvhDocument::Joint> *joints, QVector<QVector<double>> *frames,
               double *frameTime, int *channelCount, QString *error)
    {
        if (!word("HIERARCHY") || !word("ROOT")) return fail(error, "Expected HIERARCHY ROOT.");
        QString rootName;
        if (!take(&rootName) || rootName.isEmpty()) return fail(error, "Missing BVH root name.");
        if (!parseJoint(rootName, QString(), false, joints, channelCount, error)) return false;
        if (!word("MOTION") || !word("Frames:")) return fail(error, "Expected MOTION Frames:.");
        QString countToken;
        int count = 0;
        if (!take(&countToken)) return fail(error, "Missing frame count.");
        bool countOk = false;
        count = countToken.toInt(&countOk);
        if (!countOk || count < 1 || count > 1000000) return fail(error, "Invalid BVH frame count.");
        if (!word("Frame") || !word("Time:")) return fail(error, "Expected Frame Time:.");
        QString timeToken;
        if (!take(&timeToken) || !number(timeToken, frameTime) || *frameTime <= 0.0)
            return fail(error, "Invalid BVH frame time.");

        frames->clear();
        frames->reserve(count);
        for (int f = 0; f < count; ++f) {
            QVector<double> row;
            row.reserve(*channelCount);
            for (int c = 0; c < *channelCount; ++c) {
                QString token;
                double v = 0.0;
                if (!take(&token) || !number(token, &v))
                    return fail(error, "BVH motion data is truncated or contains a non-finite value.");
                row.push_back(v);
            }
            frames->push_back(std::move(row));
        }
        if (pos != t.size()) return fail(error, "Unexpected tokens after BVH motion frames.");
        return true;
    }

private:
    bool take(QString *out) {
        if (pos >= t.size()) return false;
        *out = t[pos++];
        return true;
    }
    bool word(const QString &expected) {
        if (pos >= t.size() || t[pos] != expected) return false;
        ++pos;
        return true;
    }
    bool fail(QString *error, const char *message) {
        if (error) *error = QString::fromLatin1(message) + QStringLiteral(" Token index: %1").arg(pos);
        return false;
    }
    bool parseJoint(const QString &name, const QString &parent, bool endSite,
                    QVector<BvhDocument::Joint> *joints, int *channelCount, QString *error)
    {
        if (name != QStringLiteral("End Site")) {
            for (const auto &joint : *joints)
                if (joint.name == name) return fail(error, "Duplicate BVH joint name.");
        }
        if (!word("{") || !word("OFFSET")) return fail(error, "Expected joint opening brace and OFFSET.");
        QString x, y, z;
        BvhDocument::Joint joint;
        joint.name = name;
        joint.parent = parent;
        joint.endSite = endSite;
        double dx, dy, dz;
        if (!take(&x) || !take(&y) || !take(&z) ||
            !number(x, &dx) || !number(y, &dy) || !number(z, &dz))
            return fail(error, "Invalid BVH OFFSET.");
        joint.offset = QVector3D(float(dx), float(dy), float(dz));
        if (!endSite) {
            if (!word("CHANNELS")) return fail(error, "Expected CHANNELS declaration.");
            QString nToken;
            int n = 0;
            if (!take(&nToken)) return fail(error, "Missing channel count.");
            bool ok = false;
            n = nToken.toInt(&ok);
            if (!ok || n < 0 || n > 6) return fail(error, "Invalid BVH channel count.");
            static const QStringList allowed = {
                "Xposition", "Yposition", "Zposition", "Xrotation", "Yrotation", "Zrotation"
            };
            for (int i = 0; i < n; ++i) {
                QString channel;
                if (!take(&channel) || !allowed.contains(channel) || joint.channels.contains(channel))
                    return fail(error, "Unsupported or duplicate BVH channel.");
                joint.channels.push_back(channel);
            }
            *channelCount += n;
            joints->push_back(joint);
        }
        while (pos < t.size() && t[pos] != "}") {
            if (word("JOINT")) {
                QString child;
                if (!take(&child) || !parseJoint(child, name, false, joints, channelCount, error))
                    return false;
            } else if (word("End")) {
                if (!word("Site") || !parseJoint(QStringLiteral("End Site"), name, true,
                                                  joints, channelCount, error)) return false;
            } else {
                return fail(error, "Unexpected token inside BVH joint.");
            }
        }
        if (!word("}")) return fail(error, "Missing BVH closing brace.");
        return true;
    }

    QStringList t;
    int pos = 0;
};
}

bool BvhDocument::loadFromFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("Cannot open BVH file: %1").arg(path);
        return false;
    }
    const QFileInfo info(path);
    if (!loadFromData(file.readAll(), error)) return false;
    m_sourceName = info.completeBaseName();
    return true;
}

bool BvhDocument::loadFromData(const QByteArray &data, QString *error)
{
    const QString source = QString::fromUtf8(data);
    Parser parser(tokenize(source));
    QVector<Joint> joints;
    QVector<QVector<double>> frames;
    double frameTime = 0.0;
    int channelCount = 0;
    if (!parser.parse(&joints, &frames, &frameTime, &channelCount, error)) return false;
    m_joints = std::move(joints);
    m_frames = std::move(frames);
    m_frameTime = frameTime;
    m_channelCount = channelCount;
    m_sourceName.clear();
    if (error) error->clear();
    return true;
}

bool BvhDocument::sampleLocalTransforms(double timeSeconds, bool loop,
                                         QHash<QString, QMatrix4x4> *transforms,
                                         QString *error) const
{
    if (!transforms || m_frames.isEmpty() || m_joints.isEmpty() ||
        !std::isfinite(timeSeconds) || m_frameTime <= 0.0) {
        if (error) *error = QStringLiteral("BVH clip or output is invalid.");
        return false;
    }
    const double clipDuration = duration();
    double t = timeSeconds;
    if (loop && clipDuration > 0.0) {
        t = std::fmod(t, clipDuration);
        if (t < 0.0) t += clipDuration;
    } else {
        t = qBound(0.0, t, clipDuration);
    }
    const double framePosition = t / m_frameTime;
    const int first = qBound(0, int(std::floor(framePosition)), m_frames.size() - 1);
    const int second = qMin(first + 1, m_frames.size() - 1);
    const float alpha = float(framePosition - first);
    QHash<QString, QMatrix4x4> result;
    int channelOffset = 0;
    for (const Joint &joint : m_joints) {
        QVector3D translation = joint.offset;
        QVector3D positionA, positionB;
        QQuaternion rotationA, rotationB;
        for (const QString &channel : joint.channels) {
            const double a = m_frames[first][channelOffset];
            const double b = m_frames[second][channelOffset];
            ++channelOffset;
            if (channel.endsWith("position")) {
                const int axis = channel[0] == 'X' ? 0 : (channel[0] == 'Y' ? 1 : 2);
                if (axis == 0) { positionA.setX(float(a)); positionB.setX(float(b)); }
                else if (axis == 1) { positionA.setY(float(a)); positionB.setY(float(b)); }
                else { positionA.setZ(float(a)); positionB.setZ(float(b)); }
            } else {
                const int axis = channel[0] == 'X' ? 0 : (channel[0] == 'Y' ? 1 : 2);
                QVector3D direction;
                if (axis == 0) direction.setX(1.0f);
                else if (axis == 1) direction.setY(1.0f);
                else direction.setZ(1.0f);
                rotationA = rotationA * QQuaternion::fromAxisAndAngle(direction, float(a));
                rotationB = rotationB * QQuaternion::fromAxisAndAngle(direction, float(b));
            }
        }
        translation += positionA * (1.0f - alpha) + positionB * alpha;
        QMatrix4x4 matrix;
        matrix.translate(translation);
        matrix.rotate(QQuaternion::slerp(rotationA.normalized(), rotationB.normalized(), alpha));
        result.insert(joint.name, matrix);
    }
    *transforms = std::move(result);
    if (error) error->clear();
    return true;
}

} // namespace makeskin
