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
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QWidget>

namespace {
QString translatedFaceLabel(const QString &source)
{
    if (source == "Head Shape") return FaceMorphDock::tr("Head Shape");
    if (source == "Forehead & Brow") return FaceMorphDock::tr("Forehead & Brow");
    if (source == "Eyes & Eye Shape") return FaceMorphDock::tr("Eyes & Eye Shape");
    if (source == "Nose") return FaceMorphDock::tr("Nose");
    if (source == "Cheeks & Cheekbones") return FaceMorphDock::tr("Cheeks & Cheekbones");
    if (source == "Mouth & Philtrum") return FaceMorphDock::tr("Mouth & Philtrum");
    if (source == "Jaw & Chin") return FaceMorphDock::tr("Jaw & Chin");
    if (source == "Facial Details") return FaceMorphDock::tr("Facial Details");
    if (source == "Head width") return FaceMorphDock::tr("Head width");
    if (source == "Head height") return FaceMorphDock::tr("Head height");
    if (source == "Head depth") return FaceMorphDock::tr("Head depth");
    if (source == "Forehead height") return FaceMorphDock::tr("Forehead height");
    if (source == "Forehead projection") return FaceMorphDock::tr("Forehead projection");
    if (source == "Temple fullness") return FaceMorphDock::tr("Temple fullness");
    if (source == "Eyebrow height") return FaceMorphDock::tr("Eyebrow height");
    if (source == "Eyebrow angle") return FaceMorphDock::tr("Eyebrow angle");
    if (source == "Eye size") return FaceMorphDock::tr("Eye size");
    if (source == "Eye spacing") return FaceMorphDock::tr("Eye spacing");
    if (source == "Outer eye corner tilt") return FaceMorphDock::tr("Outer eye corner tilt");
    if (source == "Inner eye corner height") return FaceMorphDock::tr("Inner eye corner height");
    if (source == "Eyelid fold angle") return FaceMorphDock::tr("Eyelid fold angle");
    if (source == "Nose width") return FaceMorphDock::tr("Nose width");
    if (source == "Nose height") return FaceMorphDock::tr("Nose height");
    if (source == "Nostril width") return FaceMorphDock::tr("Nostril width");
    if (source == "Nose tip angle") return FaceMorphDock::tr("Nose tip angle");
    if (source == "Cheek fullness") return FaceMorphDock::tr("Cheek fullness");
    if (source == "Cheekbone prominence") return FaceMorphDock::tr("Cheekbone prominence");
    if (source == "Mouth width") return FaceMorphDock::tr("Mouth width");
    if (source == "Upper lip fullness") return FaceMorphDock::tr("Upper lip fullness");
    if (source == "Lower lip fullness") return FaceMorphDock::tr("Lower lip fullness");
    if (source == "Philtrum fullness") return FaceMorphDock::tr("Philtrum fullness");
    if (source == "Mouth corner angle") return FaceMorphDock::tr("Mouth corner angle");
    if (source == "Chin width") return FaceMorphDock::tr("Chin width");
    if (source == "Chin height") return FaceMorphDock::tr("Chin height");
    if (source == "Chin projection") return FaceMorphDock::tr("Chin projection");
    if (source == "Jaw / chin drop") return FaceMorphDock::tr("Jaw / chin drop");
    if (source == "Under-eye bag") return FaceMorphDock::tr("Under-eye bag");
    if (source == "Smile line prominence") return FaceMorphDock::tr("Smile line prominence");
    return source;
}
}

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

    m_resetAll = new QPushButton(tr("Reset All Face Controls"), content);
    m_resetAll->setEnabled(false);
    m_resetAll->setToolTip(tr("Return every face slider to its neutral value (50)."));
    layout->addWidget(m_resetAll);
    connect(m_resetAll, &QPushButton::clicked, this, &FaceMorphDock::resetAllControls);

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
        auto *group = new QGroupBox(translatedFaceLabel(category.value("label").toString()), content);
        auto *groupLayout = new QVBoxLayout(group);
        const QJsonArray sliders = category.value("sliders").toArray();

        for (const QJsonValue &sliderValue : sliders) {
            const QJsonObject sliderObject = sliderValue.toObject();
            SliderBinding binding;
            binding.id = sliderObject.value("id").toString();
            binding.label = translatedFaceLabel(sliderObject.value("label").toString());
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
    if (m_resetAll)
        m_resetAll->setEnabled(enabled);
}

void FaceMorphDock::resetAllControls()
{
    for (SliderBinding &binding : m_bindings) {
        if (!binding.loaded || !binding.slider)
            continue;
        binding.slider->setValue(50);
        binding.valueLabel->setText(QStringLiteral("50"));
        if (m_preview)
            m_preview->setMorphChannelWeight(binding.id, 0.5f);
    }
    if (m_preview)
        m_preview->refreshMorphs();
    m_status->setText(tr("All face controls have been reset to neutral."));
}

void FaceMorphDock::setMeshLoaded(bool loaded)
{
    if (!loaded || !m_preview || !m_preview->hasMesh()) {
        for (SliderBinding &binding : m_bindings) {
            binding.loaded = false;
            if (binding.slider)
                binding.slider->setEnabled(false);
        }
        if (m_resetAll)
            m_resetAll->setEnabled(false);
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
    if (m_resetAll)
        m_resetAll->setEnabled(loadedCount > 0);
    if (loadedCount == m_bindings.size()) {
        m_status->setText(tr("%1 face controls ready. All mapped TARGET groups passed hm08 compatibility checks.")
                              .arg(loadedCount));
    } else {
        m_status->setText(tr("%1 of %2 face controls ready. %3 unavailable. %4")
                              .arg(loadedCount).arg(m_bindings.size()).arg(failedCount).arg(firstError));
    }
}
