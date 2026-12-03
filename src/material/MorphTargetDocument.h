#pragma once
#include <QVector>
#include <QVector3D>
#include <string>
namespace makeskin {
struct MorphDelta { int vertexIndex = -1; QVector3D offset; };
class MorphTargetDocument {
public:
 bool loadFromFile(const std::string &path, std::string *error = nullptr);
 const QVector<MorphDelta> &deltas() const { return m_deltas; }
 const std::string &baseMesh() const { return m_baseMesh; }
 int maximumVertexIndex() const { return m_maximumVertexIndex; }
 bool isEmpty() const { return m_deltas.isEmpty(); }
 bool isProxyTarget() const { return m_isProxyTarget; }
 bool wasGzipCompressed() const { return m_wasGzipCompressed; }
private:
 QVector<MorphDelta> m_deltas;
 std::string m_baseMesh;
 int m_maximumVertexIndex = -1;
 bool m_isProxyTarget = false;
 bool m_wasGzipCompressed = false;
};
}
