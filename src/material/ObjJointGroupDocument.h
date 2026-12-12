#pragma once

#include <QHash>
#include <QString>
#include <QVector>

namespace makeskin {

// Reads the canonical MakeHuman OBJ position order and the joint-* groups
// encoded as OBJ group sections in the MPFB2 hm08 base.obj.
class ObjJointGroupDocument {
public:
    bool loadFromFile(const QString &path, QString *error = nullptr);
    int vertexCount() const { return m_vertexCount; }
    const QHash<QString, QVector<int>> &jointVertexGroups() const { return m_jointVertexGroups; }

private:
    int m_vertexCount = 0;
    QHash<QString, QVector<int>> m_jointVertexGroups;
};

} // namespace makeskin
