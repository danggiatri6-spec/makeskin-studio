#include "MorphTargetDocument.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <limits>
#include <zlib.h>

namespace makeskin {
namespace {
bool inflateGzip(const QByteArray& input, QByteArray* output, std::string* error)
{
    if(!output || input.size()<2 || static_cast<unsigned char>(input[0])!=0x1f ||
       static_cast<unsigned char>(input[1])!=0x8b) {
        if(error)*error="File has a .gz extension but does not contain a gzip stream.";
        return false;
    }
    z_stream stream{};
    stream.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(input.constData()));
    stream.avail_in=static_cast<uInt>(input.size());
    if(inflateInit2(&stream,16+MAX_WBITS)!=Z_OK) {
        if(error)*error="Unable to initialize gzip decompressor.";
        return false;
    }
    QByteArray decoded;
    char chunk[65536];
    int status=Z_OK;
    constexpr qsizetype maxOutput=256*1024*1024;
    while(status==Z_OK) {
        stream.next_out=reinterpret_cast<Bytef*>(chunk);
        stream.avail_out=sizeof(chunk);
        status=inflate(&stream,Z_NO_FLUSH);
        const auto produced=sizeof(chunk)-stream.avail_out;
        if(decoded.size()+static_cast<qsizetype>(produced)>maxOutput) {
            inflateEnd(&stream);
            if(error)*error="Decompressed target exceeds the 256 MiB safety limit.";
            return false;
        }
        decoded.append(chunk,static_cast<qsizetype>(produced));
    }
    inflateEnd(&stream);
    if(status!=Z_STREAM_END) {
        if(error)*error="Invalid or truncated gzip target stream.";
        return false;
    }
    *output=std::move(decoded);
    return true;
}
bool parseFloat(const QString& token,float* value)
{
    bool ok=false; const float v=token.toFloat(&ok);
    if(!ok||!std::isfinite(v))return false;
    *value=v; return true;
}
}

bool MorphTargetDocument::loadFromFile(const std::string &path, std::string *error)
{
 m_deltas.clear(); m_baseMesh.clear(); m_maximumVertexIndex=-1;
 const QString filePath=QString::fromStdString(path);
 m_isProxyTarget=filePath.endsWith(".ptarget",Qt::CaseInsensitive)||
                 filePath.endsWith(".ptarget.gz",Qt::CaseInsensitive);
 m_wasGzipCompressed=filePath.endsWith(".gz",Qt::CaseInsensitive);
 QFile file(filePath);
 if(!file.open(QIODevice::ReadOnly)){if(error)*error="Cannot open morph target: "+path;return false;}
 QByteArray bytes=file.readAll();
 if(file.error()!=QFileDevice::NoError){if(error)*error="Failed reading morph target: "+path;return false;}
 if(m_wasGzipCompressed) {
  QByteArray decoded;
  if(!inflateGzip(bytes,&decoded,error))return false;
  bytes=std::move(decoded);
 }
 const QString content=QString::fromUtf8(bytes.constData(),bytes.size());
 if(content.contains(QChar::ReplacementCharacter)){if(error)*error="Target file is not valid UTF-8 text.";return false;}
 const QRegularExpression baseRe("^#\\s*basemesh\\s+([^\\s]+)",QRegularExpression::CaseInsensitiveOption);
 const QRegularExpression ws("\\s+");
 QSet<int> seen;
 QTextStream in(const_cast<QString*>(&content),QIODevice::ReadOnly);
 int lineNo=0;
 while(!in.atEnd()) {
  const QString line=in.readLine().trimmed(); ++lineNo;
  if(line.isEmpty()||line.startsWith('#')||line.startsWith('"')) {
   const auto match=baseRe.match(line); if(match.hasMatch())m_baseMesh=match.captured(1).toStdString();
   continue;
  }
  const auto fields=line.split(ws,Qt::SkipEmptyParts);
  if(fields.size()!=4){if(error)*error="Invalid target row at line "+std::to_string(lineNo)+": expected 4 fields.";m_deltas.clear();return false;}
  bool ok=false; const int index=fields[0].toInt(&ok);
  float x=0.f,z=0.f,invY=0.f;
  if(!ok||index<0||!parseFloat(fields[1],&x)||!parseFloat(fields[2],&z)||!parseFloat(fields[3],&invY)){
   if(error)*error="Invalid numeric target data at line "+std::to_string(lineNo)+".";m_deltas.clear();return false;
  }
  if(seen.contains(index)){if(error)*error="Duplicate vertex index at line "+std::to_string(lineNo)+".";m_deltas.clear();return false;}
  seen.insert(index);
  m_deltas.append({index,QVector3D(x,-invY,z)});
  m_maximumVertexIndex=std::max(m_maximumVertexIndex,index);
 }
 if(m_deltas.isEmpty()){if(error)*error="Morph target contains no vertex displacement rows.";return false;}
 if(error)error->clear();
 return true;
}
}
