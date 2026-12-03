#include "FaceMorphDock.h"

#include "Preview3D.h"

#include <QDir>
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
#include <QSignalBlocker>
#include <QWidget>

FaceMorphDock::FaceMorphDock(Preview3D *preview, const QString &assetRoot,
                             QWidget *parent)
    : QDockWidget(tr("Face Editor"), parent),
      m_preview(preview),
      m_assetRoot(assetRoot)
{
    setObjectName(QStringLiteral("FaceMorphDock"));
    setMinimumWidth(300);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    m_status = new QLabel(tr("Load a compatible MakeHuman hm08 base mesh to enable face sliders."), content);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    setWidget(scroll);
    scroll->setWidget(content);

    if (!buildFromMapping())
        m_status->setText(tr("Face slider mapping file is missing or invalid. Install the MakeHuman face TARGET assets."));
}

bool FaceMorphDock::buildFromMapping()
{
    const QString mappingPath = QDir(m_assetRoot).filePath("face-morph-mappings.json");
    QFile file(mappingPath);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return false;

    const QJsonObject root = document.object();
    if (root.value("schemaVersion").toInt() != 1 ||
        root.value("requiredBaseMesh").toString() != QStringLiteral("hm08"))
        return false;

    auto *content = qobject_cast<QScrollArea *>(widget())->widget();
    auto *layout = qobject_cast<QVBoxLayout *>(content->layout());
    const QJsonArray categories = root.value("categories").toArray();

    for (const QJsonValue &categoryValue : categories) {
        const QJsonObject category = categoryValue.toObject();
        auto *group = new QGroupBox(category.value("label").toString(), content);
        auto *groupLayout = new QVBoxLayout(group);
        const QJsonArray sliders = category.value("sliders").toArray();

        for (const QJsonValue &sliderValue : sliders) {
            const QJsonObject sliderObject = sliderValue.toObject();
            SliderBinding binding;
            binding.id = sliderObject.value("id").toString();
            binding.label = sliderObject.value("label").toString();
            for (const QJsonValue &path : sliderObject.value("negativeTargets").toArray())
                binding.negativeTargets.append(path.toString());
            for (const QJsonValue &path : sliderObject.value("positiveTargets").toArray())
                binding.positiveTargets.append(path.toString());
            if (binding.id.isEmpty() || binding.negativeTargets.isEmpty() ||
                binding.positiveTargets.isEmpty())
                continue;

            auto *row = new QWidget(group);
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(2, 2, 2, 2);
            auto *label = new QLabel(binding.label, row);
            label->setMinimumWidth(112);
            binding.slider = new QSlider(Qt::Horizontal, row);
            binding.slider->setRange(0, 100);
            binding.slider->setValue(50);
            binding.slider->setEnabled(false);
            binding.slider->setToolTip(tr("50 = neutral; lower and higher values blend the paired MakeHuman TARGET files."));
            binding.valueLabel = new QLabel(QStringLiteral("50"), row);
            binding.valueLabel->setMinimumWidth(28);
            binding.valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

            rowLayout->addWidget(label);
            rowLayout->addWidget(binding.slider, 1);
            rowLayout->addWidget(binding.valueLabel);
            groupLayout->addWidget(row);

            const QString channelId = binding.id;
            QSlider *slider = binding.slider;
            QLabel *valueLabel = binding.valueLabel;
            connect(slider, &QSlider::valueChanged, this,
                    [this, channelId, valueLabel](int value) {
                valueLabel->setText(QString::number(value));
                if (m_preview)
                    m_preview->setMorphChannelWeight(channelId, float(value) / 100.0f);
            });

            m_bindings.append(binding);
        }

        if (groupLayout->count() > 0)
            layout->addWidget(group);
        else
            delete group;
    }

    layout->addStretch(1);
    return !m_bindings.isEmpty();
}

void FaceMorphDock::setAllSlidersEnabled(bool enabled)
{
    for (SliderBinding &binding : m_bindings)
        if (binding.slider)
            binding.slider->setEnabled(enabled && binding.loaded);
}

void FaceMorphDock::setMeshLoaded(bool loaded)
{
    if (!loaded || !m_preview || !m_preview->hasMesh()) {
        for (SliderBinding &binding : m_bindings) {
            binding.loaded = false;
            if (binding.slider)
                binding.slider->setEnabled(false);
        }
        m_status->setText(tr("Load a compatible MakeHuman hm08 base mesh to enable face sliders."));
        return;
    }

    int loadedCount = 0;
    int failedCount = 0;
    QString firstError;

    for (SliderBinding &binding : m_bindings) {
        QStringList negativePaths;
        QStringList positivePaths;
        for (const QString &relative : binding.negativeTargets)
            negativePaths.append(QDir(m_assetRoot).filePath("targets/" + relative));
        for (const QString &relative : binding.positiveTargets)
            positivePaths.append(QDir(m_assetRoot).filePath("targets/" + relative));

        QString error;
        binding.loaded = m_preview->loadMorphTargetGroup(
            binding.id, negativePaths, positivePaths, binding.label, &error, false);
        if (binding.loaded) {
            ++loadedCount;
            const QSignalBlocker blocker(binding.slider);
            binding.slider->setValue(50);
            binding.valueLabel->setText(QStringLiteral("50"));
            binding.slider->setEnabled(true);
            binding.slider->setToolTip(tr("50 = neutral. This control blends verified MakeHuman TARGET groups."));
        } else {
            ++failedCount;
            binding.slider->setEnabled(false);
            binding.slider->setToolTip(error);
            if (firstError.isEmpty())
                firstError = error;
        }
    }

    m_preview->refreshMorphs();
    if (loadedCount == m_bindings.size()) {
        m_status->setText(tr("%1 face controls ready. All mapped TARGET groups passed hm08 compatibility checks.")
                              .arg(loadedCount));
    } else {
        m_status->setText(tr("%1 of %2 face controls ready. %3 unavailable. %4")
                              .arg(loadedCount).arg(m_bindings.size()).arg(failedCount).arg(firstError));
    }
}
