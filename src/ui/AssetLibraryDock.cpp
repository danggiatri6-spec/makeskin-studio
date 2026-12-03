#include "AssetLibraryDock.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };

QString providerLabel(const QString &root)
{
    const QString name = QFileInfo(root).fileName();
    if (name.compare("makehuman", Qt::CaseInsensitive) == 0) return "MakeHuman";
    if (name.compare("makehuman2", Qt::CaseInsensitive) == 0) return "MakeHuman 2";
    if (name.compare("mpfb2", Qt::CaseInsensitive) == 0) return "MPFB2";
    if (name.compare("mb-lab", Qt::CaseInsensitive) == 0 ||
        name.compare("mblab", Qt::CaseInsensitive) == 0) return "MB-Lab";
    if (name.compare("makeskin", Qt::CaseInsensitive) == 0) return "MakeSkin";
    if (name.compare("maketarget", Qt::CaseInsensitive) == 0) return "MakeTarget";
    return QString("User Resources — %1").arg(name.isEmpty() ? root : name);
}

QString categoryFor(const QString &path, const QString &suffix, QString *kind)
{
    const QString lower = path.toLower();
    if (suffix == "mhmat" || suffix == "mtl") {
        *kind = lower.contains("skin") ? "skin_material" : "material";
        return *kind == "skin_material" ? QObject::tr("Skin Materials") : QObject::tr("Materials");
    }
    if (suffix == "obj" || suffix == "fbx" || suffix == "gltf" ||
        suffix == "glb" || suffix == "dae" || suffix == "ply") {
        *kind = "model";
        return QObject::tr("Avatar and Part Models");
    }
    if (suffix == "proxy" || suffix == "mhclo") {
        *kind = "proxy";
        return QObject::tr("Proxies, Clothing and Parts");
    }
    if (suffix == "target" || suffix == "gz") {
        *kind = lower.contains("muscle") || lower.contains("chest") || lower.contains("back")
                    ? "muscle_target" : "morph_target";
        return *kind == "muscle_target" ? QObject::tr("Muscle Targets") : QObject::tr("Morph Targets");
    }
    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "tif" || suffix == "tiff" ||
        suffix == "webp" || suffix == "tga") {
        *kind = lower.contains("skin") ? "skin_texture" : "texture";
        return *kind == "skin_texture" ? QObject::tr("Skin Textures") : QObject::tr("Other Textures");
    }
    if (suffix == "mhpose" || suffix == "json" || suffix == "mh rig" ||
        suffix == "mhw" || suffix == "bvh") {
        *kind = "metadata";
        return QObject::tr("Rigs, Poses and Metadata");
    }
    return {};
}
}

AssetLibraryDock::AssetLibraryDock(const QStringList &assetRoots, QWidget *parent)
    : QDockWidget(tr("Unified Avatar Resource Library"), parent),
      m_assetRoots(assetRoots)
{
    setObjectName("UnifiedAvatarResourceLibraryDock");
    setMinimumWidth(280);
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    QSettings settings;
    const QStringList savedRoots = settings.value("resourceLibrary/userRoots").toStringList();
    for (const QString &root : savedRoots) {
        if (!root.isEmpty() && !m_assetRoots.contains(root))
            m_assetRoots.append(root);
    }

    auto *panel = new QWidget(this);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(5);

    auto *searchRow = new QHBoxLayout();
    m_search = new QLineEdit(panel);
    m_search->setPlaceholderText(tr("Search name, source or path..."));
    auto *addFolder = new QPushButton(tr("Add Folder"), panel);
    auto *refresh = new QPushButton(tr("Rescan"), panel);
    searchRow->addWidget(m_search, 1);
    searchRow->addWidget(addFolder);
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

    connect(addFolder, &QPushButton::clicked, this, &AssetLibraryDock::addResourceFolder);
    connect(refresh, &QPushButton::clicked, this, &AssetLibraryDock::scanAssets);
    connect(m_search, &QLineEdit::textChanged, this, &AssetLibraryDock::filterItems);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *item, int) {
        if (!item || item->data(0, PathRole).isNull()) return;
        emit assetActivated(item->data(0, PathRole).toString(),
                            item->data(0, KindRole).toString());
    });
    scanAssets();
}

void AssetLibraryDock::addResourceFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Add Resource Folder"));
    if (folder.isEmpty()) return;
    const QString normalized = QDir::cleanPath(folder);
    if (!m_assetRoots.contains(normalized))
        m_assetRoots.append(normalized);

    QStringList userRoots;
    for (const QString &root : m_assetRoots) {
        bool bundled = false;
        for (const QString &candidate : m_assetRoots.mid(0, m_assetRoots.size() - 1)) {
            if (root == candidate) { bundled = true; break; }
        }
        if (!bundled && root != normalized) userRoots.append(root);
    }
    userRoots.append(normalized);
    QSettings().setValue("resourceLibrary/userRoots", userRoots);
    scanAssets();
}

void AssetLibraryDock::scanAssets()
{
    m_tree->clear();
    int scanned = 0;
    int listed = 0;
    int missingRoots = 0;

    for (const QString &root : std::as_const(m_assetRoots)) {
        if (!QDir(root).exists()) { ++missingRoots; continue; }
        const QString provider = providerLabel(root);
        auto *providerItem = new QTreeWidgetItem(m_tree, QStringList{provider});
        providerItem->setExpanded(true);
        QHash<QString, QTreeWidgetItem *> categories;
        QHash<QString, int> counts;

        QDirIterator it(root, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QFileInfo info(path);
            const QString suffix = info.suffix().toLower();
            QString kind;
            const QString category = categoryFor(path, suffix, &kind);
            ++scanned;
            if (category.isEmpty()) continue;

            QTreeWidgetItem *categoryItem = categories.value(category, nullptr);
            if (!categoryItem) {
                categoryItem = new QTreeWidgetItem(providerItem, QStringList{category});
                categoryItem->setExpanded(true);
                categories.insert(category, categoryItem);
            }
            const QString relative = QDir(root).relativeFilePath(path);
            auto *item = new QTreeWidgetItem(categoryItem, QStringList{info.fileName()});
            item->setData(0, PathRole, path);
            item->setData(0, KindRole, kind);
            item->setToolTip(0, tr("Source: %1\nRelative path: %2\nFormat: %3\nCompatibility: Unknown — inspect before applying")
                                  .arg(provider, relative, suffix.toUpper()));
            ++counts[category];
            ++listed;
        }
        for (auto itCategory = categories.begin(); itCategory != categories.end(); ++itCategory) {
            itCategory.value()->setText(0, QString("%1 (%2)").arg(itCategory.key()).arg(counts.value(itCategory.key())));
            itCategory.value()->sortChildren(0, Qt::AscendingOrder);
        }
        if (categories.isEmpty()) {
            delete providerItem;
        } else {
            providerItem->sortChildren(0, Qt::AscendingOrder);
        }
    }

    m_tree->sortItems(0, Qt::AscendingOrder);
    m_status->setText(tr("%1 resources listed; %2 files inspected across %3 roots (%4 missing). Unknown compatibility is never auto-applied.")
                          .arg(listed).arg(scanned).arg(m_assetRoots.size()).arg(missingRoots));
    filterItems(m_search->text());
}

void AssetLibraryDock::filterItems(const QString &query)
{
    const QString needle = query.trimmed();
    for (int p = 0; p < m_tree->topLevelItemCount(); ++p) {
        auto *provider = m_tree->topLevelItem(p);
        bool providerVisible = false;
        for (int c = 0; c < provider->childCount(); ++c) {
            auto *category = provider->child(c);
            bool categoryVisible = false;
            for (int j = 0; j < category->childCount(); ++j) {
                auto *item = category->child(j);
                const bool visible = needle.isEmpty() ||
                    item->text(0).contains(needle, Qt::CaseInsensitive) ||
                    item->toolTip(0).contains(needle, Qt::CaseInsensitive) ||
                    category->text(0).contains(needle, Qt::CaseInsensitive) ||
                    provider->text(0).contains(needle, Qt::CaseInsensitive);
                item->setHidden(!visible);
                categoryVisible = categoryVisible || visible;
            }
            category->setHidden(!categoryVisible);
            providerVisible = providerVisible || categoryVisible;
        }
        provider->setHidden(!providerVisible);
    }
}
