#pragma once
#include <QWidget>

class QSlider;

class FusionPanel final : public QWidget
{
    Q_OBJECT
public:
    explicit FusionPanel(QWidget *parent = nullptr);

signals:
    void settingsChanged(int colorMatch, int luminanceMatch,
                         int edgeFeather, int detailPreservation);

private:
    QSlider *m_colorMatch = nullptr;
    QSlider *m_luminanceMatch = nullptr;
    QSlider *m_edgeFeather = nullptr;
    QSlider *m_detailPreservation = nullptr;
    void emitSettings();
};
