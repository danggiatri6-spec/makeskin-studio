#include "UVGuideGenerator.h"

#include <QFile>
#include <QPainter>
#include <QSet>
#include <QTextStream>
#include <QVector2D>
#include <QRegularExpression>
#include <QObject>
#include <QPen>
#include <QPointF>
#include <QSize>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <cmath>

namespace {
struct Edge {
    int a = -1;
    int b = -1;
    Edge(int first, int second) : a(qMin(first, second)), b(qMax(first, second)) {}
    bool operator==(const Edge &other) const { return a == other.a && b == other.b; }
};
uint qHash(const Edge &edge, uint seed = 0)
{
    return ::qHash((quint64(quint32(edge.a)) << 32) | quint32(edge.b), size_t(seed));
}

bool resolveIndex(const QString &token, int count, int *index)
{
    bool ok = false;
    const int raw = token.toInt(&ok);
    if (!ok || raw == 0) return false;
    const int resolved = raw > 0 ? raw - 1 : count + raw;
    if (resolved < 0 || resolved >= count) return false;
    *index = resolved;
    return true;
}
}

QImage UVGuideGenerator::fromObj(const QString &path, const QSize &atlasSize,
                                 const QColor &lineColor, qreal lineWidthPixels,
                                 bool flipV, QString *error)
{
    auto fail = [error](const QString &message) -> QImage {
        if (error) *error = message;
        return {};
    };
    if (atlasSize.width() < 16 || atlasSize.height() < 16)
        return fail(QObject::tr("Atlas size must be at least 16 x 16 pixels."));

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return fail(QObject::tr("Cannot open OBJ file: %1").arg(path));

    QVector<QPointF> texcoords;
    QSet<Edge> edges;
    QTextStream stream(&file);
    int lineNumber = 0;
    while (!stream.atEnd()) {
        QString line = stream.readLine().trimmed();
        ++lineNumber;
        const qsizetype commentStart = line.indexOf(QLatin1Char('#'));
        if (commentStart >= 0) line = line.left(commentStart).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                               Qt::SkipEmptyParts);
        if (fields.isEmpty()) continue;
        if (fields[0] == QStringLiteral("vt")) {
            if (fields.size() < 3) continue;
            bool uOk = false, vOk = false;
            const double u = fields[1].toDouble(&uOk);
            const double v = fields[2].toDouble(&vOk);
            if (!uOk || !vOk || !std::isfinite(u) || !std::isfinite(v))
                return fail(QObject::tr("Invalid texture coordinate at OBJ line %1.").arg(lineNumber));
            texcoords.append(QPointF(u, v));
        } else if (fields[0] == QStringLiteral("f")) {
            QVector<int> polygon;
            for (int i = 1; i < fields.size(); ++i) {
                const QStringList parts = fields[i].split(QLatin1Char('/'));
                if (parts.size() < 2 || parts[1].isEmpty())
                    return fail(QObject::tr("Face without texture-coordinate index at OBJ line %1.").arg(lineNumber));
                int index = -1;
                if (!resolveIndex(parts[1], texcoords.size(), &index))
                    return fail(QObject::tr("Invalid texture-coordinate index at OBJ line %1.").arg(lineNumber));
                polygon.append(index);
            }
            if (polygon.size() < 3)
                return fail(QObject::tr("Invalid face at OBJ line %1.").arg(lineNumber));
            for (int i = 0; i < polygon.size(); ++i)
                edges.insert(Edge(polygon[i], polygon[(i + 1) % polygon.size()]));
        }
    }
    if (texcoords.isEmpty() || edges.isEmpty())
        return fail(QObject::tr("No usable OBJ texture coordinates/faces were found."));

    QImage image(atlasSize, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(lineColor);
    pen.setWidthF(qBound(0.25, lineWidthPixels, 8.0));
    pen.setCosmetic(false);
    painter.setPen(pen);
    auto mapUv = [&](const QPointF &uv) {
        const qreal u = qBound(0.0, uv.x(), 1.0);
        const qreal sourceV = qBound(0.0, uv.y(), 1.0);
        const qreal v = flipV ? 1.0 - sourceV : sourceV;
        return QPointF(u * (atlasSize.width() - 1),
                       v * (atlasSize.height() - 1));
    };
    for (const Edge &edge : edges)
        painter.drawLine(mapUv(texcoords[edge.a]), mapUv(texcoords[edge.b]));
    painter.end();
    if (error) error->clear();
    return image;
}
