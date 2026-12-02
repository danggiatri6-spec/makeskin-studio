#pragma once
#include <QMainWindow>

class UVEditor;
class Preview3D;
class FusionPanel;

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

    UVEditor *m_uvEditor = nullptr;
    Preview3D *m_preview3D = nullptr;
    FusionPanel *m_fusionPanel = nullptr;
};
