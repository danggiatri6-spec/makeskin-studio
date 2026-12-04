#pragma once

#include <QDockWidget>
#include <QLabel>
#include <QString>
#include <QStringList>
#include <QVector>

class Preview3D;
class QSlider;

class FaceMorphDock final : public QDockWidget
{
    Q_OBJECT
public:
    explicit FaceMorphDock(Preview3D *preview, const QString &assetRoot,
                           const QString &mappingFile, const QString &title,
                           QWidget *parent = nullptr);
    void setGender(const QString &gender);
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

    Preview3D *m_preview = nullptr;
    QString m_assetRoot;
    QString m_mappingFile;
    QString m_gender = QStringLiteral("female");
    QLabel *m_status = nullptr;
    QVector<SliderBinding> m_bindings;
};
