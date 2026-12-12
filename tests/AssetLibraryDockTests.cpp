#include "ui/AssetLibraryDock.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <QDebug>

namespace {
bool writeFile(const QString &path)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write("# minimal OBJ test fixture\n");
    return true;
}

QString kindForPath(QTreeWidget *tree, const QString &suffix)
{
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        auto *category = tree->topLevelItem(i);
        for (int j = 0; j < category->childCount(); ++j) {
            auto *item = category->child(j);
            if (item->data(0, Qt::UserRole).toString().endsWith(suffix))
                return item->data(0, Qt::UserRole + 1).toString();
        }
    }
    return {};
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir root;
    if (!root.isValid()) { qCritical() << "Cannot create temporary asset root"; return 1; }

    if (!writeFile(root.filePath("community-packs/garments/clothes/shirt.obj"))) { qCritical() << "Cannot write clothing fixture"; return 1; }
    if (!writeFile(root.filePath("community-packs/accessories/equipment01/helmet.obj"))) { qCritical() << "Cannot write accessory fixture"; return 1; }
    if (!writeFile(root.filePath("mpfb2/3dobjs/base.obj"))) { qCritical() << "Cannot write base mesh fixture"; return 1; }

    AssetLibraryDock dock(root.path());
    auto *tree = dock.findChild<QTreeWidget *>();
    if (!tree) { qCritical() << "Asset library tree was not created"; return 1; }
    if (kindForPath(tree, "shirt.obj") != "garment_mesh") { qCritical() << "Clothing OBJ was not classified as garment_mesh"; return 1; }
    if (kindForPath(tree, "helmet.obj") != "accessory_mesh") { qCritical() << "Accessory OBJ was not classified as accessory_mesh"; return 1; }
    if (kindForPath(tree, "base.obj") != "model") { qCritical() << "MPFB2 base OBJ was not classified as model"; return 1; }
    return 0;
}
