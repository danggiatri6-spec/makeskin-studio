#pragma once

#include "StyleTextureProcessor.h"

#include <QVector>
#include <functional>

namespace makeskin {

struct StyleTextureBatchRequest {
    QVector<StyleTextureProcessRequest> materials;
};

struct StyleTextureBatchItemResult {
    QString materialSlot;
    bool skipped = false;
    StyleTextureProcessResult result;
};

struct StyleTextureBatchResult {
    bool success = false;
    bool cancelled = false;
    int completedCount = 0;
    int skippedCount = 0;
    QVector<StyleTextureBatchItemResult> items;
    QString error;
};

class StyleTextureBatchProcessor {
public:
    using ProgressCallback = std::function<void(const QString &materialSlot,
                                                const QString &state,
                                                int currentIndex,
                                                int totalCount)>;
    using CancelCallback = std::function<bool()>;

    // Processes material slots sequentially. Each slot is published atomically by
    // StyleTextureProcessor; a later failure does not roll back already published
    // slots and is reported with completedCount and per-slot results.
    static bool process(const StyleTextureBatchRequest &request,
                        StyleTextureBatchResult *result,
                        const IStyleTextureBackend *backend = nullptr,
                        const ProgressCallback &progress = ProgressCallback{},
                        const CancelCallback &cancel = CancelCallback{});
};

} // namespace makeskin
