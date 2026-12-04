#pragma once
#include <QMainWindow>
#include <QMetaObject>
class QCloseEvent;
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
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void createMenus();
    bool activateLibraryAsset(const QString &path, const QString &kind);
    QString bundledDefaultSkinTexture(const QString &gender) const;
    void loadBundledDefaultSkin(const QString &gender);
    void loadBundledDefaultAvatar();
    void chooseAvatarGender();
    bool loadGenderAvatar(const QString &gender, QString *error = nullptr, bool loadDefaultSkin = true);
    void openBaseTexture();
    void addPhotoLayer();
    void openMaterialFile();
    void exportMaterialFile();
    void exportSkinTexture();
    void openMakeHumanSkin();
    void browseMakeHumanSkins();
    void inspectMakeHumanBaseMesh();
    void generateSeamCandidateProfile();
    void previewHeadBodySplitDiagnostic();
    void loadAvatarMesh();
    void loadMakeHumanProxy();
    void loadMorphTarget();
    void loadMusclePreset();
    void updateLayerControls(bool hasLayer, qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    void refreshLayerList();
    void updateLayerSelection(int index);
    void updateLayerMaskControls(int index);
    void toggleSelectedLayerLock();
    QString m_currentGender;
    AssetLibraryDock *m_assetLibraryDock = nullptr;
    FaceMorphDock *m_faceMorphDock = nullptr;
    FaceMorphDock *m_bodyMorphDock = nullptr;
    QString m_activeSkinAssetPath;
    QString m_activeModelAssetPath;
    UVEditor *m_uvEditor = nullptr;
    Preview3D *m_preview3D = nullptr;
    QMetaObject::Connection m_seamEditSaveConnection;
    FusionPanel *m_fusionPanel = nullptr;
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
    QComboBox *m_headMaterialSlot = nullptr;
    QComboBox *m_bodyMaterialSlot = nullptr;
    QSpinBox *m_targetExportWidth = nullptr;
    QStackedWidget *m_uvEditorStack = nullptr;
    UVEditor *m_atlasEditor = nullptr;
    UVEditor *m_headEditor = nullptr;
    UVEditor *m_bodyEditor = nullptr;
    void switchTextureTarget();
    void refreshMaterialSlotSelectors();
    void updatePreviewMaterialTextures();
};
