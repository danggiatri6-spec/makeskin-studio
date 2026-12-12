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
    const QJsonObject config{{"macrotargets", macros}};
    makeskin::MacroPhenotype phenotype;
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
