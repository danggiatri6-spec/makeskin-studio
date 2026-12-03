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
    auto *status = new QLabel(this);
    auto *apply = new QPushButton(tr("Apply Skin"), this);
    auto *close = new QPushButton(tr("Close"), this);
    apply->setDefault(true);
    apply->setEnabled(false);
    footer->addWidget(status, 1);
    footer->addWidget(apply);
    footer->addWidget(close);
    layout->addLayout(footer);

    int scanned = 0;
    if (QDir(assetRoot).exists()) {
        QDirIterator it(assetRoot, QStringList() << "*.mhmat",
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
                ++m_missingReferences;
                continue;
            }
            const QString texturePath = QString::fromStdString(
                makeskin::MhMatDocument::resolveTexturePath(
                    materialPath.toStdString(), diffuse));
            if (!QFileInfo::exists(texturePath)) {
                ++m_missingReferences;
                continue;
            }

            QString displayName = QString::fromStdString(material.value("name"));
            if (displayName.isEmpty())
                displayName = QFileInfo(materialPath).completeBaseName();
            auto *item = new QListWidgetItem(displayName, m_list);
            item->setData(Qt::UserRole, texturePath);
            item->setData(Qt::UserRole + 1, materialPath);
        }
    }

    status->setText(QString(tr("%1 usable skins · %2 missing/invalid references · %3 materials scanned"))
                        .arg(m_list->count()).arg(m_missingReferences).arg(scanned));
    if (m_list->count() == 0) {
        m_details->setText(
            "No usable MakeHuman skin materials were found.\n\n"
            "Run tools/Download-MakeHumanAssets.ps1 from the repository root, "
            "then reopen this browser. A material is listed only when its diffuse texture exists.");
    }

    connect(m_list, &QListWidget::currentItemChanged, this,
            [this, apply](QListWidgetItem *current) {
                updateSelection(current);
                apply->setEnabled(current != nullptr);
            });
    connect(m_list, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
                updateSelection(item);
                if (item) accept();
            });
    connect(apply, &QPushButton::clicked, this, &QDialog::accept);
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
        QStringLiteral("\n\nCompatibility: UNVERIFIED\n") +
        tr("This texture may use a different UV layout from the currently loaded avatar."));
}

QString SkinAssetBrowserDialog::selectedTexturePath() const
{
    return m_selectedTexture;
}
