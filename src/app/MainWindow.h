#pragma once
#include <QMainWindow>
#include "uv/UVFeatureMappingProfile.h"
class UVEditor;
class Preview3D;
class FusionPanel;
class AssetLibraryDock;
class FaceMorphDock;
class QDoubleSpinBox;
class QSlider;
class QPushButton;
class QListWidget;
class QComboBox;
class QLabel;
class QCheckBox;
class QSpinBox;
class QStackedWidget;
class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
private:
    void createMenus();
    void activateLibraryAsset(const QString &path, const QString &kind);
    void openBaseTexture();
    void addPhotoLayer();
    void openMaterialFile();
    void exportMaterialFile();
    void exportSkinTexture();
    void openMakeHumanSkin();
    void browseMakeHumanSkins();
    void inspectMakeHumanBaseMesh();
    void loadAvatarMesh();
    void loadMakeHumanProxy();
    void loadMorphTarget();
    void loadMusclePreset();
    void updateLayerControls(bool hasLayer, qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    void refreshLayerList();
    void updateLayerSelection(int index);
    void updateLayerMaskControls(int index);
    void toggleSelectedLayerLock();
    UVEditor *m_uvEditor = nullptr;
    Preview3D *m_preview3D = nullptr;
    FusionPanel *m_fusionPanel = nullptr;
    AssetLibraryDock *m_assetLibrary = nullptr;
    FaceMorphDock *m_faceMorphDock = nullptr;
    QDoubleSpinBox *m_layerScale = nullptr;
    QDoubleSpinBox *m_layerRotation = nullptr;
    QSlider *m_layerOpacity = nullptr;
    QPushButton *m_resetLayer = nullptr;
    QPushButton *m_lockLayer = nullptr;
    QPushButton *m_layerUp = nullptr;
    QPushButton *m_layerDown = nullptr;
    QListWidget *m_layerList = nullptr;
    QComboBox *m_layerMaskShape = nullptr;
    QSlider *m_layerFeather = nullptr;
    QSlider *m_morphWeight = nullptr;
    QSlider *m_chestWeight = nullptr;
    QSlider *m_backWeight = nullptr;
    QLabel *m_morphTargetLabel = nullptr;
    QComboBox *m_muscleGender = nullptr;
    QCheckBox *m_uvGuideVisibleCheck = nullptr;
    QComboBox *m_textureLayoutMode = nullptr;
    QComboBox *m_textureTarget = nullptr;
    QSpinBox *m_targetExportWidth = nullptr;
    QStackedWidget *m_uvEditorStack = nullptr;
    UVEditor *m_atlasEditor = nullptr;
    UVEditor *m_headEditor = nullptr;
    UVEditor *m_bodyEditor = nullptr;
    void switchTextureTarget();
    void applyUVFeatureMapping();
    void refreshUVFeatureMappingControls();
    void saveUVFeatureMappingProfile();
    void loadUVFeatureMappingProfile();
    QComboBox *m_featureSelector = nullptr;
    QDoubleSpinBox *m_featureSourceRect[4] = {};
    QDoubleSpinBox *m_featureTargetRect[4] = {};
    QDoubleSpinBox *m_featureScaleX = nullptr;
    QDoubleSpinBox *m_featureScaleY = nullptr;
    QDoubleSpinBox *m_featureOffsetX = nullptr;
    QDoubleSpinBox *m_featureOffsetY = nullptr;
    QDoubleSpinBox *m_featureFeather = nullptr;
    QDoubleSpinBox *m_featureColorMatch = nullptr;
    QDoubleSpinBox *m_featureRotation = nullptr;
    QComboBox *m_featureSymmetry = nullptr;
    QLabel *m_featureStatus = nullptr;
    makeskin::uv::UVFeatureMappingProfile m_uvFeatureProfile;
};
