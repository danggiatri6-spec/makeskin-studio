#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace makeskin {

struct MacroPhenotype {
    float gender = 0.5f;
    float age = 0.5f;
    float muscle = 0.5f;
    float weight = 0.5f;
    float proportions = 0.5f;
    float height = 0.5f;
    float cupsize = 0.5f;
    float firmness = 0.5f;
    float asian = 0.33f;
    float caucasian = 0.33f;
    float african = 0.33f;
};

struct WeightedMorphTarget {
    QString name;
    float weight = 0.0f;
};

class MacroTargetStack
{
public:
    // Mirrors MPFB2 TargetService.calculate_target_stack_from_macro_info_dict.
    static QVector<WeightedMorphTarget> calculate(
        const QJsonObject &macroConfig,
        const MacroPhenotype &phenotype,
        float cutoff = 0.01f);
};

} // namespace makeskin
