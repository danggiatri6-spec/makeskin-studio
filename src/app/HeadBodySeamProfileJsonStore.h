#pragma once

#include "uv/HeadBodySeamProfile.hpp"

#include <QByteArray>
#include <QString>

namespace makeskin::app {

// QtCore persistence boundary. The UV algorithm library remains dependency-free.
class HeadBodySeamProfileJsonStore final {
public:
    static QByteArray serialize(const uv::HeadBodySeamProfile& profile,
                                QString* error = nullptr);
    static bool deserialize(const QByteArray& json,
                            uv::HeadBodySeamProfile& output,
                            QString* error = nullptr);
    static bool saveFile(const QString& path,
                         const uv::HeadBodySeamProfile& profile,
                         QString* error = nullptr);
    static bool loadFile(const QString& path,
                         uv::HeadBodySeamProfile& output,
                         QString* error = nullptr);
};

} // namespace makeskin::app
