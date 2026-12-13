#pragma once

#include "IStyleTextureBackend.h"

namespace makeskin {

class DeterministicColorGradeBackend final : public IStyleTextureBackend {
public:
    QString backendId() const override;
    bool supports(const QString &styleId,
                  StyleAssetCategory category) const override;
    bool transform(const StyleTextureTransformRequest &request,
                   StyleTextureTransformResult *result) const override;
};

} // namespace makeskin
