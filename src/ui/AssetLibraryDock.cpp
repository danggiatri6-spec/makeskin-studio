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
#include <QHeaderView>
#include <QFile>
#include <QStringList>
#include <functional>
#include <QSignalBlocker>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };

QString packDisplayName(const QString &packId)
{
    if (packId == "makehuman-system-assets") return QObject::tr("MakeHuman System Assets");
    if (packId == "makehuman-skins-female") return QObject::tr("Natural Female Skins");
    if (packId == "makehuman-skins-male") return QObject::tr("Natural Male Skins");
    return packId;
}

QString kindDisplayName(const QString &kind)
{
    static const QHash<QString, QString> names = {
        {"skin_material", QObject::tr("Skin material")},
        {"skin_texture", QObject::tr("Skin texture")},
        {"model", QObject::tr("Avatar base mesh")},
        {"proxy_mesh", QObject::tr("Component mesh")},
        {"teeth_proxy", QObject::tr("Teeth component")},
        {"tongue_proxy", QObject::tr("Tongue component")},
        {"genital_proxy", QObject::tr("Optional genital component")},
        {"genital_mesh", QObject::tr("Optional genital mesh")},
        {"genital_material", QObject::tr("Optional genital material")},
        {"hair_proxy", QObject::tr("Hair component")},
        {"eyebrow_proxy", QObject::tr("Eyebrow component")},
        {"eyelash_proxy", QObject::tr("Eyelash component")},
        {"eye_proxy", QObject::tr("Eye component")},
        {"clothing_proxy", QObject::tr("Clothing component")},
        {"muscle_target", QObject::tr("Muscle morph")},
        {"face_target", QObject::tr("Facial morph")},
        {"morph_target", QObject::tr("Body morph")},
        {"eye_texture", QObject::tr("Eye texture")},
        {"hair_texture", QObject::tr("Hair texture")},
        {"eyebrow_texture", QObject::tr("Eyebrow texture")},
        {"eyelash_texture", QObject::tr("Eyelash texture")},
        {"teeth_texture", QObject::tr("Teeth texture")},
        {"tongue_texture", QObject::tr("Tongue texture")},
        {"genital_texture", QObject::tr("Optional genital texture")},
        {"clothing_texture", QObject::tr("Clothing texture")},
        {"metadata", QObject::tr("Pose / catalog")},
        {"material", QObject::tr("Material")},
        {"texture", QObject::tr("Texture")},
        {"proxy", QObject::tr("Proxy definition")}
    };
    return names.value(kind, kind);
}

QString categoryFor(const QString &relativePath, const QString &suffix, QString *kind)
{
    const QString lower = relativePath.toLower();
    const auto has = [&lower](const QStringList &terms) {
        for (const QString &term : terms) if (lower.contains(term)) return true;
        return false;
    };

    if (suffix == "mhmat") {
        if (has({"genital", "genitals", "penis", "vagina", "vulva", "testicle", "testes", "scrotum", "anus", "pubic"})) {
            *kind = "genital_material"; return QObject::tr("Optional Anatomy / Genital Materials");
        }
        if (has({"skin"})) { *kind = "skin_material"; return QObject::tr("Skin Materials"); }
        if (has({"eyebrow"})) { *kind = "eyebrow_material"; return QObject::tr("Eyebrow Materials"); }
        if (has({"eyelash"})) { *kind = "eyelash_material"; return QObject::tr("Eyelash Materials"); }
        if (has({"eye"})) { *kind = "eye_material"; return QObject::tr("Eye Materials"); }
        if (has({"hair"})) { *kind = "hair_material"; return QObject::tr("Hair Materials"); }
        if (has({"cloth", "dress", "shirt", "trouser", "shoe"})) {
            *kind = "clothing_material"; return QObject::tr("Clothing Materials");
        }
        *kind = "material"; return QObject::tr("Other Materials");
    }

    if (suffix == "obj") {
        if (has({"genital", "genitals", "penis", "vagina", "vulva", "testicle", "testes", "scrotum", "anus", "pubic"})) {
            *kind = "genital_mesh"; return QObject::tr("Optional Anatomy / Genital Meshes");
        }
        if (has({"proxy", "proxymesh", "clothes", "hair", "eyebrow", "eyelash", "teeth", "tongue"})) {
            *kind = "proxy_mesh"; return QObject::tr("Proxy and Component Meshes");
        }
        *kind = "model"; return QObject::tr("Avatar Base Meshes");
    }

    if (suffix == "proxy" || suffix == "mhclo") {
        if (has({"hair"})) { *kind = "hair_proxy"; return QObject::tr("Hair"); }
        if (has({"eyebrow"})) { *kind = "eyebrow_proxy"; return QObject::tr("Eyebrows"); }
        if (has({"eyelash"})) { *kind = "eyelash_proxy"; return QObject::tr("Eyelashes"); }
        if (has({"teeth", "tooth"})) { *kind = "teeth_proxy"; return QObject::tr("Standard Anatomy / Teeth"); }
        if (has({"tongue"})) { *kind = "tongue_proxy"; return QObject::tr("Standard Anatomy / Tongue"); }
        if (has({"genital", "genitals", "penis", "vagina", "vulva", "testicle", "testes", "scrotum", "anus", "pubic"})) {
            *kind = "genital_proxy"; return QObject::tr("Optional Anatomy / Genital Components");
        }
        if (has({"eye"})) { *kind = "eye_proxy"; return QObject::tr("Eyes"); }
        if (has({"cloth", "dress", "shirt", "trouser", "shoe"})) {
            *kind = "clothing_proxy"; return QObject::tr("Clothing and Shoes");
        }
        *kind = "proxy"; return QObject::tr("Body and Other Proxies");
    }

    if (suffix == "target") {
        if (has({"muscle", "chest", "pectoral", "back", "latissimus"})) {
            *kind = "muscle_target"; return QObject::tr("Muscle and Body Definition");
        }
        if (has({"face", "nose", "mouth", "eye", "brow", "cheek", "chin"})) {
            *kind = "face_target"; return QObject::tr("Facial Morph Targets");
        }
        *kind = "morph_target"; return QObject::tr("Body Morph Targets");
    }

    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "tif" || suffix == "tiff") {
        if (has({"skin"})) { *kind = "skin_texture"; return QObject::tr("Skin Textures"); }
        if (has({"eyebrow"})) { *kind = "eyebrow_texture"; return QObject::tr("Eyebrow Textures"); }
        if (has({"eyelash"})) { *kind = "eyelash_texture"; return QObject::tr("Eyelash Textures"); }
        if (has({"eye"})) { *kind = "eye_texture"; return QObject::tr("Eye Textures"); }
        if (has({"hair"})) { *kind = "hair_texture"; return QObject::tr("Hair Textures"); }
        if (has({"teeth", "tooth"})) { *kind = "teeth_texture"; return QObject::tr("Standard Anatomy / Teeth Textures"); }
        if (has({"tongue"})) { *kind = "tongue_texture"; return QObject::tr("Standard Anatomy / Tongue Textures"); }
        if (has({"genital", "genitals", "penis", "vagina", "vulva", "testicle", "testes", "scrotum", "anus", "pubic"})) {
            *kind = "genital_texture"; return QObject::tr("Optional Anatomy / Genital Textures");
        }
        if (has({"cloth", "dress", "shirt", "trouser", "shoe"})) {
            *kind = "clothing_texture"; return QObject::tr("Clothing Textures");
        }
        *kind = "texture"; return QObject::tr("Other Textures");
    }

    if (suffix == "mhpose" || suffix == "json") {
        *kind = "metadata"; return QObject::tr("Poses and Catalogs");
    }
    return {};
}

QString sourceGroupFor(const QString &relativePath)
{
    if (relativePath.startsWith("packs/")) return QObject::tr("MakeHuman Official Asset Packs");
    if (relativePath.startsWith("morphs/")) return QObject::tr("Bundled Morph Targets");
    if (relativePath.startsWith("models/")) return QObject::tr("Base Avatar Models");
    return QObject::tr("Other Bundled Resources");
}

QString packIdFor(const QString &relativePath)
{
    if (!relativePath.startsWith("packs/")) return {};
    const QStringList parts = relativePath.split('/');
    return parts.size() > 1 ? parts[1] : QString();
}
}

AssetLibraryDock::AssetLibraryDock(const QString &assetRoot, QWidget *parent)
    : QDockWidget(tr("Asset Library"), parent),
      m_assetRoot(assetRoot)
{
    setObjectName("MakeHumanAssetLibraryDock");
    setMinimumWidth(320);
    resize(380, 700);
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *panel = new QWidget(this);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(5);

    auto *searchRow = new QHBoxLayout();
    m_search = new QLineEdit(panel);
    m_search->setPlaceholderText(tr("Search by name, type or source..."));
    auto *refresh = new QPushButton(tr("Rescan"), panel);
    searchRow->addWidget(m_search, 1);
    searchRow->addWidget(refresh);
    layout->addLayout(searchRow);

    m_tree = new QTreeWidget(panel);
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels({tr("Resource"), tr("Type")});
    m_tree->setColumnWidth(0, 250);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(true);
    m_tree->setIndentation(16);
    layout->addWidget(m_tree, 1);

    m_status = new QLabel(panel);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    setWidget(panel);

    connect(refresh, &QPushButton::clicked, this, &AssetLibraryDock::scanAssets);
    connect(m_search, &QLineEdit::textChanged, this, &AssetLibraryDock::filterItems);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *item, int) {
        if (!item || item->data(0, PathRole).isNull()) return;
        if (item->flags().testFlag(Qt::ItemIsUserCheckable))
            item->setCheckState(0, item->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
        else
            emit assetActivated(item->data(0, PathRole).toString(),
                                item->data(0, KindRole).toString());
    });
    connect(m_tree, &QTreeWidget::itemChanged, this,
            [this](QTreeWidgetItem *item, int column) {
        if (!item || column != 0 || item->data(0, PathRole).isNull() ||
            !item->flags().testFlag(Qt::ItemIsUserCheckable)) return;
        emit assetToggled(item->data(0, PathRole).toString(),
                          item->data(0, KindRole).toString(),
                          item->checkState(0) == Qt::Checked);
    });
    scanAssets();
}

void AssetLibraryDock::scanAssets()
{
    const QSignalBlocker treeSignalBlocker(m_tree);
    m_tree->clear();
    QHash<QString, QTreeWidgetItem *> sourceNodes;
    QHash<QString, QTreeWidgetItem *> packNodes;
    QHash<QString, QTreeWidgetItem *> categoryNodes;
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
        const QString relative = QDir(m_assetRoot).relativeFilePath(path).replace('\\', '/');
        const QString suffix = info.suffix().toLower();
        QString kind;
        const QString category = categoryFor(relative, suffix, &kind);
        ++scanned;
        if (category.isEmpty()) continue;

        const QString sourceName = sourceGroupFor(relative);
        QTreeWidgetItem *source = sourceNodes.value(sourceName, nullptr);
        if (!source) {
            source = new QTreeWidgetItem(m_tree, QStringList{sourceName});
            source->setExpanded(true);
            sourceNodes.insert(sourceName, source);
        }

        const QString packId = packIdFor(relative);
        QTreeWidgetItem *parent = source;
        if (!packId.isEmpty()) {
            const QString packKey = sourceName + "/" + packId;
            parent = packNodes.value(packKey, nullptr);
            if (!parent) {
                parent = new QTreeWidgetItem(source, QStringList{packDisplayName(packId)});
                parent->setExpanded(true);
                parent->setToolTip(0, packId);
                packNodes.insert(packKey, parent);
            }
        }

        const QString categoryKey = sourceName + "/" + packId + "/" + category;
        QTreeWidgetItem *categoryNode = categoryNodes.value(categoryKey, nullptr);
        if (!categoryNode) {
            categoryNode = new QTreeWidgetItem(parent, QStringList{category});
            categoryNode->setExpanded(true);
            categoryNodes.insert(categoryKey, categoryNode);
        }

        auto *item = new QTreeWidgetItem(categoryNode, QStringList{info.fileName()});
        item->setData(0, PathRole, path);
        item->setData(0, KindRole, kind);
        item->setText(1, kindDisplayName(kind));
        // Only types with a defined load/unload path expose active checkboxes.
        if (kind == "skin_material" || kind == "skin_texture" || kind == "model") {
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(0, Qt::Unchecked);
        }
        item->setToolTip(0, tr("Type: %1\nSource path: %2").arg(kind, relative));
        ++counts[categoryKey];
        ++listed;
    }

    for (auto it = categoryNodes.begin(); it != categoryNodes.end(); ++it) {
        auto *node = it.value();
        const QString key = it.key();
        node->setText(0, QString("%1 (%2)").arg(node->text(0)).arg(counts.value(key)));
        node->sortChildren(0, Qt::AscendingOrder);
    }
    for (auto it = packNodes.begin(); it != packNodes.end(); ++it)
        it.value()->sortChildren(0, Qt::AscendingOrder);
    for (auto it = sourceNodes.begin(); it != sourceNodes.end(); ++it)
        it.value()->sortChildren(0, Qt::AscendingOrder);
    m_tree->sortItems(0, Qt::AscendingOrder);

    // Preserve runtime activation indicators when the user rescans the catalog.
    if (!m_activeSkinPath.isEmpty()) setAssetActive(m_activeSkinPath, m_activeSkinKind, true);
    if (!m_activeModelPath.isEmpty()) setAssetActive(m_activeModelPath, QStringLiteral("model"), true);
    m_status->setText(tr("%1 resources listed from %2 scanned files. Expand source > pack > category; double-click a supported item to load it.")
                          .arg(listed).arg(scanned));
    filterItems(m_search->text());
}

void AssetLibraryDock::setAssetActive(const QString &path, const QString &kind, bool active)
{
    const auto family = [](const QString &value) {
        if (value == "skin_material" || value == "skin_texture") return QStringLiteral("skin");
        if (value == "model") return QStringLiteral("model");
        return QString();
    };
    const QString targetFamily = family(kind);
    if (targetFamily.isEmpty()) return;

    if (active) {
        if (targetFamily == QStringLiteral("skin")) {
            m_activeSkinPath = path;
            m_activeSkinKind = kind;
        } else {
            m_activeModelPath = path;
        }
    } else if (targetFamily == QStringLiteral("skin") && m_activeSkinPath == path) {
        m_activeSkinPath.clear();
        m_activeSkinKind.clear();
    } else if (targetFamily == QStringLiteral("model") && m_activeModelPath == path) {
        m_activeModelPath.clear();
    }

    const QSignalBlocker blocker(m_tree);
    std::function<void(QTreeWidgetItem *)> visit = [&](QTreeWidgetItem *item) {
        if (!item) return;
        const QString itemPath = item->data(0, PathRole).toString();
        const QString itemKind = item->data(0, KindRole).toString();
        if (!itemPath.isEmpty() && family(itemKind) == targetFamily &&
            item->flags().testFlag(Qt::ItemIsUserCheckable)) {
            if (active)
                item->setCheckState(0, itemPath == path ? Qt::Checked : Qt::Unchecked);
            else if (itemPath == path)
                item->setCheckState(0, Qt::Unchecked);
        }
        for (int i = 0; i < item->childCount(); ++i) visit(item->child(i));
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) visit(m_tree->topLevelItem(i));
}

void AssetLibraryDock::filterItems(const QString &query)
{
    const QString needle = query.trimmed();
    std::function<bool(QTreeWidgetItem *)> apply = [&](QTreeWidgetItem *item) {
        bool childVisible = false;
        for (int i = 0; i < item->childCount(); ++i)
            childVisible = apply(item->child(i)) || childVisible;
        const bool selfMatch = needle.isEmpty() ||
            item->text(0).contains(needle, Qt::CaseInsensitive) ||
            item->text(1).contains(needle, Qt::CaseInsensitive) ||
            item->toolTip(0).contains(needle, Qt::CaseInsensitive);
        const bool visible = selfMatch || childVisible;
        item->setHidden(!visible);
        if (!needle.isEmpty() && childVisible) item->setExpanded(true);
        return visible;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        apply(m_tree->topLevelItem(i));
}
