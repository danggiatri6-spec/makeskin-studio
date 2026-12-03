#include "FusionPanel.h"
#include <QFormLayout>
#include <QGroupBox>
#include <QSlider>
#include <QVBoxLayout>

FusionPanel::FusionPanel(QWidget *parent) : QWidget(parent)
{
    auto *group = new QGroupBox(tr("Skin Fusion Controls"), this);
    auto *form = new QFormLayout(group);
    const auto makeSlider = [group](int value) {
        auto *slider = new QSlider(Qt::Horizontal, group);
        slider->setRange(0, 100);
        slider->setValue(value);
        return slider;
    };
    m_colorMatch = makeSlider(75);
    m_luminanceMatch = makeSlider(65);
    m_edgeFeather = makeSlider(35);
    m_detailPreservation = makeSlider(90);
    form->addRow(tr("Skin color match"), m_colorMatch);
    form->addRow(tr("Luminance match"), m_luminanceMatch);
    form->addRow(tr("Edge feather"), m_edgeFeather);
    form->addRow(tr("Detail preservation"), m_detailPreservation);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(group);

    const auto changed = [this] { emitSettings(); };
    connect(m_colorMatch, &QSlider::valueChanged, this, changed);
    connect(m_luminanceMatch, &QSlider::valueChanged, this, changed);
    connect(m_edgeFeather, &QSlider::valueChanged, this, changed);
    connect(m_detailPreservation, &QSlider::valueChanged, this, changed);
}

void FusionPanel::emitSettings()
{
    emit settingsChanged(m_colorMatch->value(), m_luminanceMatch->value(),
                         m_edgeFeather->value(), m_detailPreservation->value());
}
