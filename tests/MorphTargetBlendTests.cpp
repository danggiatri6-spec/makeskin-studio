#include "material/MorphTargetBlend.h"

#include <QCoreApplication>
#include <QDebug>
#include <cmath>
#include <limits>

static bool near(float a, float b)
{
    return std::abs(a - b) < 0.0001f;
}

static bool check(bool condition, const char *message)
{
    if (!condition) qCritical() << "FAILED:" << message;
    return condition;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QVector<QVector3D> base = {
        QVector3D(0.0f, 0.0f, 0.0f),
        QVector3D(1.0f, 0.0f, 0.0f),
        QVector3D(0.0f, 1.0f, 0.0f)
    };

    makeskin::MorphTargetChannel chest;
    chest.weight = 0.75f; // Halfway from neutral to increase.
    chest.increaseDeltas.insert(0, QVector3D(2.0f, 0.0f, 0.0f));

    makeskin::MorphTargetChannel back;
    back.weight = 0.25f; // Halfway from neutral to decrease.
    back.decreaseDeltas.insert(0, QVector3D(0.0f, 3.0f, 0.0f));

    makeskin::MorphTargetChannel neutral;
    neutral.weight = 0.5f;
    neutral.increaseDeltas.insert(1, QVector3D(0.0f, 100.0f, 0.0f));
    neutral.decreaseDeltas.insert(1, QVector3D(0.0f, -100.0f, 0.0f));

    QHash<QString, makeskin::MorphTargetChannel> channels;
    channels.insert("chest", chest);
    channels.insert("back", back);
    channels.insert("neutral", neutral);

    QHash<int, QVector3D> direct;
    direct.insert(2, QVector3D(0.0f, 0.0f, 4.0f));

    const auto result = makeskin::MorphTargetBlend::apply(base, direct, 0.5f, channels);
    if (!check(result.size() == 3, "result vertex count")) return 1;
    if (!check(near(result[0].x(), 1.0f), "chest increase contribution")) return 1;
    if (!check(near(result[0].y(), 1.5f), "back decrease contribution")) return 1;
    if (!check(near(result[1].y(), 0.0f), "neutral midpoint applies no deltas")) return 1;
    if (!check(near(result[2].z(), 2.0f), "direct target contribution")) return 1;
    if (!check(near(base[0].x(), 0.0f), "base positions remain unchanged")) return 1;

    const auto neutralResult = makeskin::MorphTargetBlend::apply(base, {}, 0.0f, {});
    if (!check(near(neutralResult[0].x(), base[0].x()) &&
               near(neutralResult[1].y(), base[1].y()), "empty channels preserve base mesh")) return 1;
    QHash<int, QVector3D> invalidDeltas;
    invalidDeltas.insert(0, QVector3D(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f));
    invalidDeltas.insert(1, QVector3D(0.0f, std::numeric_limits<float>::infinity(), 0.0f));
    const auto invalidResult = makeskin::MorphTargetBlend::apply(
        base, invalidDeltas, std::numeric_limits<float>::quiet_NaN(), {});
    if (!check(near(invalidResult[0].x(), base[0].x()) &&
               near(invalidResult[1].y(), base[1].y()),
               "non-finite weights and deltas are ignored")) return 1;

    makeskin::MorphTargetChannel invalidChannel;
    invalidChannel.weight = std::numeric_limits<float>::quiet_NaN();
    invalidChannel.increaseDeltas.insert(2, QVector3D(0.0f, 0.0f, 10.0f));
    QHash<QString, makeskin::MorphTargetChannel> invalidChannels;
    invalidChannels.insert("invalid", invalidChannel);
    const auto invalidChannelResult = makeskin::MorphTargetBlend::apply(
        base, {}, 0.0f, invalidChannels);
    if (!check(near(invalidChannelResult[2].z(), base[2].z()),
               "non-finite channel weight stays neutral")) return 1;

    const float maxFloat = std::numeric_limits<float>::max();
    const QVector<QVector3D> extremeBase = { QVector3D(maxFloat, 0.0f, 0.0f) };
    QHash<int, QVector3D> extremeDelta;
    extremeDelta.insert(0, QVector3D(maxFloat, 0.0f, 0.0f));
    const auto overflowResult = makeskin::MorphTargetBlend::apply(
        extremeBase, extremeDelta, 1.0f, {});
    if (!check(std::isfinite(overflowResult[0].x()) &&
               overflowResult[0].x() == maxFloat,
               "finite morph inputs that would overflow are ignored")) return 1;
    return 0;
}
