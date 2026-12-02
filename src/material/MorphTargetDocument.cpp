#include "MorphTargetDocument.h"
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <cmath>
namespace makeskin {
bool MorphTargetDocument::loadFromFile(const std::string &path, std::string *error) {
 m_deltas.clear(); m_baseMesh.clear(); m_maximumVertexIndex = -1;
 const QString filePath = QString::fromStdString(path);
 if (filePath.endsWith(".gz", Qt::CaseInsensitive)) { if(error)*error="Compressed .target.gz files are not supported yet."; return false; }
 QFile file(filePath);
 if(!file.open(QIODevice::ReadOnly|QIODevice::Text)){if(error)*error="Cannot open morph target: "+path;return false;}
 const QRegularExpression baseRe("^#\\s*basemesh\\s+([^\\s]+)",QRegularExpression::CaseInsensitiveOption);
 const QRegularExpression ws("\\s+");
 QSet<int> seen; QTextStream in(&file); int lineNo=0;
 while(!in.atEnd()){
  const QString line=in.readLine().trimmed(); ++lineNo;
  if(line.isEmpty()||line.startsWith('#')||line.startsWith('"')){
   const auto m=baseRe.match(line); if(m.hasMatch())m_baseMesh=m.captured(1).toStdString(); continue;
  }
  const auto f=line.split(ws,Qt::SkipEmptyParts);
  bool a=false,b=false,c=false,d=false;
  if(f.size()!=4){if(error)*error="Invalid target row at line "+std::to_string(lineNo)+": expected 4 fields.";m_deltas.clear();return false;}
  const int index=f[0].toInt(&a); const float x=f[1].toFloat(&b), z=f[2].toFloat(&c), invY=f[3].toFloat(&d);
  if(!a||index<0||!b||!c||!d||!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(invY)){
   if(error)*error="Invalid numeric target data at line "+std::to_string(lineNo)+".";m_deltas.clear();return false;
  }
  if(seen.contains(index)){if(error)*error="Duplicate vertex index at line "+std::to_string(lineNo)+".";m_deltas.clear();return false;}
  seen.insert(index);
  // MakeHuman stores X, Z, -Y; convert to the application's XYZ convention.
  m_deltas.append({index,QVector3D(x,-invY,z)}); m_maximumVertexIndex=qMax(m_maximumVertexIndex,index);
 }
 if(m_deltas.isEmpty()){if(error)*error="Morph target contains no vertex displacement rows.";return false;}
 return true;
}
}
