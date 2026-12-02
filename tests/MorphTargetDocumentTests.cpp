#include "material/MorphTargetDocument.h"
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <cassert>
#include <cmath>
int main(int argc,char **argv){
 QCoreApplication app(argc,argv); QTemporaryDir dir; assert(dir.isValid());
 const QString p=dir.filePath("shape.target");
 {QFile f(p);assert(f.open(QIODevice::WriteOnly|QIODevice::Text));f.write("# basemesh hm08\n12 0.1 0.25 -0.3\n18 -0.2 0 0.4\n");}
 makeskin::MorphTargetDocument doc;std::string error;assert(doc.loadFromFile(p.toStdString(),&error));
 assert(doc.deltas().size()==2);assert(doc.baseMesh()=="hm08");assert(doc.maximumVertexIndex()==18);
 const auto v=doc.deltas()[0].offset;assert(std::abs(v.x()-0.1f)<0.0001f);assert(std::abs(v.y()-0.3f)<0.0001f);assert(std::abs(v.z()-0.25f)<0.0001f);
 const QString bad=dir.filePath("bad.target");{QFile f(bad);assert(f.open(QIODevice::WriteOnly|QIODevice::Text));f.write("1 0 0 0\n1 0 0 0\n");}
 assert(!doc.loadFromFile(bad.toStdString(),&error));return 0;
}