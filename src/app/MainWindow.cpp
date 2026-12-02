#include "MainWindow.h"
#include "material/MhMatDocument.h"
#include "ui/FusionPanel.h"
#include "ui/Preview3D.h"
#include "ui/UVEditor.h"

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSplitter>
#include <QStatusBar>
#include <QTextStream>
#include <QVBoxLayout>
#include <QUrl>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("MakeSkin Studio 0.1.0");
    resize(1440, 900);
    setMinimumSize(1000, 650);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    m_uvEditor = new UVEditor(splitter);
    m_preview3D = new Preview3D(splitter);
    splitter->addWidget(m_uvEditor);
    splitter->addWidget(m_preview3D);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({720, 720});

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);
    layout->addWidget(splitter, 1);

    m_fusionPanel = new FusionPanel(central);
    layout->addWidget(m_fusionPanel);
    setCentralWidget(central);

    createMenus();
    statusBar()->showMessage("Ready — load a UV base texture.");

    connect(m_uvEditor, &UVEditor::compositeChanged,
            m_preview3D, &Preview3D::setPreviewImage);
    connect(m_fusionPanel, &FusionPanel::settingsChanged, this,
            [this](int, int, int, int) {
                statusBar()->showMessage(
                    "Fusion settings changed; production fusion is not connected yet.", 4000);
            });
}

void MainWindow::createMenus()
{
    auto *fileMenu = menuBar()->addMenu("&File");
    auto *openBase = fileMenu->addAction("Open Base Texture...");
    connect(openBase, &QAction::triggered, this, &MainWindow::openBaseTexture);
    auto *addPhoto = fileMenu->addAction("Add Photo Layer...");
    connect(addPhoto, &QAction::triggered, this, &MainWindow::addPhotoLayer);
    auto *openMaterial = fileMenu->addAction("Open MHMAT Material...");
    connect(openMaterial, &QAction::triggered, this, &MainWindow::openMaterialFile);
    auto *exportMaterial = fileMenu->addAction("Export Combined Skin + MHMAT...");
    connect(exportMaterial, &QAction::triggered, this, &MainWindow::exportMaterialFile);
    fileMenu->addSeparator();

    auto *makeHumanMenu = menuBar()->addMenu("&MakeHuman Assets");
    auto *loadSkin = makeHumanMenu->addAction("Load MakeHuman Skin...");
    connect(loadSkin, &QAction::triggered, this, &MainWindow::openMakeHumanSkin);
    auto *loadProxy = makeHumanMenu->addAction("Load MakeHuman Proxy Model + Skin...");
    connect(loadProxy, &QAction::triggered, this, &MainWindow::loadMakeHumanProxy);
    auto *loadMesh = makeHumanMenu->addAction("Load MakeHuman OBJ into 3D Preview...");
    connect(loadMesh, &QAction::triggered, this, &MainWindow::loadAvatarMesh);
    auto *inspectMesh = makeHumanMenu->addAction("Inspect MakeHuman Base Mesh...");
    connect(inspectMesh, &QAction::triggered, this, &MainWindow::inspectMakeHumanBaseMesh);
    makeHumanMenu->addSeparator();
    auto *assetFolder = makeHumanMenu->addAction("Open MakeHuman Asset Folder...");
    connect(assetFolder, &QAction::triggered, this, [this] {
        const QString root = QDir(QCoreApplication::applicationDirPath())
                                 .filePath("assets/makehuman");
        if (!QDir(root).exists()) {
            QMessageBox::information(this, "MakeHuman Assets Not Installed",
                "Run tools/Download-MakeHumanAssets.ps1 from the source repository "
                "before packaging to populate this folder.");
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(root));
    });

    fileMenu->addSeparator();
    auto *quit = fileMenu->addAction("Exit");
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *helpMenu = menuBar()->addMenu("&Help");
    auto *about = helpMenu->addAction("About");
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, "MakeSkin Studio",
            "MakeSkin Studio 0.1.0\nStandalone UV skin texture editor prototype.\n"
            "Load OBJ avatar meshes, map the current UV composite as a live skin texture, "
            "drag to orbit and use the wheel to zoom. The renderer is an initial OBJ preview.");
    });
}

void MainWindow::openBaseTexture()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "Open UV Base Texture", QString(),
        "Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)");
    if (path.isEmpty()) return;
    if (!m_uvEditor->setBaseTexture(path)) {
        QMessageBox::warning(this, "Cannot open image", "The selected image could not be loaded.");
        return;
    }
    statusBar()->showMessage("Base texture loaded: " + path, 5000);
}

void MainWindow::addPhotoLayer()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "Add Photo Layer", QString(),
        "Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)");
    if (path.isEmpty()) return;
    if (!m_uvEditor->addPhotoLayer(path)) {
        QMessageBox::warning(this, "Cannot add photo", "Load a base texture first, then add a photo.");
        return;
    }
    statusBar()->showMessage("Photo layer added. Drag it to reposition; wheel zooms the canvas.", 6000);
}

void MainWindow::openMaterialFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "Open MHMAT Material", QString(), "MakeHuman Material (*.mhmat);;All Files (*)");
    if (path.isEmpty()) return;

    makeskin::MhMatDocument material;
    std::string error;
    if (!material.loadFromFile(path.toStdString(), &error)) {
        QMessageBox::warning(this, "Cannot read material", QString::fromStdString(error));
        return;
    }

    QString summary;
    const auto appendField = [&](const char* key, const char* label) {
        const auto value = material.value(key);
        if (!value.empty())
            summary += QString("%1: %2\n").arg(QString::fromUtf8(label),
                                               QString::fromStdString(value));
    };
    appendField("name", "Name");
    appendField("description", "Description");
    appendField("diffuseTexture", "Base Color");
    appendField("normalTexture", "Normal");
    appendField("bumpTexture", "Bump");
    appendField("roughnessTexture", "Roughness");
    appendField("aoTexture", "Ambient Occlusion");
    appendField("specularTexture", "Specular");
    appendField("roughness", "Roughness value");
    appendField("shininess", "Shininess");

    if (summary.isEmpty())
        summary = "The file parsed successfully, but no common summary fields were found. "
                  "Unknown fields are retained in the document.";

    const auto diffuseTexture = material.value("diffuseTexture");
    if (!diffuseTexture.empty()) {
        const auto resolved = makeskin::MhMatDocument::resolveTexturePath(
            path.toStdString(), diffuseTexture);
        const QString texturePath = QString::fromStdString(resolved);
        if (QFileInfo::exists(texturePath)) {
            if (m_uvEditor->setBaseTexture(texturePath)) {
                summary += "\\n\\nBase Color texture loaded into the UV editor.";
            } else {
                summary += "\\n\\nBase Color texture exists but could not be decoded.";
            }
        } else {
            summary += "\\n\\nBase Color texture file was not found: " + texturePath;
        }
    }

    QMessageBox::information(this, "MHMAT Material Parsed", summary);
    statusBar()->showMessage("MHMAT parsed successfully: " + path, 5000);
}

void MainWindow::openMakeHumanSkin()
{
    const QString bundledSkins = QDir(QCoreApplication::applicationDirPath())
                                     .filePath("assets/makehuman/skins");
    const QString startDir = QDir(bundledSkins).exists()
        ? bundledSkins : QCoreApplication::applicationDirPath();

    const QString path = QFileDialog::getOpenFileName(
        this, "Load MakeHuman Skin Texture", startDir,
        "Skin Images (*.png *.jpg *.jpeg *.tif *.tiff)");
    if (path.isEmpty()) return;

    if (!m_uvEditor->setBaseTexture(path)) {
        QMessageBox::warning(this, "Cannot load skin",
                             "The selected image could not be loaded as a UV base texture.");
        return;
    }
    statusBar()->showMessage("MakeHuman skin loaded into the combined-atlas editor: " + path, 6000);
}

void MainWindow::inspectMakeHumanBaseMesh()
{
    const QString bundledMesh = QDir(QCoreApplication::applicationDirPath())
                                    .filePath("assets/makehuman/models/makehuman_base.obj");
    const QString path = QFileDialog::getOpenFileName(
        this, "Select MakeHuman Base Mesh", QFileInfo::exists(bundledMesh)
            ? QFileInfo(bundledMesh).absolutePath() : QCoreApplication::applicationDirPath(),
        "Wavefront OBJ (*.obj)");
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Cannot read mesh", "The selected OBJ file could not be opened.");
        return;
    }

    qint64 vertices = 0, texcoords = 0, normals = 0, faces = 0;
    QTextStream input(&file);
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        if (line.startsWith("v ")) ++vertices;
        else if (line.startsWith("vt ")) ++texcoords;
        else if (line.startsWith("vn ")) ++normals;
        else if (line.startsWith("f ")) ++faces;
    }

    const QString report = QString(
        "OBJ file: %1\n\nVertices: %2\nUV coordinates: %3\nNormals: %4\nFaces: %5\n\n"
        "The OBJ is readable and can be loaded into the native 3D preview.")
        .arg(QFileInfo(path).fileName())
        .arg(vertices).arg(texcoords).arg(normals).arg(faces);
    QMessageBox::information(this, "MakeHuman Base Mesh Inspection", report);
    statusBar()->showMessage("MakeHuman OBJ inspected: " + path, 6000);
}

void MainWindow::exportMaterialFile()
{
    const QString path = QFileDialog::getSaveFileName(
        this, "Export Combined Skin Material", QString(),
        "MakeHuman Material (*.mhmat)");
    if (path.isEmpty()) return;

    const QFileInfo materialInfo(path);
    const QString textureName = materialInfo.completeBaseName() + ".png";
    const QString texturePath = materialInfo.dir().filePath(textureName);
    const QImage composite = m_uvEditor->compositeImage();
    if (composite.isNull()) {
        QMessageBox::warning(this, "Nothing to export",
                             "Load a base texture before exporting a skin material.");
        return;
    }
    if (!composite.save(texturePath, "PNG")) {
        QMessageBox::warning(this, "Texture export failed",
                             "Could not write the combined skin texture: " + texturePath);
        return;
    }

    makeskin::MhMatDocument material;
    material.setValue("name", materialInfo.completeBaseName().toStdString());
    material.setValue("diffuseTexture", textureName.toStdString());

    std::string error;
    if (!material.saveToFile(path.toStdString(), &error)) {
        QMessageBox::warning(this, "Material export failed",
                             QString::fromStdString(error));
        return;
    }

    QMessageBox::information(this, "Skin exported",
        "Combined Head + Body texture and MHMAT material were exported.\n\n"
        "Texture: " + texturePath + "\nMaterial: " + path);
    statusBar()->showMessage("Combined skin material exported: " + path, 6000);
}

void MainWindow::loadAvatarMesh()
{
    const QString bundledMesh = QDir(QCoreApplication::applicationDirPath())
                                    .filePath("assets/makehuman/models/makehuman_base_reference.obj");
    const QString path = QFileDialog::getOpenFileName(
        this, "Load MakeHuman OBJ Mesh",
        QFileInfo::exists(bundledMesh) ? QFileInfo(bundledMesh).absolutePath()
                                      : QCoreApplication::applicationDirPath(),
        "Wavefront OBJ (*.obj)");
    if (path.isEmpty()) return;

    QString error;
    if (!m_preview3D->loadObjMesh(path, &error)) {
        QMessageBox::warning(this, "Cannot load 3D mesh", error);
        return;
    }
    statusBar()->showMessage("3D avatar mesh loaded: " + QFileInfo(path).fileName(), 6000);
}

void MainWindow::loadMakeHumanProxy()
{
    const QString proxyRoot = QDir(QCoreApplication::applicationDirPath())
                                  .filePath("assets/makehuman/proxymeshes");
    const QString path = QFileDialog::getOpenFileName(
        this, "Load MakeHuman Proxy", QDir(proxyRoot).exists()
            ? proxyRoot : QCoreApplication::applicationDirPath(),
        "MakeHuman Proxy (*.proxy *.mhclo);;All Files (*)");
    if (path.isEmpty()) return;

    QFile proxyFile(path);
    if (!proxyFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Cannot read proxy", "The selected proxy file could not be opened.");
        return;
    }

    QString objReference;
    QString materialReference;
    QString baseMesh;
    QTextStream input(&proxyFile);
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        const QString key = line.section(QRegularExpression("\\s+"), 0, 0);
        const QString value = line.mid(key.size()).trimmed();
        if (key.compare("obj_file", Qt::CaseInsensitive) == 0)
            objReference = value;
        else if (key.compare("material", Qt::CaseInsensitive) == 0)
            materialReference = value;
        else if (key.compare("basemesh", Qt::CaseInsensitive) == 0)
            baseMesh = value;
        // Proxy vertex fitting data and rig weights are intentionally not
        // interpreted here. The referenced OBJ is a static preview mesh.
        if (key.compare("verts", Qt::CaseInsensitive) == 0 ||
            key.compare("weights", Qt::CaseInsensitive) == 0)
            break;
    }

    if (objReference.isEmpty()) {
        QMessageBox::warning(this, "Invalid MakeHuman Proxy",
            "The proxy does not declare an obj_file entry.");
        return;
    }

    const QFileInfo proxyInfo(path);
    QString objPath = proxyInfo.dir().filePath(objReference);
    if (!QFileInfo::exists(objPath) && QFileInfo(objPath).suffix().isEmpty())
        objPath += ".obj";
    if (!QFileInfo::exists(objPath)) {
        QMessageBox::warning(this, "Proxy Mesh Not Found",
            "The OBJ referenced by this proxy was not found:\\n" + objPath);
        return;
    }

    QString error;
    if (!m_preview3D->loadObjMesh(objPath, &error)) {
        QMessageBox::warning(this, "Cannot load proxy mesh", error);
        return;
    }

    QString report = "Proxy: " + proxyInfo.fileName() +
                     "\\nMesh: " + QFileInfo(objPath).fileName();
    if (!baseMesh.isEmpty())
        report += "\\nDeclared basemesh: " + baseMesh;

    if (!materialReference.isEmpty()) {
        const QString materialPath = proxyInfo.dir().filePath(materialReference);
        makeskin::MhMatDocument material;
        std::string parseError;
        if (QFileInfo::exists(materialPath) &&
            material.loadFromFile(materialPath.toStdString(), &parseError)) {
            const auto diffuse = material.value("diffuseTexture");
            if (!diffuse.empty()) {
                const QString texturePath = QString::fromStdString(
                    makeskin::MhMatDocument::resolveTexturePath(
                        materialPath.toStdString(), diffuse));
                if (QFileInfo::exists(texturePath) && m_uvEditor->setBaseTexture(texturePath))
                    report += "\\nSkin texture loaded: " + QFileInfo(texturePath).fileName();
                else
                    report += "\\nMaterial texture could not be loaded: " + texturePath;
            }
        } else {
            report += "\\nMaterial file missing or unreadable: " + materialPath;
        }
    } else {
        report += "\\nNo material entry; choose a skin separately from MakeHuman Assets.";
    }

    QMessageBox::information(this, "MakeHuman Proxy Loaded", report +
        "\\n\\nNote: this loads the proxy's static OBJ for visual preview. "
        "It does not yet apply MakeHuman's vertex-fitting weights or rigging.");
    statusBar()->showMessage("MakeHuman proxy preview loaded: " + proxyInfo.fileName(), 6000);
}
