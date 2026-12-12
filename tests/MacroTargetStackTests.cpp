#include "material/MacroTargetStack.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QDebug>
#include <cmath>

static bool check(bool value, const char *message)
{
    if (!value) qCritical() << "FAILED:" << message;
    return value;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QJsonObject macros;
    const QStringList names = {"gender", "age", "muscle", "weight",
                               "proportions", "height", "cupsize", "firmness"};
    for (const QString &name : names) {
        const QString low = name == "gender" ? "female" : "low";
        const QString high = name == "gender" ? "male" : "high";
        QJsonObject part{{"lowest", -0.01}, {"highest", 1.01},
                         {"low", low}, {"high", high}};
        macros.insert(name, QJsonObject{{"label", name},
                                        {"parts", QJsonArray{part}}});
    }
    // MPFB2 deliberately leaves the average-height dead band without targets.
    macros.insert("height", QJsonObject{{"label", "height"}, {"parts", QJsonArray{
        QJsonObject{{"lowest", -0.01}, {"highest", 0.49}, {"low", "low"}, {"high", "high"}},
        QJsonObject{{"lowest", 0.51}, {"highest", 1.01}, {"low", "low"}, {"high", "high"}}
    }}});
    const QJsonObject config{{"macrotargets", macros}};
    makeskin::MacroPhenotype phenotype;
    phenotype.height = 0.25f;
    // Real endpoint values must be included in the first and last intervals.
    makeskin::MacroPhenotype atLow = phenotype;
    atLow.gender = 0.0f;
    const auto lowStack = makeskin::MacroTargetStack::calculate(config, atLow, 0.0f);
    bool hasLowFemale = false;
    for (const auto &entry : lowStack)
        hasLowFemale |= entry.name == "macrodetails/universal-female-low-low-low";
    if (!check(hasLowFemale, "lowest macro endpoint is included")) return 1;

    makeskin::MacroPhenotype atHigh = phenotype;
    atHigh.gender = 1.0f;
    const auto highStack = makeskin::MacroTargetStack::calculate(config, atHigh, 0.0f);
    bool hasHighMale = false;
    for (const auto &entry : highStack)
        hasHighMale |= entry.name == "macrodetails/universal-male-low-low-low";
    if (!check(hasHighMale, "highest macro endpoint is included")) return 1;

    makeskin::MacroPhenotype averageHeight = phenotype;
    averageHeight.height = 0.5f;
    const auto averageHeightStack = makeskin::MacroTargetStack::calculate(config, averageHeight, 0.0f);
    bool hasHeightTargetAtDeadBand = false;
    for (const auto &entry : averageHeightStack)
        hasHeightTargetAtDeadBand |= entry.name.startsWith("macrodetails/height/");
    if (!check(!hasHeightTargetAtDeadBand, "MPFB2 average-height dead band stays empty")) return 1;

    const auto stack = makeskin::MacroTargetStack::calculate(config, phenotype, 0.0f);

    bool hasUniversal = false;
    bool hasHeight = false;
    bool hasBreast = false;
    bool hasProportions = false;
    bool hasRace = false;
    for (const auto &entry : stack) {
        hasUniversal |= entry.name == "macrodetails/universal-female-low-low-low";
        hasHeight |= entry.name == "macrodetails/height/female-low-low-low-low";
        hasBreast |= entry.name == "breast/female-low-low-low-low-low";
        hasProportions |= entry.name == "macrodetails/proportions/female-low-low-low-low";
        hasRace |= entry.name == "macrodetails/asian-female-low";
    }
    if (!check(hasUniversal, "universal gender-age-muscle-weight target")) return 1;
    if (!check(hasHeight, "height combination target")) return 1;
    if (!check(hasBreast, "female breast combination target")) return 1;
    if (!check(hasProportions, "proportions combination target")) return 1;
    if (!check(hasRace, "race-gender-age target")) return 1;

    makeskin::MacroPhenotype female = phenotype;
    female.gender = 0.0f;
    const auto femaleStack = makeskin::MacroTargetStack::calculate(config, female, 0.0f);
    bool hasMaleBreast = false;
    for (const auto &entry : femaleStack)
        hasMaleBreast |= entry.name.startsWith("breast/male-");
    if (!check(!hasMaleBreast, "breast stack excludes male gender")) return 1;

    return 0;
}
