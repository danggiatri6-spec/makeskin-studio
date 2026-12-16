#include "AssetLibraryDock.h"

#include <QDir>
#include <QCoreApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QHash>
#include <QFile>
#include <QtConcurrent/QtConcurrentRun>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };

QString categoryFor(const QString &path, const QString &suffix, QString *kind)
{
    const QString lower = path.toLower();
    if (suffix == "mhmat") {
        if (lower.contains("skin") || lower.contains("skins")) {
            *kind = "skin_material";
            return QCoreApplication::translate("AssetLibraryDock", "Skin Materials");
        }
        *kind = "material";
        return QCoreApplication::translate("AssetLibraryDock", "Other Materials");
    }
    if (suffix == "obj") {
        *kind = "model";
        return QCoreApplication::translate("AssetLibraryDock", "Body and Head Models");
    }
    if (suffix == "proxy" || suffix == "mhclo") {
        *kind = "proxy";
        return QCoreApplication::translate("AssetLibraryDock", "Proxies, Clothes and Parts");
    }
    if (suffix == "target") {
        if (lower.contains("muscle") || lower.contains("chest") || lower.contains("back")) {
            *kind = "muscle_target";
            return QCoreApplication::translate("AssetLibraryDock", "Muscle Targets");
        }
        *kind = "morph_target";
        return QCoreApplication::translate("AssetLibraryDock", "Other Morph Targets");
    }
    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "tif" || suffix == "tiff") {
        if (lower.contains("skin")) {
            *kind = "skin_texture";
            return QCoreApplication::translate("AssetLibraryDock", "Skin Textures");
        }
        *kind = "texture";
        return QCoreApplication::translate("AssetLibraryDock", "Other Textures");
    }
    if (suffix == "mhpose" || suffix == "json") {
        *kind = "metadata";
        return QCoreApplication::translate("AssetLibraryDock", "Poses and Catalogs");
    }
    return {};
}
}

AssetLibraryDock::AssetLibraryDock(const QString &assetRoot, QWidget *parent)
    : QDockWidget(tr("MakeHuman Resource Library"), parent),
      m_assetRoot(assetRoot)
{
    setObjectName("MakeHumanAssetLibraryDock");
    setMinimumWidth(250);
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *panel = new QWidget(this);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(5);

    auto *searchRow = new QHBoxLayout();
    m_search = new QLineEdit(panel);
    m_search->setPlaceholderText(tr("Search resources..."));
    auto *refresh = new QPushButton(tr("Rescan"), panel);
    searchRow->addWidget(m_search, 1);
    searchRow->addWidget(refresh);
    layout->addLayout(searchRow);

    m_tree = new QTreeWidget(panel);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    layout->addWidget(m_tree, 1);

    m_status = new QLabel(panel);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    setWidget(panel);

    connect(refresh, &QPushButton::clicked, this, &AssetLibraryDock::scanAssets);
    connect(m_search, &QLineEdit::textChanged, this, &AssetLibraryDock::filterItems);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *item, int) {
        if (!item || item->data(0, PathRole).isNull())
            return;
        emit assetActivated(item->data(0, PathRole).toString(),
                            item->data(0, KindRole).toString());
    });
    m_scanWatcher = new QFutureWatcher<QVariantList>(this);
    connect(m_scanWatcher, &QFutureWatcher<QVariantList>::finished, this, [this]() {
        const QVariantList entries = m_scanWatcher->result();
        QHash<QString, QTreeWidgetItem *> categories;
        QHash<QString, int> counts;
        for (const QVariant &entryValue : entries) {
            const QVariantMap entry = entryValue.toMap();
            const QString category = entry.value("category").toString();
            QTreeWidgetItem *parent = categories.value(category, nullptr);
            if (!parent) {
                parent = new QTreeWidgetItem(m_tree, QStringList{category});
                parent->setExpanded(true);
                categories.insert(category, parent);
            }
            auto *item = new QTreeWidgetItem(parent, QStringList{entry.value("name").toString()});
            item->setData(0, PathRole, entry.value("path"));
            item->setData(0, KindRole, entry.value("kind"));
            item->setToolTip(0, entry.value("relative").toString());
            ++counts[category];
        }
        for (auto it = categories.begin(); it != categories.end(); ++it) {
            it.value()->setText(0, QString("%1 (%2)").arg(it.key()).arg(counts.value(it.key())));
            it.value()->sortChildren(0, Qt::AscendingOrder);
        }
        m_tree->sortItems(0, Qt::AscendingOrder);
        m_status->setText(tr("%1 supported resources found.").arg(entries.size()));
        filterItems(m_search->text());
    });
    scanAssets();
}

void AssetLibraryDock::scanAssets()
{
    if (!m_scanWatcher || m_scanWatcher->isRunning())
        return;

    m_tree->clear();
    if (!QDir(m_assetRoot).exists()) {
        m_status->setText(tr("Resource folder not found. Expected: %1").arg(m_assetRoot));
        return;
    }

    m_status->setText(tr("Scanning MakeHuman resources..."));
    const QString root = m_assetRoot;
    m_scanWatcher->setFuture(QtConcurrent::run([root]() {
        QVariantList entries;
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QFileInfo info(path);
            const QString suffix = info.suffix().toLower();
            QString kind;
            const QString category = categoryFor(path, suffix, &kind);
            if (category.isEmpty())
                continue;

            QVariantMap entry;
            entry.insert("path", path);
            entry.insert("name", info.fileName());
            entry.insert("relative", QDir(root).relativeFilePath(path));
            entry.insert("kind", kind);
            entry.insert("category", category);
            entries.append(entry);
        }
        return entries;
    }));
}

void AssetLibraryDock::filterItems(const QString &query)
{
    const QString needle = query.trimmed();
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto *category = m_tree->topLevelItem(i);
        bool anyVisible = false;
        for (int j = 0; j < category->childCount(); ++j) {
            auto *item = category->child(j);
            const bool visible = needle.isEmpty() ||
                item->text(0).contains(needle, Qt::CaseInsensitive) ||
                item->toolTip(0).contains(needle, Qt::CaseInsensitive);
            item->setHidden(!visible);
            anyVisible = anyVisible || visible;
        }
        category->setHidden(!anyVisible);
    }
}
