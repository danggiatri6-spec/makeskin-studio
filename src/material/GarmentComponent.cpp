#include "GarmentComponent.h"
#include "MtlDocument.h"
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QStringList>
#include <cmath>
#include <string>
namespace makeskin { namespace {
struct Idx { int p=0,t=0,n=0; };
int resolve(int i,int count){ return i>0?i-1:count+i; }
bool parse(const QByteArray &s,Idx *o){
 auto f=s.split('/'); bool ok=false;
 if(f.isEmpty()||f[0].isEmpty())return false;
 o->p=f[0].toInt(&ok); if(!ok||o->p==0)return false;
 if(f.size()>1&&!f[1].isEmpty()){o->t=f[1].toInt(&ok);if(!ok||o->t==0)return false;}
 if(f.size()>2&&!f[2].isEmpty()){o->n=f[2].toInt(&ok);if(!ok||o->n==0)return false;}
 return f.size()<=3;
}
}
bool GarmentComponent::loadObj(const QString &path,QString *error){
 QFile file(path); if(!file.open(QIODevice::ReadOnly|QIODevice::Text)){if(error)*error="Cannot open garment OBJ.";return false;}
 QVector<QVector3D> pos,norm; QVector<QVector2D> uv; QVector<Vertex> verts; QVector<quint32> inds;
 QStringList order; QHash<QString,QVector<quint32>> groups; QHash<QString,quint32> lookup;
 QString active="default",mtllib; order<<active; groups.insert(active,{});
 auto vertexFor=[&](const Idx &id,int *out)->bool{
  int p=resolve(id.p,pos.size()),t=id.t?resolve(id.t,uv.size()):-1,n=id.n?resolve(id.n,norm.size()):-1;
  if(p<0||p>=pos.size()||(id.t&&(t<0||t>=uv.size()))||(id.n&&(n<0||n>=norm.size())))return false;
  QString key=QString("%1/%2/%3").arg(p).arg(t).arg(n);
  auto it=lookup.constFind(key);if(it!=lookup.cend()){*out=int(it.value());return true;}
  Vertex v;v.position=pos[p];v.uv=t>=0?uv[t]:QVector2D();v.normal=n>=0?norm[n]:QVector3D();v.sourcePosition=p;
  *out=verts.size();verts.append(v);lookup.insert(key,quint32(*out));return true;
 };
 while(!file.atEnd()){
  QByteArray line=file.readLine().trimmed();if(line.isEmpty()||line.startsWith('#'))continue;
  auto f=line.simplified().split(' ');if(f.isEmpty())continue;
  if(f[0]=="v"||f[0]=="vn"){
   if(f.size()<4){if(error)*error="Malformed OBJ position/normal row.";return false;}
   bool a=false,b=false,c=false;QVector3D v(f[1].toFloat(&a),f[2].toFloat(&b),f[3].toFloat(&c));
   if(!a||!b||!c||!std::isfinite(v.x())||!std::isfinite(v.y())||!std::isfinite(v.z())){if(error)*error="Invalid OBJ position/normal.";return false;}
   if(f[0]=="v")pos<<v;else norm<<v.normalized();
  }else if(f[0]=="vt"){
   if(f.size()<3){if(error)*error="Malformed OBJ UV row.";return false;}
   bool a=false,b=false;float u=f[1].toFloat(&a),v=f[2].toFloat(&b);
   if(!a||!b||!std::isfinite(u)||!std::isfinite(v)){if(error)*error="Invalid OBJ UV.";return false;}uv<<QVector2D(u,v);
  }else if(f[0]=="mtllib"&&f.size()>1){mtllib=QString::fromUtf8(line.mid(7)).trimmed();if(mtllib.size()>1&&((mtllib.startsWith('"')&&mtllib.endsWith('"'))||(mtllib.startsWith('\'')&&mtllib.endsWith('\''))))mtllib=mtllib.mid(1,mtllib.size()-2);
  }else if(f[0]=="usemtl"&&f.size()>1){active=QString::fromUtf8(f.mid(1).join(' '));if(!groups.contains(active)){order<<active;groups.insert(active,{});}
  }else if(f[0]=="f"){
   QVector<quint32> poly;
   for(int i=1;i<f.size();++i){Idx id;int vi=-1;if(!parse(f[i],&id)||!vertexFor(id,&vi)){if(error)*error="OBJ face has invalid position/UV/normal index.";return false;}poly<<quint32(vi);}
   if(poly.size()<3){if(error)*error="OBJ face has fewer than three vertices.";return false;}
   for(int i=1;i+1<poly.size();++i){groups[active]<<poly[0]<<poly[i]<<poly[i+1];}
  }
 }
 if(pos.isEmpty()||verts.isEmpty()){if(error)*error="Garment OBJ has no renderable vertices.";return false;}
 QVector<MaterialRange> ranges;
 for(const QString &name:order){const auto &g=groups[name];if(g.isEmpty())continue;MaterialRange r;r.name=name;r.firstIndex=inds.size();r.indexCount=g.size();inds+=g;ranges<<r;}
 if(inds.isEmpty()){if(error)*error="Garment OBJ has no triangle faces.";return false;}
 // Commit only after parsing has succeeded.
 m_name=QFileInfo(path).completeBaseName();m_sourcePositions=pos;m_bindSourcePositions=pos;m_sourceNormals=norm;m_vertices=verts;m_indices=inds;m_ranges=ranges;m_hasNormals=!norm.isEmpty();m_textures.clear();
 if(!mtllib.isEmpty()){
  QString mtlPath=QFileInfo(path).absoluteDir().filePath(mtllib);MtlDocument doc;std::string e;
  if(doc.loadFromFile(mtlPath.toStdString(),&e))for(const auto &mat:doc.materials()){
   std::string raw=mat.value("map_Kd");if(raw.empty())continue;std::string me;
   auto ref=MtlDocument::extractTextureReference(raw,&me);if(ref.empty())continue;
   QImage image(QString::fromStdString(MtlDocument::resolveTexturePath(mtlPath.toStdString(),ref)));
   if(!image.isNull())m_textures.insert(QString::fromStdString(mat.name),image);
  }
 }
 rebuildNormals();if(error)error->clear();return true;
}
bool GarmentComponent::applyFittedPositions(const QVector<QVector3D>& p,QString *error){
 if(!isValid()){if(error)*error="Cannot fit invalid garment.";return false;}
 if(p.size()!=m_sourcePositions.size()){if(error)*error="Fitted vertex count does not match garment source vertex count.";return false;}
 for(const auto &v:p)if(!std::isfinite(v.x())||!std::isfinite(v.y())||!std::isfinite(v.z())){if(error)*error="Fitted positions contain non-finite values.";return false;}
 m_sourcePositions=p;m_bindSourcePositions=p;for(auto &v:m_vertices)v.position=p[v.sourcePosition];rebuildNormals();if(error)error->clear();return true;
}
bool GarmentComponent::applyBonePose(const QHash<QString, QMatrix4x4> &boneMatrices, QString *error)
{
 if (m_bindSourcePositions.isEmpty()) { if(error)*error="Garment has no bind-pose positions."; return false; }
 if (!m_boneWeights.isEmpty() && m_boneWeights.vertexCount()!=m_bindSourcePositions.size()) {
  if(error)*error="Garment bone-weight vertex count does not match source positions."; return false;
 }
 QVector<QVector3D> deformed;
 if(!SkinningDeformer::deform(m_bindSourcePositions,m_boneWeights.groups(),boneMatrices,&deformed,error)) return false;
 m_sourcePositions=deformed;
 for(auto &vertex:m_vertices) vertex.position=deformed[vertex.sourcePosition];
 rebuildNormals();
 if(error)error->clear();
 return true;
}
void GarmentComponent::rebuildNormals(){
 for(auto &v:m_vertices)v.normal=QVector3D();
 for(int i=0;i+2<m_indices.size();i+=3){auto &a=m_vertices[int(m_indices[i])];auto &b=m_vertices[int(m_indices[i+1])];auto &c=m_vertices[int(m_indices[i+2])];QVector3D n=QVector3D::crossProduct(b.position-a.position,c.position-a.position);a.normal+=n;b.normal+=n;c.normal+=n;}
 for(auto &v:m_vertices)v.normal.normalize();
}
}
