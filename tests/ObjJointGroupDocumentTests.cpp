#include "material/ObjJointGroupDocument.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    const QString path=dir.filePath(QStringLiteral("hm08-test.obj"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly|QIODevice::Text)) return 1;
    file.write(
        "# basemesh hm08\n"
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\n"
        "g body\nf 1 2 3\n"
        "g joint-root joint-root-extra\nf 1 2 4\n"
        "g joint-child\nf -4 -2 -1\n");
    file.close();

    makeskin::ObjJointGroupDocument document;
    QString error;
    if (!document.loadFromFile(path,&error)) {
        std::cerr << error.toStdString() << "\n";
        return 1;
    }
    if (document.vertexCount()!=4) return 1;
    const auto groups=document.jointVertexGroups();
    if (!groups.contains("joint-root") || !groups.contains("joint-root-extra") ||
        !groups.contains("joint-child")) return 1;
    if (groups.value("joint-root")!=QVector<int>({0,1,3})) return 1;
    if (groups.value("joint-root-extra")!=QVector<int>({0,1,3})) return 1;
    if (groups.value("joint-child")!=QVector<int>({0,2,3})) return 1;

    std::cout << "ObjJointGroupDocument tests passed\n";
    return 0;
}
