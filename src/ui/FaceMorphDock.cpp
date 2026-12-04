#include "FaceMorphDock.h"

#include "Preview3D.h"

#include <QDir>
#include <QFile>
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
                             const QString &mappingFile, const QString &title,
                             QWidget *parent)
    : QDockWidget(title, parent),
      m_preview(preview),
      m_assetRoot(assetRoot),
      m_mappingFile(mappingFile)
{
    setObjectName(title == QStringLiteral("Face Features")
        ? QStringLiteral("FaceMorphDock") : QStringLiteral("BodyMorphDock"));
    setMinimumWidth(320);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    m_status = new QLabel(tr("Load the bundled MakeHuman hm08 avatar to enable these controls."), content);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    setWidget(scroll);
    scroll->setWidget(content);

    if (!buildFromMapping())
        m_status->setText(tr("Slider mapping is missing or invalid. Reinstall the bundled MakeHuman TARGET assets."));
}

bool FaceMorphDock::buildFromMapping()
{
    QFile file(QDir(m_assetRoot).filePath(m_mappingFile));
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
    for (const QJsonValue &categoryValue : root.value("categories").toArray()) {
        const QJsonObject category = categoryValue.toObject();
        auto *group = new QGroupBox(category.value("label").toString(), content);
        auto *groupLayout = new QVBoxLayout(group);

        for (const QJsonValue &sliderValue : category.value("sliders").toArray()) {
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
            label->setMinimumWidth(126);
            binding.slider = new QSlider(Qt::Horizontal, row);
            binding.slider->setRange(0, 100);
            binding.slider->setValue(50);
            binding.slider->setEnabled(false);
            binding.slider->setToolTip(tr("50 = neutral; move left or right to blend official MakeHuman TARGETs."));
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

void FaceMorphDock::setGender(const QString &gender)
{
    m_gender = gender.compare(QStringLiteral("male"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("male") : QStringLiteral("female");
}

void FaceMorphDock::setMeshLoaded(bool loaded)
{
    if (!loaded || !m_preview || !m_preview->hasMesh()) {
        for (SliderBinding &binding : m_bindings) {
            binding.loaded = false;
            if (binding.slider) binding.slider->setEnabled(false);
        }
        m_status->setText(tr("Load the bundled MakeHuman hm08 avatar to enable these controls."));
        return;
    }

    int loadedCount = 0;
    int failedCount = 0;
    QString firstError;
    for (SliderBinding &binding : m_bindings) {
        QStringList lowPaths, highPaths;
        for (const QString &relative : binding.negativeTargets) {
            const QString resolved = relative;
            lowPaths.append(QDir(m_assetRoot).filePath(
                QStringLiteral("targets/") + resolved.replace("{gender}", m_gender)));
        }
        for (const QString &relative : binding.positiveTargets) {
            QString resolved = relative;
            resolved.replace("{gender}", m_gender);
            highPaths.append(QDir(m_assetRoot).filePath(QStringLiteral("targets/") + resolved));
        }

        QString error;
        binding.loaded = m_preview->loadMorphTargetGroup(
            binding.id, lowPaths, highPaths, binding.label, &error);
        if (binding.loaded) {
            ++loadedCount;
            const QSignalBlocker blocker(binding.slider);
            binding.slider->setValue(50);
            binding.valueLabel->setText(QStringLiteral("50"));
            binding.slider->setEnabled(true);
            binding.slider->setToolTip(tr("50 = neutral; this control blends verified hm08 target groups."));
        } else {
            ++failedCount;
            binding.slider->setEnabled(false);
            binding.slider->setToolTip(error);
            if (firstError.isEmpty()) firstError = error;
        }
    }

    m_preview->refreshMorphs();
    if (failedCount == 0) {
        m_status->setText(tr("%1 controls ready for the %2 avatar.")
            .arg(loadedCount).arg(m_gender));
    } else {
        m_status->setText(tr("%1 of %2 controls ready; %3 unavailable. %4")
            .arg(loadedCount).arg(m_bindings.size()).arg(failedCount).arg(firstError));
    }
}
