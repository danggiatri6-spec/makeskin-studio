#pragma once
#include <QMainWindow>
class UVEditor;
class Preview3D;
class FusionPanel;
class QDoubleSpinBox;
class QSlider;
class QPushButton;
class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
private:
    void createMenus();
    void openBaseTexture();
    void addPhotoLayer();
    void openMaterialFile();
    void exportMaterialFile();
    void openMakeHumanSkin();
    void browseMakeHumanSkins();
    void inspectMakeHumanBaseMesh();
    void loadAvatarMesh();
    void loadMakeHumanProxy();
    void updateLayerControls(bool hasLayer, qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    UVEditor *m_uvEditor = nullptr;
    Preview3D *m_preview3D = nullptr;
    FusionPanel *m_fusionPanel = nullptr;
    QDoubleSpinBox *m_layerScale = nullptr;
    QDoubleSpinBox *m_layerRotation = nullptr;
    QSlider *m_layerOpacity = nullptr;
    QPushButton *m_resetLayer = nullptr;
};
