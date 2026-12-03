#pragma once

#include <QColor>
#include <QImage>
#include <QColor>
#include <QSize>
#include <QString>

class UVGuideGenerator final
{
public:
    // Reads Wavefront OBJ vt coordinates and face texture-coordinate indices.
    // OBJ V is converted to top-left-origin image Y by default.
    static QImage fromObj(const QString &path,
                          const QSize &atlasSize,
                          const QColor &lineColor = QColor(0, 220, 255, 230),
                          qreal lineWidthPixels = 1.0,
                          bool flipV = true,
                          QString *error = nullptr);
};
