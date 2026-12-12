#pragma once
#include <QHash>
#include <QImage>
#include <QString>
#include <QVector>
#include <QVector2D>
#include <QVector3D>
#include "VertexBoneWeights.h"
#include "SkinningDeformer.h"
namespace makeskin {
class GarmentComponent {
public:
 struct Vertex { QVector3D position, normal; QVector2D uv; int sourcePosition=-1; };
 struct MaterialRange { QString name; int firstIndex=0; int indexCount=0; };
 bool loadObj(const QString &path, QString *error=nullptr);
 bool applyFittedPositions(const QVector<QVector3D>& positions, QString *error=nullptr);
 bool applyBonePose(const QHash<QString, QMatrix4x4> &boneMatrices, QString *error=nullptr);
 QString name() const { return m_name; }
 const QVector<QVector3D>& sourcePositions() const { return m_sourcePositions; }
 const QVector<Vertex>& vertices() const { return m_vertices; }
 const QVector<quint32>& indices() const { return m_indices; }
 const QVector<MaterialRange>& materialRanges() const { return m_ranges; }
 const QHash<QString,QImage>& materialTextures() const { return m_textures; }
 void setBoneWeights(const VertexBoneWeights &weights) { m_boneWeights = weights; }
 const VertexBoneWeights &boneWeights() const { return m_boneWeights; }
 bool hasBoneWeights() const { return !m_boneWeights.isEmpty(); }
 bool hasSourceNormals() const { return m_hasNormals; }
 bool isValid() const { return !m_sourcePositions.isEmpty() && !m_vertices.isEmpty() && !m_indices.isEmpty(); }
private:
 void rebuildNormals();
 QString m_name;
 QVector<QVector3D> m_sourcePositions, m_bindSourcePositions, m_sourceNormals;
 QVector<Vertex> m_vertices;
 QVector<quint32> m_indices;
 QVector<MaterialRange> m_ranges;
 QHash<QString,QImage> m_textures;
 VertexBoneWeights m_boneWeights;
 bool m_hasNormals=false;
};
}
