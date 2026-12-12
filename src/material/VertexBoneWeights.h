#pragma once

#include "MhProxyDocument.h"

#include <QHash>
#include <QVector>
#include <QString>

namespace makeskin {

// MPFB/MakeHuman .mhw JSON weight groups. Values are sparse per-bone
// vertex assignments; empty groups are retained and overlapping groups
// are intentionally not normalized away.
class VertexBoneWeights {
public:
    using VertexWeights = QHash<int, float>;
    using Groups = QHash<QString, VertexWeights>;

    bool loadFromFile(const QString &path, int expectedVertexCount = -1,
                      QString *error = nullptr);
    bool remapFromBase(const Groups &baseWeights,
                       const QVector<ProxyVertexMapping> &mappings,
                       QString *error = nullptr, int baseVertexCount = -1);

    const Groups &groups() const { return m_groups; }
    int vertexCount() const { return m_vertexCount; }
    bool isEmpty() const { return m_groups.isEmpty(); }
    bool hasGroup(const QString &name) const { return m_groups.contains(name); }

private:
    Groups m_groups;
    int m_vertexCount = 0;
};

} // namespace makeskin
