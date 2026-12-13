#pragma once

#include "StyleConversionProfile.h"

#include <QString>
#include <QStringList>

namespace makeskin {

struct StylePromptPolicyRequest {
    StyleAssetCategory category = StyleAssetCategory::Skin;
    QString styleId = QStringLiteral("semi_realistic");
    int strength = 65;
    bool preserveOriginalDesign = true;
};

struct StylePromptPolicyResult {
    bool supported = false;
    QString positivePrompt;
    QString negativePrompt;
    QStringList preservationRules;
    QString error;
};

// Produces provider-neutral image-to-image instructions. It never performs
// network requests and deliberately excludes Shape, which is geometry work.
class StylePromptPolicy {
public:
    static StylePromptPolicyResult build(const StylePromptPolicyRequest &request);
};

} // namespace makeskin
