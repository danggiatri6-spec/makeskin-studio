#include "material/MorphTargetDocument.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QStringList>
#include <zlib.h>
#include <cmath>
static bool check(bool c,const char*m){if(!c)qCritical()<<"FAILED:"<<m;return c;}
static bool writeGzip(const QString&path,const QByteArray&data){
 gzFile f=gzopen(path.toLocal8Bit().constData(),"wb"); if(!f)return false;
 const int n=gzwrite(f,data.constData(),static_cast<unsigned int>(data.size()));
 return gzclose(f)==Z_OK&&n==data.size();
}
int main(int argc,char**argv){
 QCoreApplication app(argc,argv); QTemporaryDir dir; if(!check(dir.isValid(),"temp dir"))return 1;
 const QByteArray source="# target fixture\\n# basemesh hm08\\n12 0.1 0.25 -0.3\\n18 -0.2 0 0.4\\n";
 const QString plain=dir.filePath("shape.target");
 {QFile f(plain);if(!check(f.open(QIODevice::WriteOnly),"plain target open"))return 1;f.write(source);}
 const QString zipped=dir.filePath("shape.target.gz"); if(!check(writeGzip(zipped,source),"gzip fixture written"))return 1;
 makeskin::MorphTargetDocument d; std::string error;
 if(!check(d.loadFromFile(plain.toStdString(),&error),"plain target parse"))return 1;
 if(!check(d.deltas().size()==2&&d.baseMesh()=="hm08","plain target metadata"))return 1;
 if(!check(d.maximumVertexIndex()==18&&!d.wasGzipCompressed(),"plain target index metadata"))return 1;
 const auto first=d.deltas()[0].offset;
 if(!check(std::abs(first.x()-.1f)<.0001f&&std::abs(first.y()-.3f)<.0001f&&std::abs(first.z()-.25f)<.0001f,"XYZ conversion"))return 1;
 if(!check(d.loadFromFile(zipped.toStdString(),&error),"gzip target parses"))return 1;
 if(!check(d.deltas().size()==2&&d.wasGzipCompressed(),"gzip target metadata"))return 1;
 const QString proxy=dir.filePath("garment.ptarget.gz"); if(!check(writeGzip(proxy,source),"proxy gzip fixture"))return 1;
 if(!check(d.loadFromFile(proxy.toStdString(),&error)&&d.isProxyTarget(),"ptarget variant"))return 1;
 const QString duplicate=dir.filePath("duplicate.target"); {QFile f(duplicate);f.open(QIODevice::WriteOnly);f.write("1 0 0 0\\n1 0 0 0\\n");}
 if(!check(!d.loadFromFile(duplicate.toStdString(),&error),"duplicate index rejected"))return 1;
 const QString badGzip=dir.filePath("bad.target.gz"); {QFile f(badGzip);f.open(QIODevice::WriteOnly);f.write("not gzip");}
 if(!check(!d.loadFromFile(badGzip.toStdString(),&error),"invalid gzip rejected"))return 1;
 const QStringList assets={"assets/makehuman/morphs/muscle/male-young-averageweight/minmuscle.target","assets/makehuman/morphs/muscle/male-young-averageweight/maxmuscle.target","assets/makehuman/morphs/muscle/female-young-averageweight/minmuscle.target","assets/makehuman/morphs/muscle/female-young-averageweight/maxmuscle.target","assets/makehuman/morphs/muscle/regions/chest/decrease.target","assets/makehuman/morphs/muscle/regions/chest/increase.target","assets/makehuman/morphs/muscle/regions/back/decrease.target","assets/makehuman/morphs/muscle/regions/back/increase.target"};
 for(const QString&p:assets){if(!check(QFileInfo::exists(p),"bundled target exists"))return 1;if(!check(d.loadFromFile(p.toStdString(),&error),"bundled target parses")){qCritical()<<QString::fromStdString(error)<<p;return 1;}if(!check(d.baseMesh()=="hm08"&&d.maximumVertexIndex()<19158,"bundled target hm08 bounds"))return 1;}
 return 0;
}