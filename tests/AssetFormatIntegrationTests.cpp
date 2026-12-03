#include "material/MhMatDocument.h"
#include "material/MhProxyDocument.h"
#include "material/MorphTargetDocument.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QDebug>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    int mhmatSeen=0, mhmatOk=0, proxySeen=0, proxyOk=0, targetSeen=0, targetOk=0;
    int failures=0;
    QDirIterator it("assets/makehuman", QDir::Files | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while(it.hasNext()) {
        const QString path=it.next();
        const QString lower=path.toLower();
        std::string error;
        if(lower.endsWith(".mhmat")) {
            ++mhmatSeen;
            makeskin::MhMatDocument doc;
            if(doc.loadFromFile(path.toStdString(),&error)) ++mhmatOk;
            else { ++failures; qWarning()<<"MHMAT parse failed"<<path<<QString::fromStdString(error); }
        } else if(lower.endsWith(".mhclo") || lower.endsWith(".proxy")) {
            ++proxySeen;
            makeskin::MhProxyDocument doc;
            if(doc.loadFromFile(path.toStdString(),&error)) ++proxyOk;
            else { ++failures; qWarning()<<"MHCLO parse failed"<<path<<QString::fromStdString(error); }
        } else if(lower.endsWith(".target") || lower.endsWith(".target.gz") ||
                  lower.endsWith(".ptarget") || lower.endsWith(".ptarget.gz")) {
            ++targetSeen;
            makeskin::MorphTargetDocument doc;
            if(doc.loadFromFile(path.toStdString(),&error)) ++targetOk;
            else { ++failures; qWarning()<<"TARGET parse failed"<<path<<QString::fromStdString(error); }
        }
    }
    qInfo()<<"Real asset parser audit:"
           <<"MHMAT"<<mhmatOk<<"/"<<mhmatSeen
           <<"MHCLO/proxy"<<proxyOk<<"/"<<proxySeen
           <<"TARGET"<<targetOk<<"/"<<targetSeen
           <<"failures"<<failures;
    if(mhmatSeen==0 || proxySeen==0 || targetSeen==0) {
        qCritical()<<"Required real MakeHuman fixtures are missing.";
        return 2;
    }
    if(mhmatOk==0 || proxyOk==0 || targetOk==0) {
        qCritical()<<"At least one real asset of each format must parse successfully.";
        return 3;
    }
    return failures==0 ? 0 : 1;
}
