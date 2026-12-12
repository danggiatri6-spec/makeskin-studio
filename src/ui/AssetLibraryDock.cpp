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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };

QString categoryFor(const QString &path, const QString &suffix, QString *kind)
{
    const QString lower = path.toLower();
    if (suffix == "mhmat" || suffix == "mtl") {
        if (lower.contains("skin") || lower.contains("skins")) {
            *kind = "skin_material";
            return QCoreApplication::translate("AssetLibraryDock", "Skin Materials");
        }
        if (lower.contains("hair")) {
            *kind = "hair_material";
            return QCoreApplication::translate("AssetLibraryDock", "Hair Materials");
        }
        *kind = "material";
        return QCoreApplication::translate("AssetLibraryDock", "Other Materials");
    }
    if (suffix == "mhclo") {
        *kind = "clothing";
        return QCoreApplication::translate("AssetLibraryDock", "Clothes and Wearables");
    }
    if (suffix == "proxy") {
        *kind = "proxy";
        return QCoreApplication::translate("AssetLibraryDock", "Proxies and Topologies");
    }
    if (suffix == "obj" || suffix == "gltf" || suffix == "glb" ||
        suffix == "dae" || suffix == "fbx") {
        *kind = "model";
        return QCoreApplication::translate("AssetLibraryDock", "Meshes and Models");
    }
    if (suffix == "bvh" || suffix == "mhpose") {
        *kind = "pose";
        return QCoreApplication::translate("AssetLibraryDock", "Poses and Animations");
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
    if (suffix == "tga" || suffix == "webp" || suffix == "dds" || suffix == "exr") {
        *kind = "texture";
        return QCoreApplication::translate("AssetLibraryDock", "Other Textures");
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
    scanAssets();
}

void AssetLibraryDock::loadCatalogMetadata()
{
    m_licenseByPath.clear();
    m_authorByPath.clear();
    m_sourceByPath.clear();
    m_compatibilityByPath.clear();

    QFile catalog(QDir(m_assetRoot).filePath("asset-catalog.json"));
    if (!catalog.open(QIODevice::ReadOnly))
        return;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(catalog.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return;

    const QJsonArray entries = document.object().value("entries").toArray();
    for (const QJsonValue &value : entries) {
        const QJsonObject entry = value.toObject();
        const QString path = entry.value("relativePath").toString();
        if (path.isEmpty())
            continue;
        m_licenseByPath.insert(path, entry.value("license").toString());
        m_authorByPath.insert(path, entry.value("author").toString());
        m_sourceByPath.insert(path, entry.value("sourceUrl").toString());
        m_compatibilityByPath.insert(path, entry.value("compatibility").toString());
    }
}

void AssetLibraryDock::scanAssets()
{
    loadCatalogMetadata();
    m_tree->clear();
    QHash<QString, QTreeWidgetItem *> categories;
    QHash<QString, int> counts;
    int scanned = 0;
    int listed = 0;

    if (!QDir(m_assetRoot).exists()) {
        m_status->setText(tr("Resource folder not found. Expected: %1").arg(m_assetRoot));
        return;
    }

    QDirIterator it(m_assetRoot, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo info(path);
        const QString suffix = info.suffix().toLower();
        QString kind;
        const QString category = categoryFor(path, suffix, &kind);
        ++scanned;
        if (category.isEmpty())
            continue;

        QTreeWidgetItem *parent = categories.value(category, nullptr);
        if (!parent) {
            parent = new QTreeWidgetItem(m_tree, QStringList{category});
            parent->setExpanded(true);
            categories.insert(category, parent);
        }
        const QString relative = QDir(m_assetRoot).relativeFilePath(path);
        auto *item = new QTreeWidgetItem(parent, QStringList(info.fileName()));
        item->setData(0, PathRole, path);
        item->setData(0, KindRole, kind);
        QString details = relative;
        const QString license = m_licenseByPath.value(relative);
        const QString author = m_authorByPath.value(relative);
        const QString source = m_sourceByPath.value(relative);
        const QString compatibility = m_compatibilityByPath.value(relative);
        if (!license.isEmpty()) details += "\\nLicense: " + license;
        if (!author.isEmpty()) details += "\\nAuthor: " + author;
        if (!source.isEmpty()) details += "\\nSource: " + source;
        if (!compatibility.isEmpty()) details += "\\nCompatibility: " + compatibility;
        item->setToolTip(0, details);
        ++counts[category];
        ++listed;
    }

    for (auto it = categories.begin(); it != categories.end(); ++it) {
        it.value()->setText(0, QString("%1 (%2)").arg(it.key()).arg(counts.value(it.key())));
        it.value()->sortChildren(0, Qt::AscendingOrder);
    }
    m_tree->sortItems(0, Qt::AscendingOrder);
    m_status->setText(tr("%1 resources listed from %2 scanned files. Double-click an item to open supported assets.")
                          .arg(listed).arg(scanned));
    filterItems(m_search->text());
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
