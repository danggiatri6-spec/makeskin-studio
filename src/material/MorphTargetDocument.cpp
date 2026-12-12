#include "MorphTargetDocument.h"

#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <QByteArray>
#include <cmath>
#include <limits>
#include <zlib.h>

namespace makeskin {
namespace {

bool inflateGzip(const QByteArray &compressed, QByteArray *plain, std::string *error)
{
    if (!plain || compressed.isEmpty()) {
        if (error) *error = "Compressed morph target is empty.";
        return false;
    }

    z_stream stream{};
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(compressed.constData()));
    stream.avail_in = static_cast<uInt>(compressed.size());

    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
        if (error) *error = "Could not initialize gzip decompression.";
        return false;
    }

    QByteArray output;
    QByteArray chunk(256 * 1024, Qt::Uninitialized);
    int status = Z_OK;
    while (status == Z_OK) {
        stream.next_out = reinterpret_cast<Bytef *>(chunk.data());
        stream.avail_out = static_cast<uInt>(chunk.size());
        status = inflate(&stream, Z_NO_FLUSH);
        const int produced = int(chunk.size() - stream.avail_out);
        if (produced > 0) {
            constexpr int maximumExpandedBytes = 256 * 1024 * 1024;
            if (output.size() > maximumExpandedBytes - produced) {
                inflateEnd(&stream);
                if (error) *error = "Decompressed morph target exceeds the 256 MiB safety limit.";
                return false;
            }
            output.append(chunk.constData(), produced);
        }
    }

    inflateEnd(&stream);
    if (status != Z_STREAM_END) {
        if (error) *error = "Invalid or truncated .target.gz data (zlib status " +
                            std::to_string(status) + ").";
        return false;
    }

    *plain = output;
    return true;
}

} // namespace

bool MorphTargetDocument::loadFromFile(const std::string &path, std::string *error)
{
    m_deltas.clear();
    m_baseMesh.clear();
    m_maximumVertexIndex = -1;

    const QString filePath = QString::fromStdString(path);
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = "Cannot open morph target: " + path;
        return false;
    }

    QByteArray contents = file.readAll();
    if (filePath.endsWith(".gz", Qt::CaseInsensitive)) {
        QByteArray decompressed;
        if (!inflateGzip(contents, &decompressed, error))
            return false;
        contents = decompressed;
    }

    const QString text = QString::fromUtf8(contents);
    const QRegularExpression baseRe(
        "^#\\s*basemesh\\s+([^\\s]+)",
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression ws("\\s+");
    QSet<int> seen;
    QTextStream in(const_cast<QString *>(&text), QIODevice::ReadOnly);
    int lineNo = 0;

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        ++lineNo;
        if (line.isEmpty() || line.startsWith('#') || line.startsWith('"')) {
            const auto match = baseRe.match(line);
            if (match.hasMatch())
                m_baseMesh = match.captured(1).toStdString();
            continue;
        }

        const auto fields = line.split(ws, Qt::SkipEmptyParts);
        bool indexOk = false, xOk = false, zOk = false, invYOk = false;
        if (fields.size() != 4) {
            if (error) *error = "Invalid target row at line " +
                                std::to_string(lineNo) + ": expected 4 fields.";
            m_deltas.clear();
            return false;
        }

        const int index = fields[0].toInt(&indexOk);
        const float x = fields[1].toFloat(&xOk);
        const float z = fields[2].toFloat(&zOk);
        const float invY = fields[3].toFloat(&invYOk);
        if (!indexOk || index < 0 || !xOk || !zOk || !invYOk ||
            !std::isfinite(x) || !std::isfinite(z) || !std::isfinite(invY)) {
            if (error) *error = "Invalid numeric target data at line " +
                                std::to_string(lineNo) + ".";
            m_deltas.clear();
            return false;
        }
        if (seen.contains(index)) {
            if (error) *error = "Duplicate vertex index at line " +
                                std::to_string(lineNo) + ".";
            m_deltas.clear();
            return false;
        }

        seen.insert(index);
        // MakeHuman stores X, Z, -Y; convert to the application's XYZ convention.
        m_deltas.append({index, QVector3D(x, -invY, z)});
        m_maximumVertexIndex = qMax(m_maximumVertexIndex, index);
    }

    if (m_deltas.isEmpty()) {
        if (error) *error = "Morph target contains no vertex displacement rows.";
        return false;
    }
    return true;
}

} // namespace makeskin
