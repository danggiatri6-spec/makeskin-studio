#include "MacroTargetStack.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QPair>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace makeskin {
namespace {

struct Component {
    QString name;
    float weight = 0.0f;
};

float rounded4(float value)
{
    return std::round(value * 10000.0f) / 10000.0f;
}

QVector<Component> interpolate(const QJsonObject &config,
                               const QString &macroName,
                               float value)
{
    QVector<Component> result;
    const QJsonObject macro = config.value("macrotargets").toObject()
                                  .value(macroName).toObject();
    const QJsonArray parts = macro.value("parts").toArray();
    value = qBound(0.0f, value, 1.0f);
    for (const QJsonValue &partValue : parts) {
        const QJsonObject part = partValue.toObject();
        const float lowest = float(part.value("lowest").toDouble());
        const float highest = float(part.value("highest").toDouble());
        if (!(value > lowest && value < highest) || highest <= lowest)
            continue;
        const float pct = (value - lowest) / (highest - lowest);
        const float lowWeight = rounded4(1.0f - pct);
        const float highWeight = rounded4(pct);
        const QString low = part.value("low").toString();
        const QString high = part.value("high").toString();
        if (!low.isEmpty()) result.append({low, lowWeight});
        if (!high.isEmpty()) result.append({high, highWeight});
    }
    return result;
}

void append(QVector<WeightedMorphTarget> &out, const QString &name,
            float weight, float cutoff)
{
    if (!name.isEmpty() && weight > cutoff)
        out.append({name, weight});
}

} // namespace

QVector<WeightedMorphTarget> MacroTargetStack::calculate(
    const QJsonObject &macroConfig,
    const MacroPhenotype &p,
    float cutoff)
{
    QVector<WeightedMorphTarget> result;
    const auto gender = interpolate(macroConfig, "gender", p.gender);
    const auto age = interpolate(macroConfig, "age", p.age);
    const auto muscle = interpolate(macroConfig, "muscle", p.muscle);
    const auto weight = interpolate(macroConfig, "weight", p.weight);
    const auto proportions = interpolate(macroConfig, "proportions", p.proportions);
    const auto height = interpolate(macroConfig, "height", p.height);
    const auto cupsize = interpolate(macroConfig, "cupsize", p.cupsize);
    const auto firmness = interpolate(macroConfig, "firmness", p.firmness);

    // MPFB2 race-gender-age targets.
    const QVector<QPair<QString, float>> races = {
        {"asian", p.asian}, {"caucasian", p.caucasian}, {"african", p.african}
    };
    for (const auto &race : races) {
        if (race.second <= 0.0001f) continue;
        for (const auto &a : age)
            for (const auto &g : gender)
                if (g.name != "universal")
                    append(result, "macrodetails/" + race.first + "-" + g.name + "-" + a.name,
                           race.second * g.weight * a.weight, cutoff);
    }

    // Universal gender-age-muscle-weight targets.
    for (const auto &g : gender)
        for (const auto &a : age)
            for (const auto &m : muscle)
                for (const auto &w : weight)
                    append(result, "macrodetails/universal-" + g.name + "-" + a.name +
                                   "-" + m.name + "-" + w.name,
                           g.weight * a.weight * m.weight * w.weight, cutoff);

    // Height targets are a separate target family.
    for (const auto &g : gender)
        for (const auto &a : age)
            for (const auto &m : muscle)
                for (const auto &w : weight)
                    for (const auto &h : height)
                        append(result, "macrodetails/height/" + g.name + "-" + a.name +
                                       "-" + m.name + "-" + w.name + "-" + h.name,
                               g.weight * a.weight * m.weight * w.weight * h.weight, cutoff);

    // MPFB2 breast targets are female-only and exclude baby and the neutral average pair.
    for (const auto &g : gender) {
        if (g.name != "female") continue;
        for (const auto &a : age)
            for (const auto &m : muscle)
                for (const auto &w : weight)
                    for (const auto &cup : cupsize)
                        for (const auto &firm : firmness) {
                            const QString name = "breast/female-" + a.name + "-" + m.name +
                                                 "-" + w.name + "-" + cup.name + "-" + firm.name;
                            if (name.contains("averagecup-averagefirmness") ||
                                name.contains("-baby-") || name.contains("_baby_"))
                                continue;
                            append(result, name, a.weight * m.weight * w.weight *
                                                 cup.weight * firm.weight, cutoff);
                        }
    }

    // Proportion targets exclude baby combinations (no such files are shipped).
    for (const auto &g : gender)
        for (const auto &a : age)
            for (const auto &m : muscle)
                for (const auto &w : weight)
                    for (const auto &prop : proportions) {
                        const QString name = "macrodetails/proportions/" + g.name + "-" +
                                             a.name + "-" + m.name + "-" + w.name + "-" + prop.name;
                        if (name.contains("-baby-") || name.contains("_baby_"))
                            continue;
                        append(result, name, g.weight * a.weight * m.weight *
                                             w.weight * prop.weight, cutoff);
                    }
    return result;
}

} // namespace makeskin
