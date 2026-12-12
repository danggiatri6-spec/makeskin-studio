#include "ObjJointGroupDocument.h"

#include <QFile>

#include <cmath>
#include <limits>
#include <QSet>
#include <QStringList>
#include <algorithm>

namespace makeskin {

bool ObjJointGroupDocument::loadFromFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error=QStringLiteral("Cannot open MakeHuman base OBJ: %1").arg(path);
        return false;
    }

    int vertexCount=0;
    QStringList activeJointGroups;
    QHash<QString,QSet<int>> groups;
    while (!file.atEnd()) {
        const QByteArray raw=file.readLine().trimmed();
        if (raw.isEmpty() || raw.startsWith('#')) continue;
        const QList<QByteArray> fields=raw.simplified().split(' ');
        if (fields.isEmpty()) continue;
        if (fields[0]=="v") {
            if (fields.size()<4) {
                if (error) *error=QStringLiteral("Malformed vertex row in MakeHuman base OBJ.");
                return false;
            }
            bool xOk=false,yOk=false,zOk=false;
            const float x=fields[1].toFloat(&xOk), y=fields[2].toFloat(&yOk), z=fields[3].toFloat(&zOk);
            if (!xOk || !yOk || !zOk || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
                if (error) *error=QStringLiteral("Invalid vertex coordinate in MakeHuman base OBJ.");
                return false;
            }
            ++vertexCount;
        } else if (fields[0]=="g") {
            activeJointGroups.clear();
            for (int i=1;i<fields.size();++i) {
                const QString name=QString::fromUtf8(fields[i]);
                if (name.startsWith(QStringLiteral("joint-"))) {
                    activeJointGroups.push_back(name);
                    groups[name];
                }
            }
        } else if (fields[0]=="f") {
            if (fields.size()<4) {
                if (error) *error=QStringLiteral("Malformed face row in MakeHuman base OBJ.");
                return false;
            }
            for (int i=1;i<fields.size();++i) {
                const QByteArray token=fields[i].split('/').value(0);
                bool ok=false;
                const qlonglong rawIndex=token.toLongLong(&ok);
                if (!ok || rawIndex==0 || rawIndex>std::numeric_limits<int>::max() ||
                    rawIndex<std::numeric_limits<int>::min()) {
                    if (error) *error=QStringLiteral("Invalid face position index in MakeHuman base OBJ.");
                    return false;
                }
                const qlonglong resolved=rawIndex>0 ? rawIndex-1 : qlonglong(vertexCount)+rawIndex;
                if (resolved<0 || resolved>=vertexCount) {
                    if (error) *error=QStringLiteral("Out-of-range face position index in MakeHuman base OBJ.");
                    return false;
                }
                for (const QString &group : activeJointGroups)
                    groups[group].insert(int(resolved));
            }
        }
    }

    if (vertexCount==0 || groups.isEmpty()) {
        if (error) *error=QStringLiteral("OBJ has no vertices or no joint-* groups.");
        return false;
    }

    QHash<QString,QVector<int>> parsed;
    for (auto it=groups.cbegin();it!=groups.cend();++it) {
        QVector<int> indices;
        indices.reserve(it.value().size());
        for (int index : it.value()) indices.push_back(index);
        std::sort(indices.begin(),indices.end());
        if (!indices.isEmpty()) parsed.insert(it.key(),std::move(indices));
    }
    if (parsed.isEmpty()) {
        if (error) *error=QStringLiteral("MakeHuman base OBJ contains no populated joint-* groups.");
        return false;
    }
    m_vertexCount=vertexCount;
    m_jointVertexGroups=std::move(parsed);
    if (error) error->clear();
    return true;
}

} // namespace makeskin
