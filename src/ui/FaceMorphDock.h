#pragma once

#include <QDockWidget>
#include <QString>
#include <QStringList>
#include <QVector>

class QLabel;
class Preview3D;
class QSlider;
class QPushButton;

class FaceMorphDock final : public QDockWidget
{
    Q_OBJECT
public:
    explicit FaceMorphDock(Preview3D *preview, const QString &assetRoot,
                            QWidget *parent = nullptr);

    void setMeshLoaded(bool loaded);

private:
    struct SliderBinding {
        QString id;
        QString label;
        QStringList negativeTargets;
        QStringList positiveTargets;
        QSlider *slider = nullptr;
        QLabel *valueLabel = nullptr;
        bool loaded = false;
    };

    bool buildFromMapping();
    void setAllSlidersEnabled(bool enabled);
    void resetAllControls();

    Preview3D *m_preview = nullptr;
    QString m_assetRoot;
    QLabel *m_status = nullptr;
    QPushButton *m_resetAll = nullptr;
    QVector<SliderBinding> m_bindings;
};
