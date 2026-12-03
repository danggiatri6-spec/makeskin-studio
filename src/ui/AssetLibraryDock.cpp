#include "AssetLibraryDock.h"
#include "assets/AssetRecord.h"
#include "material/MhMatDocument.h"
#include "material/MhProxyDocument.h"
#include "material/MorphTargetDocument.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QList>
#include <QPair>
#include <array>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <utility>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };

QString providerIdFor(const QString &root)
{
    const QString name = QFileInfo(root).fileName().toLower();
    if (name == "makehuman" || name == "makehuman2" || name == "mpfb2" ||
        name == "mb-lab" || name == "mblab" || name == "makeskin" || name == "maketarget")
        return (name == "mblab" || name == "mb-lab") ? QStringLiteral("mb_lab") : name;
    return QStringLiteral("user_import");
}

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
    if (suffix == "target" || suffix == "ptarget" ||
        (suffix == "gz" && (lower.endsWith(".target.gz") || lower.endsWith(".ptarget.gz")))) {
        *kind = lower.endsWith(".ptarget") || lower.endsWith(".ptarget.gz")
                    ? "proxy_morph_target"
                    : (lower.contains("muscle") || lower.contains("chest") || lower.contains("back")
                        ? "muscle_target" : "morph_target");
        return *kind == "muscle_target" ? QObject::tr("Muscle Targets") : QObject::tr("Morph Targets");
    }
    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "tif" || suffix == "tiff" ||
        suffix == "webp" || suffix == "tga") {
        *kind = lower.contains("skin") ? "skin_texture" : "texture";
        return *kind == "skin_texture" ? QObject::tr("Skin Textures") : QObject::tr("Other Textures");
    }
    if (suffix == "mhpose" || suffix == "json" ||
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
    m_userRoots = settings.value("resourceLibrary/userRoots").toStringList();
    for (const QString &root : m_userRoots) {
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

    if (!m_userRoots.contains(normalized)) m_userRoots.append(normalized);
    QSettings().setValue("resourceLibrary/userRoots", m_userRoots);
    scanAssets();
}

void AssetLibraryDock::scanAssets()
{
    m_tree->clear();
    int scanned = 0;
    int listed = 0;
    int missingRoots = 0;

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appData);
    const QString registryPath = QDir(appData).filePath("asset-registry.json");
    QJsonObject registry;
    QFile registryInput(registryPath);
    if (registryInput.open(QIODevice::ReadOnly)) {
        const QJsonDocument existing = QJsonDocument::fromJson(registryInput.readAll());
        if (existing.isObject()) registry = existing.object();
    }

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
            const QString lower = path.toLower();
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
            const QString providerId = providerIdFor(root);
            const QString identityPath = providerId == "user_import"
                ? QDir::cleanPath(root) + "/" + relative : relative;
            const QString stableId = AssetRecord::stableId(providerId, identityPath);
            AssetRecord record = AssetRecord::fromJson(registry.value(stableId).toObject());
            record.id = stableId;
            record.providerId = providerId;
            record.assetType = kind;
            if (suffix == "mhclo") record.assetType = "clothing";
            if (suffix == "proxy") record.assetType = "proxy";
            record.nativeFormat = lower.endsWith(".target.gz") ? "target.gz" :
                                  (lower.endsWith(".ptarget.gz") ? "ptarget.gz" : suffix);
            record.filePath = QFileInfo(path).absoluteFilePath();
            record.relativePath = relative;
            record.formatParseStatus = "uninspected";
            record.parserDiagnostics.clear();
            record.dependencies.clear();
            record.materialChannels.clear();
            record.compatibilityReasons.clear();
            if (suffix == "mhmat" || suffix == "mhclo" || suffix == "proxy" ||
                suffix == "target" || suffix == "ptarget" ||
                lower.endsWith(".target.gz") || lower.endsWith(".ptarget.gz")) {
                record.licenseId = "unknown";
                record.author.clear();
                record.meshProfileId.clear();
                record.compatibilityStatus = "unknown";
            }

            if (suffix == "mhmat") {
                makeskin::MhMatDocument material;
                std::string parseError;
                if (material.loadFromFile(path.toStdString(), &parseError)) {
                    record.formatParseStatus = "parsed";
                    if (!material.author().empty()) record.author = QString::fromStdString(material.author());
                    if (!material.license().empty()) record.licenseId = QString::fromStdString(material.license());
                    for (const auto &texture : material.textureReferences(path.toStdString())) {
                        record.materialChannels.append(QString::fromStdString(texture.key));
                        const QString dependency = QDir(root).relativeFilePath(
                            QString::fromStdString(texture.resolvedPath));
                        record.dependencies.append(dependency);
                        if (!QFileInfo::exists(QString::fromStdString(texture.resolvedPath)))
                            record.parserDiagnostics.append(tr("Missing material texture: %1").arg(dependency));
                    }
                    for (const char *key : {"diffuseColor", "ambientColor", "specularColor", "emissiveColor"}) {
                        if (material.values(key).empty()) continue;
                        std::array<float, 3> color{};
                        record.materialChannels.append(QString::fromLatin1(key));
                        if (!material.color3(key, &color))
                            record.parserDiagnostics.append(tr("Invalid RGB value for MHMAT key: %1").arg(QString::fromLatin1(key)));
                    }
                    for (const char *key : {"shininess", "roughness", "metallic", "opacity",
                                            "diffuseIntensity", "specularIntensity",
                                            "normalmapIntensity", "bumpmapIntensity"}) {
                        if (material.values(key).empty()) continue;
                        float value = 0.f;
                        record.materialChannels.append(QString::fromLatin1(key));
                        if (!material.scalar(key, &value))
                            record.parserDiagnostics.append(tr("Invalid numeric value for MHMAT key: %1").arg(QString::fromLatin1(key)));
                    }
                    for (const char *key : {"transparent", "backfaceCull", "sssEnabled"}) {
                        if (material.values(key).empty()) continue;
                        bool value = false;
                        record.materialChannels.append(QString::fromLatin1(key));
                        if (!material.boolean(key, &value))
                            record.parserDiagnostics.append(tr("Invalid boolean value for MHMAT key: %1").arg(QString::fromLatin1(key)));
                    }
                    if (!record.parserDiagnostics.isEmpty())
                        record.formatParseStatus = "parsed_with_warnings";
                } else {
                    record.formatParseStatus = "error";
                    record.parserDiagnostics.append(QString::fromStdString(parseError));
                }
            } else if (suffix == "mhclo" || suffix == "proxy") {
                makeskin::MhProxyDocument proxy;
                std::string parseError;
                if (proxy.loadFromFile(path.toStdString(), &parseError)) {
                    record.formatParseStatus = "parsed";
                    if (!proxy.author().empty()) record.author = QString::fromStdString(proxy.author());
                    if (!proxy.license().empty()) record.licenseId = QString::fromStdString(proxy.license());
                    if (!proxy.baseMesh().empty()) record.meshProfileId = QString::fromStdString(proxy.baseMesh());
                    const QList<QPair<QString, QString>> refs = {
                        {QString::fromStdString(proxy.objFile()), ".obj"},
                        {QString::fromStdString(proxy.materialFile()), ".mhmat"},
                        {QString::fromStdString(proxy.vertexBoneWeightsFile()), ""}
                    };
                    for (const auto &dependency : refs) {
                        const QString &reference = dependency.first;
                        if (reference.isEmpty()) continue;
                        const QString resolved = QString::fromStdString(
                            makeskin::MhProxyDocument::resolveReferencePath(path.toStdString(),
                                                                             reference.toStdString(),
                                                                             dependency.second.toStdString()));
                        record.dependencies.append(resolved);
                        if (!QFileInfo::exists(resolved))
                            record.parserDiagnostics.append(tr("Missing MHCLO dependency: %1").arg(reference));
                    }
                    record.compatibilityStatus = "candidate";
                    record.compatibilityReasons = {proxy.hasFittingData()
                        ? tr("Fitting mappings parsed; base-mesh topology and vertex order still require validation.")
                        : tr("Metadata parsed, but no vertex fitting map was found.")};
                    if (!record.parserDiagnostics.isEmpty())
                        record.formatParseStatus = "parsed_with_warnings";
                } else {
                    record.formatParseStatus = "error";
                    record.parserDiagnostics.append(QString::fromStdString(parseError));
                    record.compatibilityStatus = "unknown";
                }
            } else if (suffix == "target" || suffix == "ptarget" ||
                       lower.endsWith(".target.gz") || lower.endsWith(".ptarget.gz")) {
                makeskin::MorphTargetDocument target;
                std::string parseError;
                if (target.loadFromFile(path.toStdString(), &parseError)) {
                    record.formatParseStatus = "parsed";
                    if (!target.baseMesh().empty()) record.meshProfileId = QString::fromStdString(target.baseMesh());
                    record.compatibilityStatus = "candidate";
                    record.compatibilityReasons = {target.baseMesh().empty()
                        ? tr("Sparse target parsed, but it does not declare a base mesh.")
                        : tr("Sparse vertex deltas parsed; exact base-mesh topology and vertex order still require validation.")};
                } else {
                    record.formatParseStatus = "error";
                    record.parserDiagnostics.append(QString::fromStdString(parseError));
                    record.compatibilityStatus = "unknown";
                }
            }
            if (record.licenseId.isEmpty()) record.licenseId = "unknown";
            if (record.compatibilityStatus.isEmpty()) record.compatibilityStatus = "unknown";
            registry.insert(stableId, record.toJson());

            auto *item = new QTreeWidgetItem(categoryItem, QStringList{info.fileName()});
            item->setData(0, PathRole, path);
            item->setData(0, KindRole, kind);
            item->setToolTip(0, tr("Source: %1\nRelative path: %2\nFormat: %3\nAsset ID: %4\nLicense: %5\nCompatibility: %6")
                                  .arg(provider, relative, suffix.toUpper(), stableId,
                                       record.licenseId, record.compatibilityStatus) +
                                  QString("\nParser: %1").arg(record.formatParseStatus) +
                                  (record.parserDiagnostics.isEmpty() ? QString() :
                                       QString("\nDiagnostics: %1").arg(record.parserDiagnostics.join("; "))));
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

    QSaveFile registryOutput(registryPath);
    const bool registrySaved = registryOutput.open(QIODevice::WriteOnly) &&
        registryOutput.write(QJsonDocument(registry).toJson(QJsonDocument::Indented)) >= 0 &&
        registryOutput.commit();

    m_tree->sortItems(0, Qt::AscendingOrder);
    m_status->setText(tr("%1 resources listed; %2 files inspected across %3 roots (%4 missing). Unknown compatibility is never auto-applied. Registry: %5.")
                          .arg(listed).arg(scanned).arg(m_assetRoots.size()).arg(missingRoots)
                          .arg(registrySaved ? tr("saved") : tr("not saved")));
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
