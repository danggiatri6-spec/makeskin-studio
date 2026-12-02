#include "MainWindow.h"
#include "ui/FusionPanel.h"
#include "ui/Preview3D.h"
#include "ui/UVEditor.h"

#include <QAction>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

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
    fileMenu->addSeparator();
    auto *quit = fileMenu->addAction("Exit");
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *helpMenu = menuBar()->addMenu("&Help");
    auto *about = helpMenu->addAction("About");
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, "MakeSkin Studio",
            "MakeSkin Studio 0.1.0\nStandalone UV skin texture editor prototype.\n"
            "The current preview is a 2D composite integration scaffold, not a 3D renderer.");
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
