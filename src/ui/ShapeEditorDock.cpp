#include "ShapeEditorDock.h"
#include "Preview3D.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>
#include <QSignalBlocker>\n#include <algorithm>

ShapeEditorDock::ShapeEditorDock(Preview3D *preview, const QString &assetRoot,
                                 QWidget *parent)
    : QDockWidget(tr("Shape Editor — MPFB2"), parent),
      m_preview(preview),
      m_targetRoot(QDir(assetRoot).filePath("mpfb2/targets"))
{
    setObjectName(QStringLiteral("ShapeEditorDock"));
    if (QDir(m_targetRoot).exists()) {
        QDirIterator scan(m_targetRoot, QStringList{"*.target", "*.target.gz"},
                          QDir::Files, QDirIterator::Subdirectories);
        while (scan.hasNext()) {
            const QString path = scan.next();
            const QString fileName = QFileInfo(path).fileName();
            const QString baseName = fileName.endsWith(".target.gz")
                ? fileName.left(fileName.size() - 10)
                : QFileInfo(fileName).completeBaseName();
            if (!m_targetFiles.contains(baseName))
                m_targetFiles.insert(baseName, path);
        }
    }
    setMinimumWidth(370);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    m_layout = new QVBoxLayout(content);
    m_layout->setContentsMargins(8, 8, 8, 8);
    m_layout->setSpacing(8);
    m_status = new QLabel(tr("Import MPFB2 Shape assets, then load a compatible hm08 base mesh."), content);
    m_status->setWordWrap(true);
    m_layout->addWidget(m_status);
    scroll->setWidget(content);
    setWidget(scroll);
    if (!buildFromMetadata())
        m_status->setText(tr("MPFB2 target.json is missing or invalid. Run tools/Import-MPFB2ShapeAssets.ps1."));
}

QString ShapeEditorDock::findTarget(const QString &name) const
{
    return m_targetFiles.value(name);
}

bool ShapeEditorDock::buildFromMetadata()
{
    QFile file(QDir(m_targetRoot).filePath("target.json"));
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) return false;

    const auto root = doc.object();
    QStringList sections = root.keys();
    sections.sort(Qt::CaseInsensitive);
    int total = 0;
    for (const QString &sectionName : sections) {
        const auto section = root.value(sectionName).toObject();
        auto *group = new QGroupBox(section.value("label").toString(sectionName), this);
        auto *groupLayout = new QVBoxLayout(group);
        const auto categories = section.value("categories").toArray();
        for (const auto &categoryValue : categories) {
            const auto category = categoryValue.toObject();
            const auto opposites = category.value("opposites").toObject();
            const QString label = category.value("label").toString(category.value("name").toString());
            const bool sided = category.value("has_left_and_right").toBool(false);
            const QStringList sides = sided ? QStringList{"left", "right"} : QStringList{"unsided"};
            for (const QString &side : sides) {
                const QString lowKey = side == "left" ? "negative-left" :
                                       side == "right" ? "negative-right" : "negative-unsided";
                const QString highKey = side == "left" ? "positive-left" :
                                        side == "right" ? "positive-right" : "positive-unsided";
                const QString lowName = opposites.value(lowKey).toString();
                const QString highName = opposites.value(highKey).toString();
                QString lowPath = findTarget(lowName);
                QString highPath = findTarget(highName);
                bool oneSided = false;
                if (lowPath.isEmpty() || highPath.isEmpty()) {
                    if (sided) continue;
                    const auto targetNames = category.value("targets").toArray();
                    if (targetNames.isEmpty()) continue;
                    const QString onlyName = targetNames.first().toString();
                    highPath = findTarget(onlyName);
                    if (highPath.isEmpty()) continue;
                    lowPath.clear();
                    oneSided = true;
                }

                Control control;
                control.id = sectionName + "/" + category.value("name").toString() + "/" + side;
                control.label = sided ? QString("%1 (%2)").arg(label, side) : label;
                control.lowPath = lowPath;
                control.highPath = highPath;
                control.oneSided = oneSided;

                auto *row = new QWidget(group);
                auto *rowLayout = new QHBoxLayout(row);
                rowLayout->setContentsMargins(2, 1, 2, 1);
                auto *nameLabel = new QLabel(control.label, row);
                nameLabel->setMinimumWidth(145);
                nameLabel->setToolTip(control.id);
                control.slider = new QSlider(Qt::Horizontal, row);
                control.slider->setRange(control.oneSided ? 0 : -100, 100);
                control.slider->setValue(0);
                control.slider->setEnabled(false);
                auto *valueLabel = new QLabel("0", row);
                valueLabel->setMinimumWidth(32);
                valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                rowLayout->addWidget(nameLabel);
                rowLayout->addWidget(control.slider, 1);
                rowLayout->addWidget(valueLabel);
                groupLayout->addWidget(row);

                const QString channelId = control.id;
                connect(control.slider, &QSlider::valueChanged, this,
                        [this, channelId, valueLabel](int value) {
                    valueLabel->setText(QString::number(value));
                    if (m_preview) {
                        const auto it = std::find_if(m_controls.cbegin(), m_controls.cend(),
                            [&channelId](const Control &item) { return item.id == channelId; });
                        if (it != m_controls.cend()) {
                            const float weight = it->oneSided ? float(value) / 100.0f
                                                              : 0.5f + float(value) / 200.0f;
                            m_preview->setMorphChannelWeight(channelId, weight);
                        }
                    }
                });
                m_controls.append(control);
                ++total;
            }
        }
        if (groupLayout->count() > 0) m_layout->addWidget(group);
        else delete group;
    }
    m_layout->addStretch(1);
    m_status->setText(tr("%1 paired controls discovered from MPFB2 target.json. Load a matching base mesh to activate them.")
                          .arg(total));
    return total > 0;
}

void ShapeEditorDock::setControlsEnabled(bool enabled)
{
    for (Control &control : m_controls)
        if (control.slider) control.slider->setEnabled(enabled && control.loaded);
}

void ShapeEditorDock::setMeshLoaded(bool loaded)
{
    if (!loaded || !m_preview || !m_preview->hasMesh()) {
        for (Control &control : m_controls) {
            control.loaded = false;
            if (control.slider) control.slider->setEnabled(false);
        }
        m_status->setText(tr("Load a compatible MakeHuman hm08 base mesh to enable MPFB2 shape controls."));
        return;
    }

    int ready = 0;
    int missing = 0;
    QString firstError;
    for (Control &control : m_controls) {
        QString error;
        control.loaded = control.oneSided
            ? m_preview->loadMorphTargetOneSided(control.id, control.highPath, control.label, &error)
            : m_preview->loadMorphTargetPair(control.id, control.lowPath, control.highPath, control.label, &error);
        if (control.loaded) {
            ++ready;
            const QSignalBlocker blocker(control.slider);
            control.slider->setValue(0);
            control.slider->setEnabled(true);
        } else {
            ++missing;
            control.slider->setEnabled(false);
            control.slider->setToolTip(error);
            if (firstError.isEmpty()) firstError = error;
        }
    }
    m_status->setText(tr("%1 / %2 paired Shape controls ready. %3 unavailable. %4")
                          .arg(ready).arg(m_controls.size()).arg(missing).arg(firstError));
}
