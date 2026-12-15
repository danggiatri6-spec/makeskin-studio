#include "SkinAssetBrowserDialog.h"

#include "material/MhMatDocument.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFutureWatcher>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>

SkinAssetBrowserDialog::SkinAssetBrowserDialog(const QString& assetRoot, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("MakeHuman Skin Library"));
    resize(760, 520);

    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(
        "Installed MakeHuman materials with an existing diffuse texture are listed below. "
        "UV compatibility is not yet verified; applying a skin replaces the current 2D base texture.",
        this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *body = new QHBoxLayout();
    m_list = new QListWidget(this);
    m_list->setMinimumWidth(300);
    m_details = new QLabel(tr("Select a skin to inspect its material and texture paths."), this);
    m_details->setWordWrap(true);
    m_details->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    body->addWidget(m_list, 1);
    body->addWidget(m_details, 1);
    layout->addLayout(body, 1);

    auto *footer = new QHBoxLayout();
    m_status = new QLabel(this);
    m_applyButton = new QPushButton(tr("Apply Skin"), this);
    auto *close = new QPushButton(tr("Close"), this);
    m_applyButton->setDefault(true);
    m_applyButton->setEnabled(false);
    footer->addWidget(m_status, 1);
    footer->addWidget(m_applyButton);
    footer->addWidget(close);
    layout->addLayout(footer);

    m_status->setText(tr("Scanning installed MakeHuman skin materials..."));
    m_scanWatcher = new QFutureWatcher<QVariantMap>(this);
    connect(m_scanWatcher, &QFutureWatcher<QVariantMap>::finished, this, [this]() {
        const QVariantMap result = m_scanWatcher->result();
        const QVariantList items = result.value("items").toList();
        m_missingReferences = result.value("missing").toInt();
        for (const QVariant &value : items) {
            const QVariantMap entry = value.toMap();
            auto *item = new QListWidgetItem(entry.value("name").toString(), m_list);
            item->setData(Qt::UserRole, entry.value("texturePath"));
            item->setData(Qt::UserRole + 1, entry.value("materialPath"));
        }
        m_status->setText(QString(tr("%1 usable skins · %2 missing/invalid references · %3 materials scanned"))
                              .arg(m_list->count()).arg(m_missingReferences).arg(result.value("scanned").toInt()));
        if (m_list->count() == 0) {
            m_details->setText(
                "No usable MakeHuman skin materials were found.\\n\\n"
                "Run tools/Download-MakeHumanAssets.ps1 from the repository root, "
                "then reopen this browser. A material is listed only when its diffuse texture exists.");
        }
    });

    const QString root = assetRoot;
    m_scanWatcher->setFuture(QtConcurrent::run([root]() {
        QVariantMap result;
        QVariantList items;
        int scanned = 0;
        int missing = 0;
        if (QDir(root).exists()) {
            QDirIterator it(root, QStringList() << "*.mhmat",
                            QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString materialPath = it.next();
                ++scanned;
                makeskin::MhMatDocument material;
                std::string error;
                if (!material.loadFromFile(materialPath.toStdString(), &error))
                    continue;

                const auto diffuse = material.value("diffuseTexture");
                if (diffuse.empty()) {
                    ++missing;
                    continue;
                }
                const QString texturePath = QString::fromStdString(
                    makeskin::MhMatDocument::resolveTexturePath(
                        materialPath.toStdString(), diffuse));
                if (!QFileInfo::exists(texturePath)) {
                    ++missing;
                    continue;
                }

                QString displayName = QString::fromStdString(material.value("name"));
                if (displayName.isEmpty())
                    displayName = QFileInfo(materialPath).completeBaseName();
                QVariantMap entry;
                entry.insert("name", displayName);
                entry.insert("texturePath", texturePath);
                entry.insert("materialPath", materialPath);
                items.append(entry);
            }
        }
        result.insert("items", items);
        result.insert("scanned", scanned);
        result.insert("missing", missing);
        return result;
    }));

    connect(m_list, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current) {
                updateSelection(current);
                m_applyButton->setEnabled(current != nullptr);
            });
    connect(m_list, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                updateSelection(item);
                if (item) accept();
            });
    connect(m_applyButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
}

void SkinAssetBrowserDialog::updateSelection(QListWidgetItem *item)
{
    m_selectedTexture.clear();
    if (!item) return;
    const QString materialPath = item->data(Qt::UserRole + 1).toString();
    m_selectedTexture = item->data(Qt::UserRole).toString();
    m_details->setText(
        tr("Skin: ") + item->text() +
        "\n\nMaterial (.mhmat):\n" + materialPath +
        "\n\nDiffuse texture:\n" + m_selectedTexture +
        "\n\nCompatibility: UNVERIFIED\n" +
        tr("This texture may use a different UV layout from the currently loaded avatar."));
}

QString SkinAssetBrowserDialog::selectedTexturePath() const
{
    return m_selectedTexture;
}
