#include "ui/AssetLibraryDock.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <cassert>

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
    assert(root.isValid());

    assert(writeFile(root.filePath("community-packs/garments/clothes/shirt.obj")));
    assert(writeFile(root.filePath("community-packs/accessories/equipment01/helmet.obj")));
    assert(writeFile(root.filePath("mpfb2/3dobjs/base.obj")));

    AssetLibraryDock dock(root.path());
    auto *tree = dock.findChild<QTreeWidget *>();
    assert(tree);
    assert(kindForPath(tree, "shirt.obj") == "garment_mesh");
    assert(kindForPath(tree, "helmet.obj") == "accessory_mesh");
    assert(kindForPath(tree, "base.obj") == "model");
    return 0;
}
