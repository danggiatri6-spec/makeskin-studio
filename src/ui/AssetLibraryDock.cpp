#include "AssetLibraryDock.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace {
enum DataRole { PathRole = Qt::UserRole, KindRole = Qt::UserRole + 1 };
constexpr int ThumbnailSize = 76;

struct Category {
    const char *id;
    const char *label;
    const char *kind;
    const char *glyph;
};

const Category kCategories[] = {
    {"shape", "Shape", "shape", "SH"},
    {"skin", "Skin", "skin", "SK"},
    {"cloth", "Cloth", "cloth", "CL"},
    {"hair", "Hair", "hair", "HA"},
    {"shoes", "鞋子", "shoes", "SH"},
    {"accessories", "配饰", "accessory", "AC"}
};

QString normalized(const QString &value)
{
    return value.toLower().replace('\\', '/');
}

int categoryIndex(const QString &path, const QString &suffix,
                  const QHash<QString, int> &packCategories)
{
    QString p = normalized(path);

    // Use official pack manifests when a pack has one primary category. For
    // mixed packs, classify each asset using its own path inside the archive.
    static const QRegularExpression packPathRx(R"(^(?:community-packs|mh2-community-packs)/([^/]+)/)");
    const auto packMatch = packPathRx.match(p);
    if (packMatch.hasMatch()) {
        const auto it = packCategories.constFind(packMatch.captured(1));
        if (it != packCategories.cend())
            return it.value();
        p = p.mid(packMatch.capturedLength());
    }
    const QString name = QFileInfo(p).completeBaseName();

    if (p.contains("/shoe") || p.contains("/shoes") || p.contains("/boot") ||
        p.contains("/sandal") || name.contains("shoe") || name.contains("boot"))
        return 4;
    if (p.contains("/hair") || p.contains("hair_material") || p.contains("/eyebrow") || p.contains("/eyelash") ||
        p.contains("/beard") || p.contains("/moustache") ||
        name.contains("hair") || name.contains("eyebrow") || name.contains("eyelash") ||
        name.contains("beard") || name.contains("moustache"))
        return 3;
    if (p.contains("/skin") || p.contains("eye_material") || p.contains("/eyes") ||
        p.contains("/teeth") || p.contains("/tongue") ||
        (p.contains("mpfb2/textures/") || p.contains("mpfb2/uv_layers/") ||
         (p.contains("mpfb2/node_trees/") && p.contains("skin"))) ||
        name.contains("skin") ||
        name.contains("eye_material") || name.contains("teeth") || name.contains("tongue") ||
        (suffix == "mhmat" && p.contains("body")))
        return 1;
    // Some accessory packs are stored in MakeHuman's "clothes" folder
    // (notably horns and body parts), so use their pack identity first.
    if (p.contains("/bodyparts01/") || p.contains("/bodyparts02/") ||
        p.contains("/bodyparts03/") || p.contains("/bodyparts04/") ||
        p.contains("/bodyparts05/") || p.contains("/bodyparts06/") ||
        p.contains("/equipment") || p.contains("/glasses") || p.contains("/gloves") ||
        p.contains("/hats") || p.contains("/jewelry") || p.contains("/masks"))
        return 5;
    if (p.contains("/cloth") || p.contains("/clothes") || p.contains("clothes_material") || p.contains("/dress") ||
        p.contains("/shirt") || p.contains("/pants") || p.contains("/skirt") ||
        p.contains("/suit") || p.contains("/underwear") ||
        name.contains("dress") || name.contains("shirt") || name.contains("pants") ||
        name.contains("skirt") || name.contains("suit"))
        return 2;
    if (suffix == "target" || p.contains("/target") || p.contains("/morph") ||
        p.contains("/topolog") || p.contains("/proxy") || p.contains("/proxymesh") ||
        p.contains("/poses/") || p.contains("/rigs/") || p.contains("/expressions/") ||
        p.contains("/visemes/") || p.contains("/faceunits/") ||
        p.contains("/basemesh") || p.contains("/3dobjs/") || name == "base" || p.contains("/body") || p.contains("/head") ||
        name.contains("body") || name.contains("head") || name.contains("face"))
        return 0;
    return 5;
}

QString kindFor(int index, const QString &suffix)
{
    // OBJ files in clothing, hair, shoes and accessory packs are not avatar
    // base meshes. Keep them out of the destructive "load base mesh" path.
    if (suffix == "obj") {
        if (index == 0) return "model";
        if (index == 2 || index == 3 || index == 4) return "garment_mesh";
        if (index == 5) return "accessory_mesh";
        return "mesh_asset";
    }
    if (suffix == "proxy") return "proxy";
    if (suffix == "target" || suffix == "target.gz") return "morph_target";
    if (suffix == "mhpose" || suffix == "bvh") return "pose";
    if (index == 1 && suffix == "mhmat") return "skin_material";
    if (index == 1 && (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
                       suffix == "bmp" || suffix == "tif" || suffix == "tiff" ||
                       suffix == "webp")) return "skin_texture";
    if (index == 0) return "shape";
    if (index == 1) return "skin";
    if (index == 2) return "cloth";
    if (index == 3) return "hair";
    if (index == 4) return "shoes";
    return "accessory";
}

QString referencedPreview(const QString &assetPath)
{
    const QFileInfo info(assetPath);
    const QString suffix = info.suffix().toLower();
    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "tif" || suffix == "tiff" ||
        suffix == "webp")
        return assetPath;

    // MakeHuman/MPFB asset packs ship standardized PNG thumbnails with
    // the .thumb extension beside the corresponding asset definition.
    QString assetBaseName = info.completeBaseName();
    if (info.fileName().endsWith(".target.gz", Qt::CaseInsensitive))
        assetBaseName = info.fileName().left(info.fileName().size() - 10);
    const QString nativeThumb = info.dir().filePath(assetBaseName + ".thumb");
    if (QFileInfo::exists(nativeThumb))
        return nativeThumb;

    QFile file(assetPath);
    if (suffix == "target.gz")
        return {};
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    const QString text = QString::fromUtf8(file.read(128 * 1024));
    // MakeHuman clothing/proxy definitions can carry their own thumbnail
    // reference. Resolve it before material texture fallbacks.
    static const QRegularExpression thumbnailRx(
        R"(^\s*(?:thumbnail|thumbnail_file)\s+["']?([^\r\n"']+)\s*$)",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    const auto thumbnailMatch = thumbnailRx.match(text);
    if (thumbnailMatch.hasMatch()) {
        const QString thumbnail = QDir(info.absolutePath()).filePath(
            thumbnailMatch.captured(1).trimmed());
        if (QFileInfo::exists(thumbnail))
            return thumbnail;
    }

    static const QRegularExpression refRx(
        R"((?:diffuseTexture|texture|material|map_Kd)\s+["']?([^\r\n"']+))",
        QRegularExpression::CaseInsensitiveOption);
    auto it = refRx.globalMatch(text);
    while (it.hasNext()) {
        QString ref = it.next().captured(1).trimmed();
        if (ref.isEmpty()) continue;
        ref.replace('\\', '/');
        QString candidate = QDir(info.absolutePath()).filePath(ref);
        if (!QFileInfo::exists(candidate) && QFileInfo(candidate).suffix().isEmpty())
            candidate += ".mhmat";
        if (QFileInfo::exists(candidate)) {
            const QString ext = QFileInfo(candidate).suffix().toLower();
            if (ext == "mhmat") {
                QFile material(candidate);
                if (material.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    const QString mt = QString::fromUtf8(material.readAll());
                    QRegularExpression textureRx(
                        R"((?:diffuseTexture|texture)\s+["']?([^\r\n"']+))",
                        QRegularExpression::CaseInsensitiveOption);
                    auto match = textureRx.match(mt);
                    if (match.hasMatch()) {
                        const QString image = QDir(QFileInfo(candidate).absolutePath())
                                                  .filePath(match.captured(1).trimmed());
                        if (QFileInfo::exists(image)) return image;
                    }
                }
            } else if (ext == "png" || ext == "jpg" || ext == "jpeg" ||
                       ext == "bmp" || ext == "tif" || ext == "tiff" || ext == "webp") {
                return candidate;
            }
        }
    }
    return {};
}

QIcon thumbnailFor(const QString &assetPath, const QString &categoryGlyph)
{
    QImage image;
    const QString preview = referencedPreview(assetPath);
    if (!preview.isEmpty())
        image.load(preview);
    if (!image.isNull()) {
        QPixmap pixmap = QPixmap::fromImage(image.scaled(
            ThumbnailSize, ThumbnailSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        QPixmap canvas(ThumbnailSize, ThumbnailSize);
        canvas.fill(QColor(38, 42, 49));
        QPainter painter(&canvas);
        painter.drawPixmap((ThumbnailSize - pixmap.width()) / 2,
                           (ThumbnailSize - pixmap.height()) / 2, pixmap);
        return QIcon(canvas);
    }

    // Honest generated placeholder: it identifies the asset category but does
    // not pretend that a model render exists. The tooltip marks it as pending.
    QPixmap placeholder(ThumbnailSize, ThumbnailSize);
    placeholder.fill(QColor(47, 53, 63));
    QPainter painter(&placeholder);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(225, 230, 238));
    QFont font = painter.font();
    font.setBold(true);
    font.setPointSize(17);
    painter.setFont(font);
    painter.drawText(placeholder.rect(), Qt::AlignCenter, categoryGlyph);
    return QIcon(placeholder);
}
}

AssetLibraryDock::AssetLibraryDock(const QString &assetRoot, QWidget *parent)
    : QDockWidget(tr("MakeSkin Asset Library"), parent),
      m_assetRoot(assetRoot)
{
    setObjectName("MakeSkinAssetLibraryDock");
    setMinimumWidth(310);
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *panel = new QWidget(this);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(5);

    auto *searchRow = new QHBoxLayout();
    m_search = new QLineEdit(panel);
    m_search->setPlaceholderText(tr("Search Shape, Skin, Cloth, Hair..."));
    auto *refresh = new QPushButton(tr("Rescan"), panel);
    searchRow->addWidget(m_search, 1);
    searchRow->addWidget(refresh);
    layout->addLayout(searchRow);

    m_tree = new QTreeWidget(panel);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setIconSize(QSize(ThumbnailSize, ThumbnailSize));
    m_tree->setIndentation(18);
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

void AssetLibraryDock::scanAssets()
{
    m_tree->clear();
    QTreeWidgetItem *categories[6] = {};
    int counts[6] = {};
    for (int i = 0; i < 6; ++i) {
        categories[i] = new QTreeWidgetItem(m_tree, QStringList(tr(kCategories[i].label)));
        categories[i]->setExpanded(true);
    }
    int scanned = 0;
    int listed = 0;

    if (!QDir(m_assetRoot).exists()) {
        m_status->setText(tr("Resource folder not found. Expected: %1").arg(m_assetRoot));
        return;
    }

    QHash<QString, int> packCategories;
    QFile packManifest(QDir(m_assetRoot).filePath("asset-packs-manifest.json"));
    if (packManifest.open(QIODevice::ReadOnly)) {
        const QJsonDocument document = QJsonDocument::fromJson(packManifest.readAll());
        const QJsonArray packs = document.object().value("packs").toArray();
        for (const QJsonValue &value : packs) {
            const QJsonObject pack = value.toObject();
            const QString id = pack.value("id").toString();
            const QString category = pack.value("category").toString();
            int index = -1;
            if (category.compare("Shape", Qt::CaseInsensitive) == 0) index = 0;
            else if (category.compare("Skin", Qt::CaseInsensitive) == 0) index = 1;
            else if (category.compare("Cloth", Qt::CaseInsensitive) == 0) index = 2;
            else if (category.compare("Hair", Qt::CaseInsensitive) == 0) index = 3;
            else if (category == QString::fromUtf8("鞋子")) index = 4;
            else if (category == QString::fromUtf8("配饰")) index = 5;
            if (!id.isEmpty() && index >= 0 && id != "makehuman_system_assets")
                packCategories.insert(id, index);
        }
    }

    QFile mh2Manifest(QDir(m_assetRoot).filePath("mh2-community-download-manifest.json"));
    if (mh2Manifest.open(QIODevice::ReadOnly)) {
        const QJsonDocument document = QJsonDocument::fromJson(mh2Manifest.readAll());
        const QJsonArray packs = document.object().value("packs").toArray();
        for (const QJsonValue &value : packs) {
            const QJsonObject pack = value.toObject();
            const QString id = pack.value("id").toString();
            const QString category = pack.value("category").toString();
            int index = -1;
            if (category.compare("Shape", Qt::CaseInsensitive) == 0) index = 0;
            else if (category.compare("Skin", Qt::CaseInsensitive) == 0) index = 1;
            else if (category.compare("Cloth", Qt::CaseInsensitive) == 0) index = 2;
            else if (category.compare("Hair", Qt::CaseInsensitive) == 0) index = 3;
            else if (category == QString::fromUtf8("鞋子")) index = 4;
            else if (category == QString::fromUtf8("配饰")) index = 5;
            if (!id.isEmpty() && index >= 0)
                packCategories.insert(id, index);
        }
    }

    const QStringList supported = {
        "*.mhclo", "*.proxy", "*.mhmat", "*.target", "*.target.gz", "*.obj", "*.mhpose",
        "*.bvh", "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tif", "*.tiff", "*.webp"
    };
    QDirIterator it(m_assetRoot, supported, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo info(path);
        QString suffix = info.suffix().toLower();
        if (info.fileName().endsWith(".target.gz", Qt::CaseInsensitive))
            suffix = "target.gz";
        ++scanned;

        const QString relative = QDir(m_assetRoot).relativeFilePath(path);
        const int index = categoryIndex(relative, suffix, packCategories);
        auto *item = new QTreeWidgetItem(categories[index]);
        const QString displayName = info.fileName().endsWith(".target.gz", Qt::CaseInsensitive)
            ? info.fileName().left(info.fileName().size() - 10)
            : info.completeBaseName();
        item->setText(0, displayName);
        item->setIcon(0, thumbnailFor(path, QString::fromLatin1(kCategories[index].glyph)));
        item->setData(0, PathRole, path);
        item->setData(0, KindRole, kindFor(index, suffix));
        const QString preview = referencedPreview(path);
        item->setToolTip(0, relative + (preview.isEmpty()
            ? tr("\\nThumbnail: generated category placeholder; model preview pending.")
            : tr("\\nThumbnail source: %1").arg(QDir(m_assetRoot).relativeFilePath(preview))));
        item->setSizeHint(0, QSize(0, ThumbnailSize + 12));
        ++counts[index];
        ++listed;
    }

    for (int i = 0; i < 6; ++i) {
        categories[i]->setText(0, QString("%1 (%2)")
            .arg(tr(kCategories[i].label)).arg(counts[i]));
        categories[i]->sortChildren(0, Qt::AscendingOrder);
    }
    m_status->setText(tr("%1 assets listed from %2 files. Real source thumbnails are shown when available; category placeholders are marked as preview pending.")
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
                item->toolTip(0).contains(needle, Qt::CaseInsensitive) ||
                category->text(0).contains(needle, Qt::CaseInsensitive);
            item->setHidden(!visible);
            anyVisible = anyVisible || visible;
        }
        category->setHidden(!anyVisible);
    }
}
