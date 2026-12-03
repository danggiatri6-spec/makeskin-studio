#pragma once

#include <QDialog>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QTabWidget;

namespace makeskin::autofit { class PhotoLandmarkWidget; }

class AvatarAutoFitDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit AvatarAutoFitDialog(QWidget *parent = nullptr);

private slots:
    void saveMeasurementProfile();
    void updateFaceMeasurements();
    void updateBodyMeasurements();

private:
    QDoubleSpinBox *m_heightCm = nullptr;
    QDoubleSpinBox *m_weightKg = nullptr;
    QDoubleSpinBox *m_chestCm = nullptr;
    QDoubleSpinBox *m_waistCm = nullptr;
    QDoubleSpinBox *m_hipCm = nullptr;
    QCheckBox *m_includePhotoPaths = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_faceMetrics = nullptr;
    QLabel *m_bodyMetrics = nullptr;
    QTabWidget *m_tabs = nullptr;
    makeskin::autofit::PhotoLandmarkWidget *m_frontBody = nullptr;
    makeskin::autofit::PhotoLandmarkWidget *m_sideBody = nullptr;
    makeskin::autofit::PhotoLandmarkWidget *m_frontFace = nullptr;
    makeskin::autofit::PhotoLandmarkWidget *m_sideFace = nullptr;
};
