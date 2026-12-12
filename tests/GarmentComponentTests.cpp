#include "material/GarmentComponent.h"
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <cmath>
#include <iostream>
static bool check(bool v,const char *m){if(!v)std::cerr<<"FAILED: "<<m<<"\n";return v;}
int main(){
 QTemporaryDir d;if(!d.isValid())return 1;
 QImage tex(2,2,QImage::Format_RGBA8888);tex.fill(Qt::white);if(!tex.save(d.filePath("cloth.png")))return 1;
 QFile m(d.filePath("cloth.mtl"));if(!m.open(QIODevice::WriteOnly|QIODevice::Text))return 1;
 QByteArray md="newmtl fabric\nKd 1 1 1\nmap_Kd cloth.png\n";if(m.write(md)!=md.size())return 1;m.close();
 QFile f(d.filePath("shirt.obj"));if(!f.open(QIODevice::WriteOnly|QIODevice::Text))return 1;
 QByteArray data="mtllib cloth.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl fabric\nf 1/1 2/2 3/3 4/4\n";
 if(f.write(data)!=data.size())return 1;f.close();
 makeskin::GarmentComponent g;QString e;if(!check(g.loadObj(f.fileName(),&e),"OBJ loads")){std::cerr<<e.toStdString();return 1;}
 if(!check(g.isValid()&&g.sourcePositions().size()==4,"separate source vertices"))return 1;
 if(!check(g.vertices().size()==4&&g.indices().size()==6,"UV vertices and triangulated indices"))return 1;
 if(!check(g.materialRanges().size()==1&&g.materialRanges()[0].name=="fabric","material range"))return 1;
 if(!check(g.materialTextures().contains("fabric"),"MTL texture"))return 1;
 if(!check(!g.hasSourceNormals(),"missing normals flagged"))return 1;
 auto fitted=g.sourcePositions();fitted[1].setZ(.25f);
 if(!check(g.applyFittedPositions(fitted,&e),"fitted positions apply"))return 1;
 if(!check(std::abs(g.vertices()[1].position.z()-.25f)<1e-6,"render vertices follow source positions"))return 1;
 if(!check(g.vertices()[0].normal.length()>.9f,"normals regenerated"))return 1;
 makeskin::VertexBoneWeights garmentWeights;
 makeskin::VertexBoneWeights::Groups groups;
 groups["root"].insert(0,1.0f);groups["root"].insert(1,1.0f);
 garmentWeights.remapFromBase(groups,QVector<makeskin::ProxyVertexMapping>(4),&e,4);
 // Explicitly attach a valid sparse garment weight map for the first two vertices.
 makeskin::VertexBoneWeights::Groups direct;
 direct["root"].insert(0,1.0f);direct["root"].insert(1,1.0f);
 garmentWeights.remapFromBase(direct,QVector<makeskin::ProxyVertexMapping>(4),&e,4);
 g.setBoneWeights(garmentWeights);
 QHash<QString,QMatrix4x4> pose;QMatrix4x4 root;root.translate(0,0,2);pose.insert("root",root);
 if(!check(g.applyBonePose(pose,&e),"garment accepts bone pose")){std::cerr<<e.toStdString();return 1;}
 if(!check(std::abs(g.vertices()[0].position.z()-2.0f)<1e-6 &&
           std::abs(g.vertices()[1].position.z()-2.25f)<1e-6,
           "bone pose transforms from fitted bind positions"))return 1;

 auto bad=fitted;bad.removeLast();if(!check(!g.applyFittedPositions(bad,&e),"wrong count rejected"))return 1;
 if(!check(std::abs(g.vertices()[1].position.z()-.25f)<1e-6,"failed update leaves mesh intact"))return 1;
 QFile invalid(d.filePath("bad.obj"));if(!invalid.open(QIODevice::WriteOnly|QIODevice::Text))return 1;invalid.write("v 0 0 0\nf 1 2 3\n");invalid.close();
 if(!check(!g.loadObj(invalid.fileName(),&e)&&g.isValid(),"failed load preserves previous component"))return 1;
 return 0;
}
