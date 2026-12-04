#include "MainWindow.h"
#include "material/MhMatDocument.h"
#include "material/MhProxyDocument.h"
#include "material/AvatarMaterialProfile.h"
#include "ui/FusionPanel.h"
#include "ui/FaceMorphDock.h"
#include "ui/AssetLibraryDock.h"
#include "ui/Preview3D.h"
#include "ui/SkinAssetBrowserDialog.h"
#include "ui/UVEditor.h"
#include "HeadBodySeamProfileJsonStore.h"
#include "uv/HeadBodySeamProfile.hpp"
#include "uv/HeadBodySeamClipper.hpp"
#include "uv/HeadBodySeamVertexRegistry.hpp"
#include "uv/HeadBodySeamAssembler.hpp"
#include "uv/HeadBodyAtlasConverter.hpp"
#include "uv/ObjSourceIdentityReader.hpp"
#include "uv/ObjUvTriangleReader.hpp"
#include "uv/UVGuideGenerator.h"

#include <QAction>
#include <QKeySequence>
#include <QActionGroup>
#include <QDialog>
#include <QDockWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QFont>
#include <QGroupBox>
#include <QCheckBox>
#include <QCloseEvent>
#include <QSettings>
#include <QCoreApplication>
#include <QDir>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QPushButton>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QComboBox>
#include <QToolButton>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QInputDialog>
#include <QImage>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSplitter>
#include <QStackedWidget>
#include <QSpinBox>
#include <QStatusBar>
#include <QTextStream>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVBoxLayout>
#include <QUrl>
#include <cstring>
#include <vector>
#include <string>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("MakeSkin Studio 0.1.0");
    resize(1600, 960);
    setMinimumSize(1120, 720);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    auto *uvPane = new QWidget(splitter);
    auto *uvLayout = new QVBoxLayout(uvPane);
    uvLayout->setContentsMargins(0, 0, 0, 0);
    auto *textureLayoutBar = new QWidget(uvPane);
    auto *textureLayoutBarLayout = new QHBoxLayout(textureLayoutBar);
    textureLayoutBarLayout->setContentsMargins(4, 2, 4, 2);
    textureLayoutBarLayout->addWidget(new QLabel(tr("Texture Layout"), textureLayoutBar));
    m_textureLayoutMode = new QComboBox(textureLayoutBar);
    m_textureLayoutMode->addItem(tr("Single Atlas"), "single");
    textureLayoutBarLayout->addWidget(m_textureLayoutMode);
    textureLayoutBarLayout->addWidget(new QLabel(tr("Texture Target"), textureLayoutBar));
    m_textureTarget = new QComboBox(textureLayoutBar);
    textureLayoutBarLayout->addWidget(m_textureTarget);
    textureLayoutBarLayout->addWidget(new QLabel(tr("Export width"), textureLayoutBar));
    m_targetExportWidth = new QSpinBox(textureLayoutBar);
    m_targetExportWidth->setRange(16, 8192);
    m_targetExportWidth->setSingleStep(256);
    m_targetExportWidth->setValue(2048);
    m_targetExportWidth->setSuffix(tr(" px"));
    m_targetExportWidth->setToolTip(tr("Export width for the active texture. Height is calculated to preserve the UV image aspect ratio."));
    textureLayoutBarLayout->addWidget(m_targetExportWidth);
    textureLayoutBar->setVisible(false); // Two-part skin texture editing is temporarily disabled.
    uvLayout->addWidget(textureLayoutBar);

    auto *materialBindingBar = new QWidget(uvPane);
    auto *materialBindingLayout = new QHBoxLayout(materialBindingBar);
    materialBindingLayout->setContentsMargins(4, 0, 4, 2);
    materialBindingLayout->addWidget(new QLabel(tr("Head material slot"), materialBindingBar));
    m_headMaterialSlot = new QComboBox(materialBindingBar);
    m_headMaterialSlot->addItem(tr("Not assigned"), QString());
    materialBindingLayout->addWidget(m_headMaterialSlot, 1);
    materialBindingLayout->addWidget(new QLabel(tr("Body material slot"), materialBindingBar));
    m_bodyMaterialSlot = new QComboBox(materialBindingBar);
    m_bodyMaterialSlot->addItem(tr("Not assigned"), QString());
    materialBindingLayout->addWidget(m_bodyMaterialSlot, 1);
    materialBindingBar->setVisible(false); // Head/Body material assignment is temporarily disabled.
    uvLayout->addWidget(materialBindingBar);
    m_uvEditorStack = new QStackedWidget(uvPane);
    m_atlasEditor = new UVEditor(m_uvEditorStack);
    m_headEditor = new UVEditor(m_uvEditorStack);
    m_bodyEditor = new UVEditor(m_uvEditorStack);
    m_uvEditorStack->addWidget(m_atlasEditor);
    m_uvEditorStack->addWidget(m_headEditor);
    m_uvEditorStack->addWidget(m_bodyEditor);
    m_uvEditor = m_atlasEditor;
    uvLayout->addWidget(m_uvEditorStack, 1);
    m_textureTarget->addItem(tr("Atlas"), "atlas");
    connect(m_textureLayoutMode, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        const QSignalBlocker blocker(m_textureTarget);
        m_textureTarget->clear();
        if (index == 0) {
            m_textureTarget->addItem(tr("Atlas"), "atlas");
        } else {
            m_textureTarget->addItem(tr("Head"), "head");
            m_textureTarget->addItem(tr("Body"), "body");
        }
        QSettings().setValue("textureLayout/mode", index);
        switchTextureTarget();
        if (index == 1) {
            statusBar()->showMessage(
                tr("Head + Body editing is enabled, but automatic UV partition is not implemented yet. "
                   "The two target editors must be populated separately; the bundled hm08 mesh currently exposes one material slot."),
                12000);
        }
    });
    connect(m_textureTarget, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) {
        QSettings().setValue("textureLayout/target", m_textureTarget->currentData().toString());
        switchTextureTarget();
    });
    connect(m_targetExportWidth, qOverload<int>(&QSpinBox::valueChanged),
            this, [this](int width) {
        const QString target = m_textureTarget->currentData().toString();
        QSettings().setValue("textureLayout/resolution/" + target + "/width", width);
    });
    connect(m_headMaterialSlot, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) {
        QSettings().setValue("textureLayout/material/head", m_headMaterialSlot->currentData().toString());
        updatePreviewMaterialTextures();
    });
    connect(m_bodyMaterialSlot, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) {
        QSettings().setValue("textureLayout/material/body", m_bodyMaterialSlot->currentData().toString());
        updatePreviewMaterialTextures();
    });
    auto *layerPanel = new QWidget(uvPane);
    auto *layerPanelLayout = new QVBoxLayout(layerPanel);
    layerPanelLayout->setContentsMargins(4, 4, 4, 4);
    layerPanelLayout->setSpacing(3);
    layerPanelLayout->addWidget(new QLabel(tr("Layers (check to show/hide)"), layerPanel));
    m_layerList = new QListWidget(layerPanel);
    m_layerList->setMinimumHeight(150);
    m_layerList->setMaximumHeight(240);
    layerPanelLayout->addWidget(m_layerList);
    auto *uvGuideControls = new QHBoxLayout();
    auto *uvGuideVisible = new QCheckBox(tr("UV Guide Layer"), layerPanel);
    m_uvGuideVisibleCheck = uvGuideVisible;
    auto *loadUvGuide = new QPushButton(tr("Load Transparent UV PNG..."), layerPanel);
    auto *generateUvGuide = new QPushButton(tr("Generate UV from OBJ..."), layerPanel);
    uvGuideVisible->setChecked(QSettings().value("uvGuide/visible", true).toBool());
    m_atlasEditor->setUvGuideVisible(uvGuideVisible->isChecked());
    m_headEditor->setUvGuideVisible(uvGuideVisible->isChecked());
    m_bodyEditor->setUvGuideVisible(uvGuideVisible->isChecked());
    uvGuideControls->addWidget(uvGuideVisible);
    uvGuideControls->addWidget(loadUvGuide);
    uvGuideControls->addWidget(generateUvGuide);
    uvGuideControls->addStretch(1);
    layerPanelLayout->addLayout(uvGuideControls);
    connect(uvGuideVisible, &QCheckBox::toggled, this, [this](bool visible) {
        m_uvEditor->setUvGuideVisible(visible);
        QSettings().setValue("uvGuide/visible", visible);
    });
    connect(loadUvGuide, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Load Transparent UV Guide"), QString(),
            tr("PNG Images (*.png);;Image Files (*.png *.tif *.tiff *.bmp)"));
        if (path.isEmpty()) return;
        if (!m_uvEditor->setUvGuideImage(path)) {
            QMessageBox::warning(this, tr("Cannot load UV guide"),
                                 tr("The selected image could not be loaded."));
            return;
        }
        statusBar()->showMessage(tr("UV guide loaded as a separate display-only layer."), 5000);
    });
    connect(generateUvGuide, &QPushButton::clicked, this, [this, uvGuideVisible] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Generate UV Guide from OBJ"), QString(),
            tr("Wavefront OBJ Mesh (*.obj)"));
        if (path.isEmpty()) return;
        QString error;
        const QImage guide = UVGuideGenerator::fromObj(
            path, m_uvEditor->baseTextureSize().isEmpty() ? QSize(1024, 1024)
                                                   : m_uvEditor->baseTextureSize(),
            QColor(0, 220, 255, 230), 1.0, true, &error);
        if (guide.isNull()) {
            QMessageBox::warning(this, tr("UV Guide Generation Failed"), error);
            return;
        }
        m_uvEditor->setUvGuideImage(guide);
        m_uvEditor->setUvGuideVisible(true);
        uvGuideVisible->setChecked(true);
        statusBar()->showMessage(tr("Transparent UV guide generated from OBJ texture coordinates."), 5000);
    });
    auto *layerButtons = new QHBoxLayout();
    m_lockLayer = new QPushButton(tr("Lock"), layerPanel);
    m_layerUp = new QPushButton(tr("Move Up"), layerPanel);
    m_layerDown = new QPushButton(tr("Move Down"), layerPanel);
    layerButtons->addWidget(m_lockLayer);
    layerButtons->addWidget(m_layerUp);
    layerButtons->addWidget(m_layerDown);
    layerPanelLayout->addLayout(layerButtons);
    m_preview3D = new Preview3D(splitter);
    splitter->addWidget(uvPane);
    splitter->addWidget(m_preview3D);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({720, 720});

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    layout->addWidget(splitter, 1);

    auto *shapeControls = new QWidget(this);
    auto *shapeLayout = new QVBoxLayout(shapeControls);
    shapeLayout->setContentsMargins(8, 8, 8, 8);
    shapeLayout->setSpacing(8);
    auto *loadMorph = new QPushButton(tr("Load Muscle Preset..."), shapeControls);
    m_muscleGender = new QComboBox(shapeControls);
    m_muscleGender->addItem(tr("Male"), "male");
    m_muscleGender->addItem(tr("Female"), "female");
    m_morphTargetLabel = new QLabel(tr("No muscle preset loaded"), shapeControls);
    m_morphWeight = new QSlider(Qt::Horizontal, shapeControls);
    m_morphWeight->setRange(0, 100);
    m_morphWeight->setValue(50);
    m_morphWeight->setEnabled(false);
    m_morphWeight->setMinimumWidth(180);
    m_morphWeight->setTickPosition(QSlider::TicksBelow);
    m_morphWeight->setTickInterval(50);
    m_morphWeight->setToolTip("0% = minimum muscle, 50% = neutral average, 100% = maximum muscle");
    shapeLayout->addWidget(new QLabel(tr("Body Shape"), shapeControls));
    shapeLayout->addWidget(m_muscleGender);
    shapeLayout->addWidget(loadMorph);
    shapeLayout->addWidget(m_morphTargetLabel, 1);
    shapeLayout->addWidget(new QLabel(tr("Amount"), shapeControls));
    shapeLayout->addWidget(m_morphWeight);
    
    auto *regionalControls = new QWidget(this);
    auto *regionalLayout = new QVBoxLayout(regionalControls);
    regionalLayout->setContentsMargins(8, 8, 8, 8);
    regionalLayout->setSpacing(8);
    regionalLayout->addWidget(new QLabel(tr("Chest"), regionalControls));
    m_chestWeight = new QSlider(Qt::Horizontal, regionalControls);
    m_chestWeight->setRange(0, 100);
    m_chestWeight->setValue(50);
    m_chestWeight->setEnabled(false);
    m_chestWeight->setTickPosition(QSlider::TicksBelow);
    m_chestWeight->setTickInterval(50);
    m_chestWeight->setToolTip("0% = decrease, 50% = neutral, 100% = increase");
    regionalLayout->addWidget(m_chestWeight, 1);
    regionalLayout->addWidget(new QLabel(tr("Back / Latissimus"), regionalControls));
    m_backWeight = new QSlider(Qt::Horizontal, regionalControls);
    m_backWeight->setRange(0, 100);
    m_backWeight->setValue(50);
    m_backWeight->setEnabled(false);
    m_backWeight->setTickPosition(QSlider::TicksBelow);
    m_backWeight->setTickInterval(50);
    m_backWeight->setToolTip("0% = decrease, 50% = neutral, 100% = increase");
    regionalLayout->addWidget(m_backWeight, 1);
    
    auto *layerControls = new QWidget(this);
    auto *layerLayout = new QVBoxLayout(layerControls);
    layerLayout->setContentsMargins(8, 8, 8, 8);
    layerLayout->setSpacing(8);
    layerLayout->addWidget(new QLabel(tr("Photo layer:"), layerControls));
    layerLayout->addWidget(new QLabel(tr("Scale"), layerControls));
    m_layerScale = new QDoubleSpinBox(layerControls);
    m_layerScale->setRange(1.0, 500.0);
    m_layerScale->setDecimals(1);
    m_layerScale->setSuffix("%");
    m_layerScale->setValue(100.0);
    layerLayout->addWidget(m_layerScale);
    layerLayout->addWidget(new QLabel(tr("Rotation"), layerControls));
    m_layerRotation = new QDoubleSpinBox(layerControls);
    m_layerRotation->setRange(-180.0, 180.0);
    m_layerRotation->setDecimals(1);
    m_layerRotation->setSuffix("°");
    layerLayout->addWidget(m_layerRotation);
    layerLayout->addWidget(new QLabel(tr("Opacity"), layerControls));
    m_layerOpacity = new QSlider(Qt::Horizontal, layerControls);
    m_layerOpacity->setRange(0, 100);
    m_layerOpacity->setValue(85);
    m_layerOpacity->setMinimumWidth(130);
    layerLayout->addWidget(m_layerOpacity, 1);
    layerLayout->addWidget(new QLabel(tr("Mask"), layerControls));
    m_layerMaskShape = new QComboBox(layerControls);
    m_layerMaskShape->addItem(tr("None"), 0);
    m_layerMaskShape->addItem(tr("Ellipse"), 1);
    layerLayout->addWidget(m_layerMaskShape);
    layerLayout->addWidget(new QLabel(tr("Feather"), layerControls));
    m_layerFeather = new QSlider(Qt::Horizontal, layerControls);
    m_layerFeather->setRange(0, 128);
    m_layerFeather->setValue(24);
    m_layerFeather->setMinimumWidth(90);
    layerLayout->addWidget(m_layerFeather);
    m_resetLayer = new QPushButton(tr("Reset Layer"), layerControls);
    layerLayout->addWidget(m_resetLayer);
    
    m_fusionPanel = new FusionPanel(this);

    auto *toolsDock = new QDockWidget(tr("Tools and Properties"), this);
    toolsDock->setObjectName("WorkspaceToolsDock");
    toolsDock->setMinimumWidth(300);
    toolsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    auto *toolTabs = new QTabWidget(toolsDock);
    toolTabs->setDocumentMode(true);
    toolTabs->addTab(shapeControls, tr("Avatar"));
    toolTabs->addTab(regionalControls, tr("Body Shape"));
    toolTabs->addTab(layerPanel, tr("UV Layers"));
    toolTabs->addTab(layerControls, tr("Photo Layer"));
    toolTabs->addTab(m_fusionPanel, tr("Fusion"));
    toolsDock->setWidget(toolTabs);
    addDockWidget(Qt::LeftDockWidgetArea, toolsDock);
    setCentralWidget(central);

    QString assetRoot = QDir(QCoreApplication::applicationDirPath())
                            .filePath("assets/makehuman");
    if (!QDir(assetRoot).exists())
        assetRoot = QDir::current().filePath("assets/makehuman");
    m_faceMorphDock = new FaceMorphDock(m_preview3D, assetRoot,
        QStringLiteral("face-morph-mappings.json"), tr("Face Features"), this);
    m_bodyMorphDock = new FaceMorphDock(m_preview3D, assetRoot,
        QStringLiteral("body-morph-mappings.json"), tr("Body Morphs"), this);
    addDockWidget(Qt::LeftDockWidgetArea, m_faceMorphDock);
    addDockWidget(Qt::LeftDockWidgetArea, m_bodyMorphDock);
    tabifyDockWidget(toolsDock, m_faceMorphDock);
    tabifyDockWidget(m_faceMorphDock, m_bodyMorphDock);
    toolsDock->raise();

    m_assetLibraryDock = new AssetLibraryDock(assetRoot, this);
    m_assetLibraryDock->setObjectName("AssetLibraryDock");
    m_assetLibraryDock->setMinimumWidth(320);
    addDockWidget(Qt::RightDockWidgetArea, m_assetLibraryDock);
    resizeDocks({toolsDock, m_assetLibraryDock}, {340, 380}, Qt::Horizontal);
    auto *quickToolbar = addToolBar(tr("Quick Actions"));
    quickToolbar->setObjectName("QuickActionsToolbar");
    quickToolbar->setMovable(false);
    auto *quickOpenSkin = quickToolbar->addAction(tr("Open Skin"));
    auto *quickAddPhoto = quickToolbar->addAction(tr("Add Photo"));
    auto *quickExport = quickToolbar->addAction(tr("Export Texture"));
    quickToolbar->addSeparator();
    auto *quickAvatar = quickToolbar->addAction(tr("Avatar Profile"));
    connect(quickOpenSkin, &QAction::triggered, this, &MainWindow::openBaseTexture);
    connect(quickAddPhoto, &QAction::triggered, this, &MainWindow::addPhotoLayer);
    connect(quickExport, &QAction::triggered, this, &MainWindow::exportSkinTexture);
    connect(quickAvatar, &QAction::triggered, this, &MainWindow::chooseAvatarGender);

    QSettings workspaceSettings;
    if (workspaceSettings.contains("workspace/windowState"))
        restoreState(workspaceSettings.value("workspace/windowState").toByteArray());
    if (workspaceSettings.contains("workspace/windowGeometry"))
        restoreGeometry(workspaceSettings.value("workspace/windowGeometry").toByteArray());

    connect(m_assetLibraryDock, &AssetLibraryDock::assetActivated,
            this, [this](const QString &path, const QString &kind) {
        activateLibraryAsset(path, kind);
    });
    connect(m_assetLibraryDock, &AssetLibraryDock::assetToggled, this,
            [this](const QString &path, const QString &kind, bool active) {
        const bool isSkin = kind == "skin_material" || kind == "skin_texture";
        if (active) {
            if (!activateLibraryAsset(path, kind)) {
                // A failed load must never remain visually marked as active.
                m_assetLibraryDock->setAssetActive(path, kind, false);
                return;
            }
            if (isSkin) m_activeSkinAssetPath = path;
            if (kind == "model") m_activeModelAssetPath = path;
            m_assetLibraryDock->setAssetActive(path, kind, true);
            return;
        }
        // Unchecking an inactive catalog entry must not replace the current resource.
        if (isSkin && path == m_activeSkinAssetPath) {
            m_activeSkinAssetPath.clear();
            loadBundledDefaultSkin(m_currentGender.isEmpty() ? QStringLiteral("female") : m_currentGender);
        } else if (kind == "model" && path == m_activeModelAssetPath) {
            m_activeModelAssetPath.clear();
            loadBundledDefaultAvatar();
        }
        statusBar()->showMessage(tr("Resource deactivated: %1").arg(QFileInfo(path).fileName()), 4000);
    });

    createMenus();
    auto *windowMenu = menuBar()->addMenu(tr("&Window"));
    windowMenu->addAction(toolsDock->toggleViewAction());
    windowMenu->addAction(m_assetLibraryDock->toggleViewAction());
    windowMenu->addAction(m_faceMorphDock->toggleViewAction());
    windowMenu->addAction(m_bodyMorphDock->toggleViewAction());
    connect(loadMorph, &QPushButton::clicked, this, &MainWindow::loadMusclePreset);
    connect(m_chestWeight, &QSlider::valueChanged, this, [this](int value) {
        m_preview3D->setMorphChannelWeight("chest", float(value) / 100.0f);
    });
    connect(m_backWeight, &QSlider::valueChanged, this, [this](int value) {
        m_preview3D->setMorphChannelWeight("back", float(value) / 100.0f);
    });
    connect(m_morphWeight, &QSlider::valueChanged, this, [this](int value) {
        m_preview3D->setMorphWeight(float(value) / 100.0f);
        if (m_preview3D->morphTargetName().isEmpty())
            m_morphTargetLabel->setText(tr("No muscle preset loaded"));
        else
            m_morphTargetLabel->setText(m_preview3D->morphTargetName() + QString(" (%1%)").arg(value));
    });
    statusBar()->showMessage(tr("Ready — load a UV base texture."));

    const auto connectEditor = [this](UVEditor *editor) {
        connect(editor, &UVEditor::compositeChanged, this, [this, editor](const QImage &image) {
            if (m_textureLayoutMode->currentData().toString() == "split")
                updatePreviewMaterialTextures();
            else if (editor == m_uvEditor)
                m_preview3D->setPreviewImage(image);
        });
        connect(editor, &UVEditor::selectedLayerChanged, this,
                [this, editor](bool hasLayer, qreal scale, qreal rotation, int opacity) {
            if (editor == m_uvEditor) updateLayerControls(hasLayer, scale, rotation, opacity);
        });
        connect(editor, &UVEditor::layerListChanged, this, [this, editor] {
            if (editor == m_uvEditor) refreshLayerList();
        });
        connect(editor, &UVEditor::layerSelectionChanged, this, [this, editor](int index) {
            if (editor == m_uvEditor) updateLayerSelection(index);
        });
    };
    connectEditor(m_atlasEditor);
    connectEditor(m_headEditor);
    connectEditor(m_bodyEditor);
    const auto applyLayerControls = [this] {
        m_uvEditor->setSelectedLayerTransform(
            m_layerScale->value(), m_layerRotation->value(), m_layerOpacity->value());
    };
    connect(m_layerScale, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [applyLayerControls](double) { applyLayerControls(); });
    connect(m_layerRotation, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [applyLayerControls](double) { applyLayerControls(); });
    connect(m_layerOpacity, &QSlider::valueChanged,
            this, [applyLayerControls](int) { applyLayerControls(); });
    const auto applyLayerMask = [this] {
        m_uvEditor->setSelectedLayerMask(m_layerMaskShape->currentData().toInt(),
                                          m_layerFeather->value());
    };
    connect(m_layerMaskShape, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [applyLayerMask](int) { applyLayerMask(); });
    connect(m_layerFeather, &QSlider::valueChanged,
            this, [applyLayerMask](int) { applyLayerMask(); });
    connect(m_resetLayer, &QPushButton::clicked, this, [this] {
        m_uvEditor->resetSelectedPhotoLayer();
    });
    updateLayerControls(false, 100.0, 0.0, 100);
    connect(m_layerList, &QListWidget::currentRowChanged, this, [this](int row) {
        m_uvEditor->selectPhotoLayer(row);
    });
    connect(m_layerList, &QListWidget::itemChanged, this,
            [this](QListWidgetItem *item) {
                if (!item) return;
                const int index = m_layerList->row(item);
                m_uvEditor->setPhotoLayerVisible(index, item->checkState() == Qt::Checked);
            });
    connect(m_lockLayer, &QPushButton::clicked,
            this, &MainWindow::toggleSelectedLayerLock);
    connect(m_layerUp, &QPushButton::clicked, this, [this] {
        m_uvEditor->movePhotoLayer(m_layerList->currentRow(), 1);
    });
    connect(m_layerDown, &QPushButton::clicked, this, [this] {
        m_uvEditor->movePhotoLayer(m_layerList->currentRow(), -1);
    });
    refreshLayerList();
    connect(m_fusionPanel, &FusionPanel::settingsChanged, this,
            [this](int, int, int, int) {
                statusBar()->showMessage(
                    tr("Fusion settings changed; production fusion is not connected yet."), 4000);
            });

    {
        const QSignalBlocker modeBlocker(m_textureLayoutMode);
        const QSignalBlocker targetBlocker(m_textureTarget);
        const int mode = 0; // Always use one-piece Atlas until split-texture conversion is ready.
        m_textureLayoutMode->setCurrentIndex(mode);
        m_textureTarget->clear();
        if (mode == 0) {
            m_textureTarget->addItem(tr("Atlas"), "atlas");
        } else {
            m_textureTarget->addItem(tr("Head"), "head");
            m_textureTarget->addItem(tr("Body"), "body");
        }
        const QString savedTarget = QSettings().value(
            "textureLayout/target", mode == 0 ? "atlas" : "head").toString();
        const int savedIndex = m_textureTarget->findData(savedTarget);
        m_textureTarget->setCurrentIndex(savedIndex >= 0 ? savedIndex : 0);
    }
    switchTextureTarget();

    const QString defaultAvatar = QDir(QCoreApplication::applicationDirPath())
        .filePath("assets/makehuman/models/makehuman_base_reference.obj");
    // Generate the built-in transparent UV overlay from the bundled hm08 mesh.
    // It is a display-only layer and is never included in exported texture pixels.
    if (QFileInfo::exists(defaultAvatar)) {
        QString guideError;
        const QImage guide = UVGuideGenerator::fromObj(
            defaultAvatar, QSize(1024, 1024), QColor(0, 220, 255, 230), 1.0, true,
            &guideError);
        if (!guide.isNull()) {
            m_atlasEditor->setUvGuideImage(guide);
            m_atlasEditor->setUvGuideVisible(m_uvGuideVisibleCheck->isChecked());
        } else {
            statusBar()->showMessage(
                tr("Built-in UV guide could not be generated: %1").arg(guideError), 8000);
        }
    }
    chooseAvatarGender();
}

QString MainWindow::bundledDefaultSkinTexture(const QString &gender) const
{
    const QString root = QDir(QCoreApplication::applicationDirPath())
        .filePath("assets/makehuman");
    QFile catalog(QDir(root).filePath("skin-catalog.json"));
    if (!catalog.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument document = QJsonDocument::fromJson(catalog.readAll());
    if (!document.isObject()) return {};
    const QJsonArray entries = document.object().value("entries").toArray();

    // Select a deterministic official CC0 female skin for the initial atlas.
    for (const QJsonValue &value : entries) {
        const QJsonObject entry = value.toObject();
        const QString packId = gender.compare("male", Qt::CaseInsensitive) == 0
            ? QStringLiteral("makehuman-skins-male")
            : QStringLiteral("makehuman-skins-female");
        if (entry.value("packId").toString() != packId ||
            !entry.value("textureExists").toBool()) continue;
        const QString relative = entry.value("texturePath").toString();
        if (relative.isEmpty()) continue;
        const QString candidate = QDir(root).filePath(relative);
        if (QFileInfo::exists(candidate)) return candidate;
    }
    return {};
}

void MainWindow::loadBundledDefaultSkin(const QString &gender)
{
    const QString texture = bundledDefaultSkinTexture(gender);
    if (texture.isEmpty()) {
        statusBar()->showMessage(
            tr("No bundled default skin texture found. Choose a skin from the resource library."),
            7000);
        return;
    }
    const int atlasMode = m_textureLayoutMode->findData(QStringLiteral("single"));
    if (atlasMode >= 0 && m_textureLayoutMode->currentIndex() != atlasMode)
        m_textureLayoutMode->setCurrentIndex(atlasMode);
    if (m_atlasEditor->setBaseTexture(texture)) {
        m_activeSkinAssetPath = texture;
        if (m_assetLibraryDock)
            m_assetLibraryDock->setAssetActive(texture, QStringLiteral("skin_texture"), true);
        if (m_uvEditor == m_atlasEditor) updatePreviewMaterialTextures();
        statusBar()->showMessage(
            tr("Default one-piece skin texture loaded: %1").arg(QFileInfo(texture).fileName()),
            6000);
    }
}

void MainWindow::loadBundledDefaultAvatar()
{
    QString error;
    const QString gender = m_currentGender.isEmpty() ? QStringLiteral("female") : m_currentGender;
    // Restoring the base mesh must not discard a separately selected skin.
    if (!loadGenderAvatar(gender, &error, false))
        statusBar()->showMessage(tr("Could not restore default avatar: %1").arg(error), 8000);
}

void MainWindow::chooseAvatarGender()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Choose Your Base Avatar"));
    dialog.setModal(true);
    dialog.setMinimumWidth(440);
    auto *layout = new QVBoxLayout(&dialog);
    auto *heading = new QLabel(tr("Choose a starting body model"), &dialog);
    QFont headingFont = heading->font();
    headingFont.setPointSize(16);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    heading->setAlignment(Qt::AlignCenter);
    layout->addWidget(heading);
    auto *description = new QLabel(
        tr("Choose the body profile. Required mouth components and optional add-ons are tracked in the avatar profile; separate component meshes are assembled in a later stage."),
        &dialog);
    description->setWordWrap(true);
    description->setAlignment(Qt::AlignCenter);
    layout->addWidget(description);

    auto *standardGroup = new QGroupBox(tr("Required for a complete avatar — assembly pending"), &dialog);
    auto *standardLayout = new QVBoxLayout(standardGroup);
    const QStringList standardComponents = {
        tr("Teeth"), tr("Tongue")
    };
    for (const QString &component : standardComponents) {
        auto *check = new QCheckBox(component, standardGroup);
        check->setChecked(true);
        check->setEnabled(false);
        standardLayout->addWidget(check);
    }
    layout->addWidget(standardGroup);

    auto *optionalGroup = new QGroupBox(tr("Optional components"), &dialog);
    auto *optionalLayout = new QVBoxLayout(optionalGroup);
    const QList<QPair<QString, QString>> optionalComponents = {
        {tr("Eyes"), QStringLiteral("eyes")},
        {tr("Hair"), QStringLiteral("hair")},
        {tr("Eyebrows"), QStringLiteral("eyebrows")},
        {tr("Eyelashes"), QStringLiteral("eyelashes")},
        {tr("Clothing (skirt / tights)"), QStringLiteral("clothing")},
        {tr("Accessories"), QStringLiteral("accessories")},
        {tr("Genital anatomy — all types"), QStringLiteral("genital")}
    };
    QHash<QString, QCheckBox *> optionalChecks;
    const QSettings settings;
    const bool legacyProfile = settings.value(QStringLiteral("avatar/components/profileVersion"), 0).toInt() < 2;
    for (const auto &component : optionalComponents) {
        auto *check = new QCheckBox(component.first, optionalGroup);
        check->setChecked(!legacyProfile && settings.value(
            QStringLiteral("avatar/components/") + component.second, false).toBool());
        optionalLayout->addWidget(check);
        optionalChecks.insert(component.second, check);
    }
    auto *optionalNote = new QLabel(
        tr("Selections are saved to the avatar profile. Separate proxy meshes require fitting and multi-part assembly before they can appear in the 3D preview. Genital anatomy is always optional."),
        optionalGroup);
    optionalNote->setWordWrap(true);
    optionalLayout->addWidget(optionalNote);
    layout->addWidget(optionalGroup);

    auto *buttons = new QHBoxLayout();
    auto *female = new QPushButton(tr("Female"), &dialog);
    auto *male = new QPushButton(tr("Male"), &dialog);
    female->setMinimumHeight(72);
    male->setMinimumHeight(72);
    female->setMinimumWidth(160);
    male->setMinimumWidth(160);
    buttons->addWidget(female);
    buttons->addWidget(male);
    layout->addLayout(buttons);
    QString selectedGender;
    connect(female, &QPushButton::clicked, &dialog, [&] {
        selectedGender = QStringLiteral("female");
        dialog.accept();
    });
    connect(male, &QPushButton::clicked, &dialog, [&] {
        selectedGender = QStringLiteral("male");
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted || selectedGender.isEmpty()) {
        close();
        return;
    }
    QSettings profileSettings;
    for (auto it = optionalChecks.cbegin(); it != optionalChecks.cend(); ++it)
        profileSettings.setValue(QStringLiteral("avatar/components/") + it.key(),
                                 it.value()->isChecked());
    profileSettings.setValue(QStringLiteral("avatar/components/profileVersion"), 2);

    QString error;
    if (!loadGenderAvatar(selectedGender, &error)) {
        QMessageBox::critical(this, tr("Avatar Loading Failed"), error);
        close();
    }
}

bool MainWindow::loadGenderAvatar(const QString &gender, QString *error, bool loadDefaultSkin)
{
    const QString normalized = gender.compare("male", Qt::CaseInsensitive) == 0
        ? QStringLiteral("male") : QStringLiteral("female");
    const QString root = QDir(QCoreApplication::applicationDirPath())
        .filePath("assets/makehuman");
    const QString mesh = QDir(root).filePath("models/makehuman_base_reference.obj");
    const QString target = QDir(root).filePath(
        QString("morphs/gender/caucasian-%1-young.target").arg(normalized));
    if (!QFileInfo::exists(mesh)) {
        if (error) *error = tr("The bundled full-body hm08 base model is missing: %1").arg(mesh);
        return false;
    }
    if (!QFileInfo::exists(target)) {
        if (error) *error = tr("The bundled %1 body-shape target is missing: %2")
            .arg(normalized, target);
        return false;
    }
    if (!m_preview3D->loadObjMesh(mesh, error)) return false;
    if (!m_preview3D->loadMorphTarget(target, error)) return false;
    m_activeModelAssetPath = mesh;
    if (m_assetLibraryDock)
        m_assetLibraryDock->setAssetActive(mesh, QStringLiteral("model"), true);

    // Apply the official CC0 macrodetails target to the matching hm08 base topology.
    m_preview3D->setMorphWeight(1.0f);
    m_currentGender = normalized;
    m_faceMorphDock->setGender(normalized);
    m_bodyMorphDock->setGender(normalized);
    m_faceMorphDock->setMeshLoaded(true);
    m_bodyMorphDock->setMeshLoaded(true);
    {
        const QSignalBlocker genderBlocker(m_muscleGender);
        m_muscleGender->setCurrentIndex(m_muscleGender->findData(normalized));
    }
    m_morphWeight->setValue(100);
    m_morphWeight->setEnabled(false);
    m_chestWeight->setValue(50);
    m_backWeight->setValue(50);
    m_chestWeight->setEnabled(false);
    m_backWeight->setEnabled(false);
    m_morphTargetLabel->setText(tr("%1 base body shape loaded")
        .arg(normalized == "male" ? tr("Male") : tr("Female")));
    refreshMaterialSlotSelectors();
    if (loadDefaultSkin) loadBundledDefaultSkin(normalized);
    updatePreviewMaterialTextures();
    statusBar()->showMessage(
        tr("%1 full-body model and matching one-piece skin loaded.")
            .arg(normalized == "male" ? tr("Male") : tr("Female")), 7000);
    return true;
}

void MainWindow::refreshLayerList()
{
    const int selected = m_uvEditor->selectedLayerIndex();
    const QSignalBlocker blocker(m_layerList);
    m_layerList->clear();
    for (int i = 0; i < m_uvEditor->photoLayerCount(); ++i) {
        const bool locked = m_uvEditor->photoLayerLocked(i);
        auto *item = new QListWidgetItem(
            (locked ? QString::fromUtf8("LOCK ") : QString()) + m_uvEditor->photoLayerName(i),
            m_layerList);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable
                       | Qt::ItemIsEnabled);
        item->setCheckState(m_uvEditor->photoLayerVisible(i) ? Qt::Checked : Qt::Unchecked);
    }
    m_layerList->setCurrentRow(selected);
    updateLayerSelection(selected);
}

void MainWindow::updateLayerSelection(int index)
{
    updateLayerMaskControls(index);
    const QSignalBlocker blocker(m_layerList);
    if (index >= 0 && index < m_layerList->count())
        m_layerList->setCurrentRow(index);
    const bool valid = index >= 0 && index < m_uvEditor->photoLayerCount();
    const bool locked = valid && m_uvEditor->photoLayerLocked(index);
    m_lockLayer->setEnabled(valid);
    m_lockLayer->setText(locked ? tr("Unlock") : tr("Lock"));
    m_layerUp->setEnabled(valid && index + 1 < m_uvEditor->photoLayerCount());
    m_layerDown->setEnabled(valid && index > 0);
}

void MainWindow::updateLayerMaskControls(int index)
{
    const bool valid = index >= 0 && index < m_uvEditor->photoLayerCount();
    const QSignalBlocker shapeBlocker(m_layerMaskShape);
    const QSignalBlocker featherBlocker(m_layerFeather);
    m_layerMaskShape->setEnabled(valid);
    m_layerFeather->setEnabled(valid);
    if (valid) {
        m_layerMaskShape->setCurrentIndex(m_layerMaskShape->findData(
            m_uvEditor->selectedLayerMaskShape()));
        m_layerFeather->setValue(m_uvEditor->selectedLayerFeather());
    } else {
        m_layerMaskShape->setCurrentIndex(0);
        m_layerFeather->setValue(24);
    }
}

void MainWindow::toggleSelectedLayerLock()
{
    const int index = m_layerList->currentRow();
    if (index < 0) return;
    m_uvEditor->setPhotoLayerLocked(index, !m_uvEditor->photoLayerLocked(index));
    refreshLayerList();
}

void MainWindow::updateLayerControls(bool hasLayer, qreal scalePercent,
                                     qreal rotationDegrees, int opacityPercent)
{
    const QSignalBlocker scaleBlocker(m_layerScale);
    const QSignalBlocker rotationBlocker(m_layerRotation);
    const QSignalBlocker opacityBlocker(m_layerOpacity);
    m_layerScale->setValue(scalePercent);
    m_layerRotation->setValue(rotationDegrees);
    m_layerOpacity->setValue(opacityPercent);
    m_layerScale->setEnabled(hasLayer);
    m_layerRotation->setEnabled(hasLayer);
    m_layerOpacity->setEnabled(hasLayer);
    m_resetLayer->setEnabled(hasLayer);
    m_layerMaskShape->setEnabled(hasLayer);
    m_layerFeather->setEnabled(hasLayer);
}


bool MainWindow::activateLibraryAsset(const QString &path, const QString &kind)
{
    if (kind == "skin_material") {
        makeskin::MhMatDocument material;
        std::string error;
        if (!material.loadFromFile(path.toStdString(), &error)) {
            QMessageBox::warning(this, tr("Cannot read material"), QString::fromStdString(error));
            return false;
        }
        const auto diffuse = material.value("diffuseTexture");
        if (diffuse.empty()) {
            QMessageBox::information(this, tr("Skin material"), tr("This material has no diffuse texture."));
            return false;
        }
        const QString texturePath = QString::fromStdString(
            makeskin::MhMatDocument::resolveTexturePath(path.toStdString(), diffuse));
        const int atlasMode = m_textureLayoutMode->findData(QStringLiteral("single"));
        if (atlasMode >= 0 && m_textureLayoutMode->currentIndex() != atlasMode)
            m_textureLayoutMode->setCurrentIndex(atlasMode);
        if (!QFileInfo::exists(texturePath) || !m_uvEditor->setBaseTexture(texturePath)) {
            QMessageBox::warning(this, tr("Cannot load skin"),
                                 tr("The material's diffuse texture could not be loaded: %1").arg(texturePath));
            return false;
        }
        statusBar()->showMessage(
            tr("Skin texture loaded. UV compatibility is not verified: %1").arg(QFileInfo(path).fileName()), 7000);
        return true;
    }

    if (kind == "skin_texture") {
        const int atlasMode = m_textureLayoutMode->findData(QStringLiteral("single"));
        if (atlasMode >= 0 && m_textureLayoutMode->currentIndex() != atlasMode)
            m_textureLayoutMode->setCurrentIndex(atlasMode);
        if (!m_uvEditor->setBaseTexture(path)) {
            QMessageBox::warning(this, tr("Cannot load skin"), tr("The selected image could not be loaded."));
            return false;
        }
        statusBar()->showMessage(
            tr("Skin texture loaded. UV compatibility is not verified: %1").arg(QFileInfo(path).fileName()), 7000);
        return true;
    }

    if (kind == "model") {
        QString error;
        if (!m_preview3D->loadObjMesh(path, &error)) {
            QMessageBox::warning(this, tr("Cannot load 3D mesh"), error);
            return false;
        }
        refreshMaterialSlotSelectors();
        updatePreviewMaterialTextures();
        if (m_faceMorphDock) m_faceMorphDock->setMeshLoaded(false);
        if (m_bodyMorphDock) m_bodyMorphDock->setMeshLoaded(false);
        m_morphWeight->setEnabled(false);
        m_chestWeight->setEnabled(false);
        m_backWeight->setEnabled(false);
        m_morphWeight->setValue(50);
        m_chestWeight->setValue(50);
        m_backWeight->setValue(50);
        m_morphTargetLabel->setText(tr("No muscle preset loaded"));
        statusBar()->showMessage(tr("3D model loaded: %1").arg(QFileInfo(path).fileName()), 6000);
        return true;
    }

    if (kind == "muscle_target" || kind == "morph_target") {
        if (!m_preview3D->hasMesh()) {
            QMessageBox::information(this, tr("Load Base Mesh First"),
                tr("Load the exact matching MakeHuman base OBJ before loading a morph target."));
            return false;
        }
        const auto answer = QMessageBox::warning(
            this, tr("Verify Base Mesh Compatibility"),
            tr("Morph targets depend on the exact base mesh topology and vertex order. "
               "The application cannot prove this file matches the loaded model. Continue only if you have verified the pair."),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes)
            return false;
        QString error;
        if (!m_preview3D->loadMorphTarget(path, &error)) {
            QMessageBox::warning(this, tr("Cannot load morph target"), error);
            return false;
        }
        m_morphWeight->setValue(0);
        m_morphWeight->setEnabled(true);
        m_morphTargetLabel->setText(QFileInfo(path).completeBaseName() + " (0%)");
        statusBar()->showMessage(tr("Morph target loaded: %1").arg(QFileInfo(path).fileName()), 6000);
        return true;
    }

    if (kind == "proxy") {
        QMessageBox::information(this, tr("MakeHuman Proxy"),
            tr("This proxy or clothing definition is indexed in the library. Automatic proxy fitting and assembly are not implemented yet.\n\n%1")
                .arg(path));
        return false;
    }

    statusBar()->showMessage(
        tr("Resource indexed but not directly applicable as a base skin: %1").arg(QFileInfo(path).fileName()), 5000);
    return false;
}

void MainWindow::createMenus()
{
    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    auto *openBase = fileMenu->addAction(tr("Open Base Texture..."));
    connect(openBase, &QAction::triggered, this, &MainWindow::openBaseTexture);
    auto *addPhoto = fileMenu->addAction(tr("Add Photo Layer..."));
    connect(addPhoto, &QAction::triggered, this, &MainWindow::addPhotoLayer);
    auto *openMaterial = fileMenu->addAction(tr("Open MHMAT Material..."));
    connect(openMaterial, &QAction::triggered, this, &MainWindow::openMaterialFile);
    auto *exportSkin = fileMenu->addAction(tr("Export Skin Texture Only..."));
    connect(exportSkin, &QAction::triggered, this, &MainWindow::exportSkinTexture);
    auto *exportMaterial = fileMenu->addAction(tr("Export Combined Skin + MHMAT..."));
    connect(exportMaterial, &QAction::triggered, this, &MainWindow::exportMaterialFile);
    fileMenu->addSeparator();

    auto *avatarMenu = menuBar()->addMenu(tr("&Avatar"));
    auto *chooseGender = avatarMenu->addAction(tr("Choose Male / Female Base..."));
    connect(chooseGender, &QAction::triggered, this, &MainWindow::chooseAvatarGender);

    auto *makeHumanMenu = menuBar()->addMenu(tr("&MakeHuman Assets"));
    auto *loadSkin = makeHumanMenu->addAction(tr("Load MakeHuman Skin..."));
    connect(loadSkin, &QAction::triggered, this, &MainWindow::openMakeHumanSkin);
    auto *browseSkins = makeHumanMenu->addAction(tr("Browse Installed Skin Library..."));
    connect(browseSkins, &QAction::triggered, this, &MainWindow::browseMakeHumanSkins);
    auto *loadProxy = makeHumanMenu->addAction(tr("Load MakeHuman Proxy Model + Skin..."));
    connect(loadProxy, &QAction::triggered, this, &MainWindow::loadMakeHumanProxy);
    auto *loadMesh = makeHumanMenu->addAction(tr("Load MakeHuman OBJ into 3D Preview..."));
    connect(loadMesh, &QAction::triggered, this, &MainWindow::loadAvatarMesh);
    auto *loadTarget = makeHumanMenu->addAction(tr("Load MakeHuman Morph Target (.target)..."));
    connect(loadTarget, &QAction::triggered, this, &MainWindow::loadMorphTarget);
    auto *inspectMesh = makeHumanMenu->addAction(tr("Inspect MakeHuman Base Mesh..."));
    connect(inspectMesh, &QAction::triggered, this, &MainWindow::inspectMakeHumanBaseMesh);
    auto *generateSeamCandidate = makeHumanMenu->addAction(
        tr("Generate Head / Body Seam Candidate Profile..."));
    connect(generateSeamCandidate, &QAction::triggered,
            this, &MainWindow::generateSeamCandidateProfile);

    auto *previewSplit = makeHumanMenu->addAction(
        tr("Preview Head / Body Split (Candidate Diagnostic)..."));
    connect(previewSplit, &QAction::triggered,
            this, &MainWindow::previewHeadBodySplitDiagnostic);

    auto *editSeam = makeHumanMenu->addAction(tr("Edit Seam Candidate Control Points"));
    editSeam->setCheckable(true);
    connect(editSeam, &QAction::toggled, this, [this, editSeam](bool enabled) {
        m_preview3D->setSeamCandidateEditingEnabled(enabled);
        editSeam->setChecked(m_preview3D->seamCandidateEditingEnabled());
        if (enabled && !m_preview3D->seamCandidateEditingEnabled())
            statusBar()->showMessage(tr("Generate or load a seam Candidate profile before editing."), 5000);
        else
            statusBar()->showMessage(enabled ? tr("Seam point editing enabled.") : tr("Seam point editing disabled."), 4000);
    });
    auto *undoSeam = makeHumanMenu->addAction(tr("Undo Seam Point Edit"));
    undoSeam->setShortcut(QKeySequence::Undo);
    connect(undoSeam, &QAction::triggered, m_preview3D, &Preview3D::undoSeamCandidateEdit);
    auto *redoSeam = makeHumanMenu->addAction(tr("Redo Seam Point Edit"));
    redoSeam->setShortcut(QKeySequence::Redo);
    connect(redoSeam, &QAction::triggered, m_preview3D, &Preview3D::redoSeamCandidateEdit);
    makeHumanMenu->addSeparator();
    auto *assetFolder = makeHumanMenu->addAction(tr("Open MakeHuman Asset Folder..."));
    connect(assetFolder, &QAction::triggered, this, [this] {
        const QString root = QDir(QCoreApplication::applicationDirPath())
                                 .filePath("assets/makehuman");
        if (!QDir(root).exists()) {
            QMessageBox::information(this, tr("MakeHuman Assets Not Installed"),
                "Run tools/Download-MakeHumanAssets.ps1 from the source repository "
                "before packaging to populate this folder.");
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(root));
    });

    fileMenu->addSeparator();
    auto *quit = fileMenu->addAction(tr("Exit"));
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *languageMenu = menuBar()->addMenu(tr("&Language"));
    auto *languageGroup = new QActionGroup(this);
    languageGroup->setExclusive(true);
    const QList<QPair<QString, QString>> languages = {
        {QStringLiteral("English"), QStringLiteral("en")},
        {QStringLiteral("简体中文"), QStringLiteral("zh_CN")},
        {QStringLiteral("日本語"), QStringLiteral("ja_JP")},
        {QStringLiteral("한국어"), QStringLiteral("ko_KR")},
        {QStringLiteral("Deutsch"), QStringLiteral("de_DE")},
        {QStringLiteral("Français"), QStringLiteral("fr_FR")}
    };
    const QString currentLanguage = QSettings().value("ui/language", "en").toString();
    for (const auto &language : languages) {
        auto *action = languageMenu->addAction(language.first);
        action->setCheckable(true);
        action->setChecked(language.second == currentLanguage);
        action->setData(language.second);
        languageGroup->addAction(action);
    }
    connect(languageGroup, &QActionGroup::triggered, this, [this](QAction *action) {
        QSettings settings;
        settings.setValue("ui/language", action->data().toString());
        QMessageBox::information(this, tr("Language"),
            tr("The language setting has been saved. Restart MakeSkin Studio to apply it."));
    });

    auto *helpMenu = menuBar()->addMenu(tr("&Help"));
    auto *about = helpMenu->addAction(tr("About"));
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
        this, tr("Open UV Base Texture"), QString(),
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
        this, tr("Add Photo Layer"), QString(),
        "Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)");
    if (path.isEmpty()) return;
    if (!m_uvEditor->addPhotoLayer(path)) {
        QMessageBox::warning(this, "Cannot add photo", "Load a base texture first, then add a photo.");
        return;
    }
    statusBar()->showMessage("Photo layer added. Drag to move; use the layer controls to scale, rotate and adjust opacity.", 6000);
}

void MainWindow::openMaterialFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open MHMAT Material"), QString(), "MakeHuman Material (*.mhmat);;All Files (*)");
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
                summary += "\n\nBase Color texture loaded into the UV editor.";
            } else {
                summary += "\n\nBase Color texture exists but could not be decoded.";
            }
        } else {
            summary += "\n\nBase Color texture file was not found: " + texturePath;
        }
    }

    QMessageBox::information(this, "MHMAT Material Parsed", summary);
    statusBar()->showMessage("MHMAT parsed successfully: " + path, 5000);
}

void MainWindow::openMakeHumanSkin()
{
    const QString bundledSkins = QDir(QCoreApplication::applicationDirPath())
                                     .filePath("assets/makehuman/packs");
    const QString startDir = QDir(bundledSkins).exists()
        ? bundledSkins : QCoreApplication::applicationDirPath();

    const QString path = QFileDialog::getOpenFileName(
        this, tr("Load MakeHuman Skin Texture"), startDir,
        "Skin Images (*.png *.jpg *.jpeg *.tif *.tiff)");
    if (path.isEmpty()) return;

    if (!m_uvEditor->setBaseTexture(path)) {
        QMessageBox::warning(this, "Cannot load skin",
                             "The selected image could not be loaded as a UV base texture.");
        return;
    }
    statusBar()->showMessage("MakeHuman skin loaded into the combined-atlas editor: " + path, 6000);
}


void MainWindow::browseMakeHumanSkins()
{
    QString assetRoot = QDir(QCoreApplication::applicationDirPath())
                            .filePath("assets/makehuman/packs");
    if (!QDir(assetRoot).exists()) {
        assetRoot = QDir::current().filePath("assets/makehuman/packs");
    }

    SkinAssetBrowserDialog dialog(assetRoot, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString texturePath = dialog.selectedTexturePath();
    if (texturePath.isEmpty())
        return;
    if (!m_uvEditor->setBaseTexture(texturePath)) {
        QMessageBox::warning(this, "Cannot apply skin",
            "The selected diffuse texture could not be loaded into the UV editor.");
        return;
    }
    statusBar()->showMessage(
        "MakeHuman skin applied (UV compatibility unverified): " + texturePath, 6000);
}

void MainWindow::generateSeamCandidateProfile()
{
    const QString objPath = QFileDialog::getOpenFileName(
        this, tr("Select Source Avatar OBJ"), QString(),
        tr("Wavefront OBJ Mesh (*.obj)"));
    if (objPath.isEmpty()) return;

    QFile sourceFile(objPath);
    if (!sourceFile.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Cannot Read OBJ"),
                             tr("The selected OBJ file could not be opened: %1")
                                 .arg(sourceFile.errorString()));
        return;
    }
    const QByteArray sourceBytes = sourceFile.readAll();
    sourceFile.close();
    const std::string exactObjBytes(sourceBytes.constData(),
                                    static_cast<std::size_t>(sourceBytes.size()));

    bool ok = false;
    const QString group = QInputDialog::getText(
        this, tr("OBJ Source Group"), tr("Exact OBJ group name to analyze:"),
        QLineEdit::Normal, QStringLiteral("body"), &ok).trimmed();
    if (!ok) return;
    if (group.isEmpty()) {
        QMessageBox::warning(this, tr("Missing OBJ Group"),
                             tr("Enter the exact group name. Empty-group scanning is not enabled."));
        return;
    }

    const QStringList axes = {QStringLiteral("Y"), QStringLiteral("X"), QStringLiteral("Z")};
    const QString axisText = QInputDialog::getItem(
        this, tr("Seam Plane Axis"), tr("Choose the axis for the candidate plane:"),
        axes, 0, false, &ok);
    if (!ok) return;
    const makeskin::uv::SeamAxis axis = axisText == QStringLiteral("X")
        ? makeskin::uv::SeamAxis::X
        : axisText == QStringLiteral("Z")
            ? makeskin::uv::SeamAxis::Z : makeskin::uv::SeamAxis::Y;

    const double coordinate = QInputDialog::getDouble(
        this, tr("Seam Plane Coordinate"),
        tr("%1-axis coordinate (source mesh units):").arg(axisText),
        axis == makeskin::uv::SeamAxis::Y ? 6.0 : 0.0,
        -1000000.0, 1000000.0, 6, &ok);
    if (!ok) return;

    const QStringList sideChoices = {
        tr("Positive side = Head (candidate convention)"),
        tr("Negative side = Head (candidate convention)")
    };
    const QString side = QInputDialog::getItem(
        this, tr("Head Side Convention"),
        tr("Choose which side should be labeled Head:"),
        sideChoices, 0, false, &ok);
    if (!ok) return;
    const bool positiveSideIsHead = side == sideChoices.front();

    makeskin::uv::HeadBodySeamProfile candidate;
    std::string error;
    if (!makeskin::uv::HeadBodySeamProfileFactory::createCandidateFromObj(
            exactObjBytes, group.toStdString(), axis, coordinate, 1e-6,
            positiveSideIsHead, candidate, &error)) {
        QMessageBox::warning(this, tr("Seam Candidate Generation Failed"),
                             QString::fromStdString(error));
        return;
    }

    const QString suggestedPath = QFileInfo(objPath).absolutePath() + QDir::separator() +
        QFileInfo(objPath).completeBaseName() +
        QStringLiteral("_head_body_seam_candidate.json");
    const QString savePath = QFileDialog::getSaveFileName(
        this, tr("Save Candidate Seam Profile"), suggestedPath,
        tr("Seam Profile JSON (*.json)"));
    if (savePath.isEmpty()) return;

    QString saveError;
    if (!makeskin::app::HeadBodySeamProfileJsonStore::saveFile(
            savePath, candidate, &saveError)) {
        QMessageBox::warning(this, tr("Cannot Save Seam Profile"), saveError);
        return;
    }

    const QString axisLabel = axisText;
    const QString summary = tr(
        "Candidate profile saved successfully.\n\n"
        "Review status: CANDIDATE (not approved)\n"
        "Source group: %1\n"
        "Seam plane: %2 = %3\n"
        "Ordered contour points: %4\n"
        "Source vertices: %5\n"
        "Source polygons in group: %6\n"
        "Source SHA-256: %7\n\n"
        "This profile is not certified as an anatomical neck seam. "
        "Visually inspect it and test all required body/gender morphs before any approval.")
        .arg(QString::fromStdString(candidate.sourceGroup), axisLabel)
        .arg(coordinate, 0, 'f', 6)
        .arg(static_cast<qulonglong>(candidate.seamLoop.size()))
        .arg(static_cast<qulonglong>(candidate.sourceVertexCount))
        .arg(static_cast<qulonglong>(candidate.sourceFaceCount))
        .arg(QString::fromStdString(candidate.sourceMeshSha256));
    QVector<QVector3D> overlayPoints;
    overlayPoints.reserve(static_cast<int>(candidate.seamLoop.size()));
    for (const auto &point : candidate.seamLoop)
        overlayPoints.append(QVector3D(float(point.x), float(point.y), float(point.z)));
    QString overlayError;
    const int seamPlaneAxis = axis == makeskin::uv::SeamAxis::X ? 0
        : axis == makeskin::uv::SeamAxis::Y ? 1 : 2;
    const bool overlayShown = m_preview3D->setSeamCandidateOverlay(
        objPath, overlayPoints, seamPlaneAxis, float(coordinate), &overlayError);
    if (overlayShown) {
        QObject::disconnect(m_seamEditSaveConnection);
        m_seamEditSaveConnection = connect(
            m_preview3D, &Preview3D::seamCandidatePointsCommitted,
            this, [this, candidate, savePath](const QVector<QVector3D> &editedPoints) mutable {
                candidate.seamLoop.clear();
                candidate.seamLoop.reserve(static_cast<std::size_t>(editedPoints.size()));
                for (const QVector3D &point : editedPoints)
                    candidate.seamLoop.push_back({double(point.x()), double(point.y()), double(point.z())});
                QString persistError;
                if (!makeskin::app::HeadBodySeamProfileJsonStore::saveFile(
                        savePath, candidate, &persistError)) {
                    statusBar()->showMessage(
                        tr("Edited seam points are in memory but could not be saved: %1").arg(persistError),
                        9000);
                } else {
                    statusBar()->showMessage(
                        tr("Seam Candidate control points saved: %1").arg(QFileInfo(savePath).fileName()),
                        5000);
                }
            });
        QMessageBox::information(this, tr("Candidate Profile Saved"),
                                 summary + tr("\n\nThe unapproved contour is now drawn in red on the matching 3D preview."));
    } else {
        QMessageBox::information(this, tr("Candidate Profile Saved"),
                                 summary + tr("\n\n3D overlay not shown: %1").arg(overlayError));
    }
    statusBar()->showMessage(tr("Unapproved seam Candidate saved: %1").arg(savePath), 8000);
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

void MainWindow::exportSkinTexture()
{
    const QImage composite = m_uvEditor->compositeImage();
    if (composite.isNull()) {
        QMessageBox::warning(this, tr("Nothing to export"),
                             tr("Load a base skin texture before exporting."));
        return;
    }

    const int targetWidth = m_targetExportWidth
        ? m_targetExportWidth->value() : composite.width();
    const int targetHeight = qMax(1, qRound(
        double(composite.height()) * targetWidth / qMax(1, composite.width())));
    QImage output = composite;
    if (output.width() != targetWidth || output.height() != targetHeight) {
        output = composite.scaled(targetWidth, targetHeight,
                                  Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    const QString targetId = m_textureTarget->currentData().toString();
    const QString defaultName = targetId.isEmpty()
        ? QStringLiteral("skin.png")
        : QStringLiteral("skin-%1.png").arg(targetId);
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export Skin Texture"), defaultName, tr("PNG Image (*.png)"));
    if (path.isEmpty()) return;
    if (!output.save(path, "PNG")) {
        QMessageBox::warning(this, tr("Texture export failed"),
                             tr("Could not write the skin texture: %1").arg(path));
        return;
    }
    QMessageBox::information(this, tr("Skin texture exported"),
        tr("Texture target: %1\nImage: %2\nSize: %3 x %4")
            .arg(m_textureTarget->currentText(), path)
            .arg(output.width()).arg(output.height()));
    statusBar()->showMessage(tr("Standalone skin texture exported: %1").arg(path), 6000);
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
        "The currently selected texture target and its MHMAT material were exported.\n\n"
        "Texture: " + texturePath + "\nMaterial: " + path);
    statusBar()->showMessage("Current texture target material exported: " + path, 6000);
}


void MainWindow::previewHeadBodySplitDiagnostic()
{
    const QString objPath = QFileDialog::getOpenFileName(
        this, tr("Select the exact source OBJ for this Candidate profile"),
        m_activeModelAssetPath.isEmpty() ? QString() : QFileInfo(m_activeModelAssetPath).absolutePath(),
        tr("Wavefront OBJ Mesh (*.obj)"));
    if (objPath.isEmpty()) return;

    const QString profilePath = QFileDialog::getOpenFileName(
        this, tr("Select saved seam Candidate profile"), QFileInfo(objPath).absolutePath(),
        tr("Seam Profile JSON (*.json)"));
    if (profilePath.isEmpty()) return;

    QFile objFile(objPath);
    if (!objFile.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Cannot Read OBJ"), objFile.errorString());
        return;
    }
    const QByteArray objBytes = objFile.readAll();
    objFile.close();
    const std::string exactObj(objBytes.constData(), static_cast<std::size_t>(objBytes.size()));

    makeskin::uv::HeadBodySeamProfile profile;
    QString qtError;
    if (!makeskin::app::HeadBodySeamProfileJsonStore::loadFile(profilePath, profile, &qtError)) {
        QMessageBox::warning(this, tr("Invalid Seam Profile"), qtError);
        return;
    }
    if (profile.reviewStatus != makeskin::uv::SeamReviewStatus::Candidate) {
        QMessageBox::warning(this, tr("Candidate Diagnostic Only"),
            tr("This preview action accepts Candidate profiles only. Approved profiles use a separate production workflow."));
        return;
    }

    makeskin::uv::SeamSourceIdentity identity;
    makeskin::uv::ObjSourceIdentityOptions identityOptions;
    identityOptions.requiredGroup = profile.sourceGroup;
    std::string error;
    if (!makeskin::uv::ObjSourceIdentityReader::inspect(exactObj, identityOptions, identity, &error)) {
        QMessageBox::warning(this, tr("Source Identity Failed"), QString::fromStdString(error));
        return;
    }
    const auto sourceCheck = makeskin::uv::HeadBodySeamProfileValidator::validateForSource(profile, identity);
    if (!sourceCheck.valid) {
        QMessageBox::warning(this, tr("Source OBJ Does Not Match"),
            tr("The selected OBJ must exactly match the profile's SHA-256, vertex count, face count and group.\n\n%1")
                .arg(QString::fromStdString(sourceCheck.error)));
        return;
    }

    makeskin::uv::ObjUvReadOptions readOptions;
    readOptions.requiredGroup = profile.sourceGroup;
    std::vector<makeskin::uv::GeometricUvTriangle> sourceTriangles;
    if (!makeskin::uv::ObjUvTriangleReader::parseGeometric(exactObj, readOptions, sourceTriangles, &error)) {
        QMessageBox::warning(this, tr("OBJ UV Read Failed"), QString::fromStdString(error));
        return;
    }

    makeskin::uv::SeamClipConfig clipConfig;
    clipConfig.axis = profile.axis;
    clipConfig.coordinate = profile.coordinate;
    clipConfig.tolerance = profile.tolerance;
    clipConfig.positiveSideIsHead = profile.positiveSideIsHead;
    makeskin::uv::SeamClipResult clipped;
    if (!makeskin::uv::HeadBodySeamClipper::clip(sourceTriangles, clipConfig, clipped, &error)) {
        QMessageBox::warning(this, tr("Split Diagnostic Failed"), QString::fromStdString(error));
        return;
    }

    makeskin::uv::SeamVertexRegistryResult registry;
    if (!makeskin::uv::HeadBodySeamVertexRegistry::build(
            clipped, profile.axis, profile.coordinate, profile.tolerance, registry, &error)) {
        QMessageBox::warning(this, tr("Seam Registration Failed"), QString::fromStdString(error));
        return;
    }
    makeskin::uv::AssembledSeamMesh assembled;
    makeskin::uv::SeamAssemblyReport audit;
    if (!makeskin::uv::HeadBodySeamAssembler::assemble(
            registry, profile.tolerance, assembled, audit, &error)) {
        QMessageBox::warning(this, tr("Reassembly Failed"), QString::fromStdString(error));
        return;
    }

    QTemporaryDir previewFiles;
    if (!previewFiles.isValid()) {
        QMessageBox::warning(this, tr("Cannot Create Preview Files"),
                             tr("A temporary folder for the split preview could not be created."));
        return;
    }

    const auto writeIndexedObj = [](const QString& path,
                                    const makeskin::uv::IndexedSeamMesh& mesh,
                                    QString* writeError) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            if (writeError) *writeError = file.errorString();
            return false;
        }
        QTextStream stream(&file);
        stream.setRealNumberPrecision(17);
        for (const auto& vertex : mesh.vertices)
            stream << "v " << vertex.position.x << " " << vertex.position.y << " "
                   << vertex.position.z << "\n";
        for (const auto& vertex : mesh.vertices)
            stream << "vt " << vertex.atlasUv.x << " " << vertex.atlasUv.y << "\n";
        for (const auto& triangle : mesh.triangles) {
            const auto a = static_cast<qulonglong>(triangle.indices[0]) + 1;
            const auto b = static_cast<qulonglong>(triangle.indices[1]) + 1;
            const auto c = static_cast<qulonglong>(triangle.indices[2]) + 1;
            stream << "f " << a << "/" << a << " "
                   << b << "/" << b << " " << c << "/" << c << "\n";
        }
        if (stream.status() != QTextStream::Ok) {
            if (writeError) *writeError = tr("Failed while writing the temporary OBJ preview.");
            return false;
        }
        return true;
    };

    const QString headObjPath = previewFiles.filePath(QStringLiteral("head-preview.obj"));
    const QString bodyObjPath = previewFiles.filePath(QStringLiteral("body-preview.obj"));
    QString previewError;
    if (!writeIndexedObj(headObjPath, registry.head, &previewError) ||
        !writeIndexedObj(bodyObjPath, registry.body, &previewError)) {
        QMessageBox::warning(this, tr("Cannot Build Split Preview"), previewError);
        return;
    }

    QDialog splitDialog(this);
    splitDialog.setWindowTitle(tr("Head / Body Split — Candidate Diagnostic"));
    splitDialog.resize(1180, 760);
    auto* splitLayout = new QVBoxLayout(&splitDialog);
    auto* previewsLayout = new QHBoxLayout();

    auto* headColumn = new QVBoxLayout();
    auto* headLabel = new QLabel(
        tr("HEAD — %1 triangles").arg(static_cast<qulonglong>(registry.head.triangles.size())),
        &splitDialog);
    auto* headPreview = new Preview3D(&splitDialog);
    headPreview->setMinimumSize(420, 420);
    if (!headPreview->loadObjMesh(headObjPath, &previewError)) {
        QMessageBox::warning(this, tr("Head Preview Failed"), previewError);
        return;
    }
    headColumn->addWidget(headLabel);
    headColumn->addWidget(headPreview, 1);

    auto* bodyColumn = new QVBoxLayout();
    auto* bodyLabel = new QLabel(
        tr("BODY — %1 triangles").arg(static_cast<qulonglong>(registry.body.triangles.size())),
        &splitDialog);
    auto* bodyPreview = new Preview3D(&splitDialog);
    bodyPreview->setMinimumSize(420, 420);
    if (!bodyPreview->loadObjMesh(bodyObjPath, &previewError)) {
        QMessageBox::warning(this, tr("Body Preview Failed"), previewError);
        return;
    }
    bodyColumn->addWidget(bodyLabel);
    bodyColumn->addWidget(bodyPreview, 1);

    previewsLayout->addLayout(headColumn, 1);
    previewsLayout->addLayout(bodyColumn, 1);
    splitLayout->addLayout(previewsLayout, 1);

    const QString auditText = audit.valid
        ? tr("Seam audit: clean for this planar split")
        : tr("Seam audit: warnings found — do not use as a production conversion");
    auto* reportLabel = new QLabel(
        tr("CANDIDATE DIAGNOSTIC ONLY — NOT APPROVED FOR EXPORT\n"
           "Input triangles: %1 | Split source triangles: %2 | Shared seam positions: %3\n"
           "Reassembled triangles: %4 | Boundary edges: %5 | Non-manifold edges: %6\n"
           "Duplicate faces: %7 | Degenerate triangles: %8\n"
           "%9\n"
           "The ordered contour is not yet used for arbitrary clipping. This planar preview does not prove "
           "anatomical correctness, whole-model watertightness, morph stability, or texture-export readiness.")
            .arg(static_cast<qulonglong>(clipped.inputTriangleCount))
            .arg(static_cast<qulonglong>(clipped.splitSourceTriangleCount))
            .arg(static_cast<qulonglong>(registry.sharedVertices.size()))
            .arg(static_cast<qulonglong>(audit.outputTriangles))
            .arg(static_cast<qulonglong>(audit.seamBoundaryEdgeCount))
            .arg(static_cast<qulonglong>(audit.seamNonManifoldEdgeCount))
            .arg(static_cast<qulonglong>(audit.duplicateFaceCount))
            .arg(static_cast<qulonglong>(audit.degenerateTriangleCount))
            .arg(auditText),
        &splitDialog);
    reportLabel->setWordWrap(true);
    splitLayout->addWidget(reportLabel);

    auto* actionRow = new QHBoxLayout();
    auto* exportTexturesButton = new QPushButton(
        tr("Export Diagnostic Head + Body Textures..."), &splitDialog);
    auto* closeButton = new QPushButton(tr("Close"), &splitDialog);
    actionRow->addWidget(exportTexturesButton);
    actionRow->addStretch(1);
    actionRow->addWidget(closeButton);
    splitLayout->addLayout(actionRow);

    connect(exportTexturesButton, &QPushButton::clicked, &splitDialog,
            [this, &clipped, &splitDialog, objPath] {
        const auto answer = QMessageBox::warning(
            &splitDialog, tr("Candidate Texture Export"),
            tr("This seam profile is still CANDIDATE and has not been anatomically approved. "
               "The files are diagnostic outputs only and must not be used as production avatar textures. "
               "Continue with a diagnostic export?"),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes) return;

        const QString atlasPath = QFileDialog::getOpenFileName(
            &splitDialog, tr("Select the source single-atlas skin texture"),
            QFileInfo(objPath).absolutePath(),
            tr("Image files (*.png *.jpg *.jpeg *.tif *.tiff *.bmp)"));
        if (atlasPath.isEmpty()) return;
        QImage sourceImage(atlasPath);
        if (sourceImage.isNull()) {
            QMessageBox::warning(&splitDialog, tr("Cannot Read Skin Atlas"),
                                 tr("The selected source texture could not be decoded."));
            return;
        }
        sourceImage = sourceImage.convertToFormat(QImage::Format_RGBA8888);
        makeskin::uv::RgbaImage sourceAtlas;
        sourceAtlas.allocate(static_cast<std::uint32_t>(sourceImage.width()),
                             static_cast<std::uint32_t>(sourceImage.height()));
        const std::size_t rowBytes = static_cast<std::size_t>(sourceImage.width()) * 4u;
        for (int y = 0; y < sourceImage.height(); ++y) {
            std::memcpy(sourceAtlas.rgba.data() + static_cast<std::size_t>(y) * rowBytes,
                        sourceImage.constScanLine(y), rowBytes);
        }

        makeskin::uv::TwoPartExportConfig exportConfig;
        exportConfig.headWidth = 2048;
        exportConfig.headHeight = 2048;
        exportConfig.bodyWidth = 2048;
        exportConfig.bodyHeight = 2048;
        exportConfig.dilationPixels = 4;
        makeskin::uv::TwoPartExportResult textures;
        std::string conversionError;
        if (!makeskin::uv::HeadBodyAtlasConverter::convertClipped(
                clipped, sourceAtlas, exportConfig, textures, &conversionError)) {
            QMessageBox::warning(&splitDialog, tr("Two-Part Texture Conversion Failed"),
                                 QString::fromStdString(conversionError));
            return;
        }

        const QString defaultHeadPath = QFileInfo(atlasPath).dir().filePath(
            QFileInfo(atlasPath).completeBaseName() + QStringLiteral("_head.png"));
        const QString headPath = QFileDialog::getSaveFileName(
            &splitDialog, tr("Save diagnostic Head texture"), defaultHeadPath,
            tr("PNG image (*.png)"));
        if (headPath.isEmpty()) return;
        const QFileInfo headInfo(headPath);
        const QString bodyPath = headInfo.dir().filePath(
            headInfo.completeBaseName() + QStringLiteral("_body.png"));

        const auto toQImage = [](const makeskin::uv::RgbaImage& image) {
            return QImage(image.rgba.data(), static_cast<int>(image.width),
                          static_cast<int>(image.height),
                          static_cast<int>(image.width * 4u),
                          QImage::Format_RGBA8888).copy();
        };
        const QImage headImage = toQImage(textures.headImage);
        const QImage bodyImage = toQImage(textures.bodyImage);
        if (!headImage.save(headPath, "PNG") || !bodyImage.save(bodyPath, "PNG")) {
            QMessageBox::warning(&splitDialog, tr("Texture Export Failed"),
                tr("Could not write both diagnostic textures. Check the destination folder and permissions.\n"
                   "Head: %1\nBody: %2").arg(headPath, bodyPath));
            return;
        }
        QMessageBox::information(&splitDialog, tr("Diagnostic Textures Exported"),
            tr("Head texture: %1\nBody texture: %2\nResolution: 2048 × 2048 each\n\n"
               "These are Candidate-only diagnostic textures, not approved production assets.")
                .arg(headPath, bodyPath));
    });
    connect(closeButton, &QPushButton::clicked, &splitDialog, &QDialog::accept);

    splitDialog.exec();
    statusBar()->showMessage(tr("Candidate split preview closed. Diagnostic export is available; no production asset was approved."), 8000);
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
    m_morphWeight->setEnabled(false);
    m_chestWeight->setEnabled(false);
    m_backWeight->setEnabled(false);
    m_morphWeight->setValue(50);
    m_chestWeight->setValue(50);
    m_backWeight->setValue(50);
    m_morphTargetLabel->setText(tr("No muscle preset loaded"));
    const QStringList materialSlots = m_preview3D->materialSlotNames();
    const QString slotSummary = materialSlots.isEmpty()
        ? tr("No named OBJ material groups were found.")
        : tr("OBJ material groups: %1").arg(materialSlots.join(", "));
    statusBar()->showMessage(
        tr("3D avatar mesh loaded: %1 | %2").arg(QFileInfo(path).fileName(), slotSummary), 10000);
}

void MainWindow::loadMusclePreset()
{
    if (!m_preview3D->hasMesh()) {
        QMessageBox::information(this, "Load Base Mesh First",
            "Load the matching MakeHuman hm08 base OBJ mesh before loading a muscle preset.");
        return;
    }

    const QString gender = m_muscleGender->currentData().toString();
    QString root = QDir(QCoreApplication::applicationDirPath())
                       .filePath("assets/makehuman/morphs/muscle");
    if (!QDir(root).exists())
        root = QDir::current().filePath("assets/makehuman/morphs/muscle");

    const QString presetDir = QDir(root).filePath(gender + "-young-averageweight");
    const QString lowPath = QDir(presetDir).filePath("minmuscle.target");
    const QString highPath = QDir(presetDir).filePath("maxmuscle.target");
    if (!QFileInfo::exists(lowPath) || !QFileInfo::exists(highPath)) {
        QMessageBox::warning(this, "Muscle Preset Assets Missing",
            "The bundled CC0 MakeHuman muscle target pair was not found:\n" + presetDir);
        return;
    }

    QString error;
    const QString label = gender == "male" ? "Male muscularity" : "Female muscularity";
    const QString chestLow = QDir(root).filePath("regions/chest/decrease.target");
    const QString chestHigh = QDir(root).filePath("regions/chest/increase.target");
    const QString backLow = QDir(root).filePath("regions/back/decrease.target");
    const QString backHigh = QDir(root).filePath("regions/back/increase.target");
    const QStringList requiredTargets = {lowPath, highPath, chestLow, chestHigh, backLow, backHigh};
    for (const QString &targetPath : requiredTargets) {
        if (!QFileInfo::exists(targetPath)) {
            QMessageBox::warning(this, "Muscle Preset Assets Missing",
                "A required MakeHuman target file is missing:\n" + targetPath);
            return;
        }
    }

    if (!m_preview3D->loadMuscleTargetPair(lowPath, highPath, label, &error) ||
        !m_preview3D->loadMorphTargetPair("chest", chestLow, chestHigh, tr("Chest"), &error) ||
        !m_preview3D->loadMorphTargetPair("back", backLow, backHigh, tr("Back / Latissimus"), &error)) {
        QMessageBox::warning(this, "Cannot load muscle preset", error);
        return;
    }

    m_morphWeight->setEnabled(true);
    m_chestWeight->setEnabled(true);
    m_backWeight->setEnabled(true);
    m_morphWeight->setValue(50);
    m_chestWeight->setValue(50);
    m_backWeight->setValue(50);
    m_morphTargetLabel->setText(label + " (50%)");
    statusBar()->showMessage(
        "Muscle preset loaded: each slider uses 0% decrease, 50% neutral, 100% increase. "
        "Chest and back are independent channels; combinations need visual validation.",
        9000);
}

void MainWindow::loadMorphTarget()
{
    if (!m_preview3D->hasMesh()) {
        QMessageBox::information(this, "Load Base Mesh First",
            "Load the exact MakeHuman base OBJ mesh before loading its .target file.");
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this, "Load MakeHuman Morph Target", QString(),
        "MakeHuman Morph Targets (*.target);;All Files (*)");
    if (path.isEmpty()) return;

    QMessageBox::StandardButton answer = QMessageBox::warning(
        this, "Verify Base Mesh Compatibility",
        "A MakeHuman .target stores sparse vertex-index offsets. It is valid only for the exact "
        "base mesh topology and vertex order it was created for. This application checks that "
        "indices fit the loaded OBJ, but cannot prove that the topology/order is identical.\n\n"
        "Continue only if this target belongs to the currently loaded base mesh.",
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer != QMessageBox::Yes) return;

    QString error;
    if (!m_preview3D->loadMorphTarget(path, &error)) {
        QMessageBox::warning(this, "Cannot load morph target", error);
        return;
    }

    m_morphWeight->setValue(0);
    m_morphWeight->setEnabled(true);
    m_morphTargetLabel->setText(QFileInfo(path).completeBaseName() + " (0%)");
    statusBar()->showMessage(
        "Morph target loaded. Adjust Amount to deform the 3D mesh; target topology must match exactly.",
        7000);
}

void MainWindow::loadMakeHumanProxy()
{
    const QString proxyRoot = QDir(QCoreApplication::applicationDirPath())
                                  .filePath("assets/makehuman/packs");
    const QString path = QFileDialog::getOpenFileName(
        this, "Load MakeHuman Proxy", QDir(proxyRoot).exists()
            ? proxyRoot : QCoreApplication::applicationDirPath(),
        "MakeHuman Proxy Topology (*.proxy);;All Files (*)");
    if (path.isEmpty()) return;

    makeskin::MhProxyDocument proxy;
    std::string proxyError;
    if (!proxy.loadFromFile(path.toStdString(), &proxyError)) {
        QMessageBox::warning(this, "Invalid MakeHuman Proxy",
                             QString::fromStdString(proxyError));
        return;
    }

    const QString objPath = QString::fromStdString(
        makeskin::MhProxyDocument::resolveReferencePath(
            path.toStdString(), proxy.objFile(), ".obj"));
    if (!QFileInfo::exists(objPath)) {
        QMessageBox::warning(this, "Proxy Mesh Not Found",
            "The OBJ referenced by this proxy was not found:\n" + objPath);
        return;
    }

    QString error;
    if (!m_preview3D->loadObjMesh(objPath, &error)) {
        QMessageBox::warning(this, "Cannot load proxy mesh", error);
        return;
    }
    refreshMaterialSlotSelectors();
    updatePreviewMaterialTextures();

    m_morphWeight->setEnabled(false);
    m_morphWeight->setValue(50);
    m_morphTargetLabel->setText(tr("No muscle preset loaded"));

    makeskin::MhMatDocument material;
    bool hasMaterial = false;
    QString materialPath;
    if (!proxy.materialFile().empty()) {
        materialPath = QString::fromStdString(
            makeskin::MhProxyDocument::resolveReferencePath(
                path.toStdString(), proxy.materialFile(), ".mhmat"));
        std::string parseError;
        hasMaterial = QFileInfo::exists(materialPath) &&
            material.loadFromFile(materialPath.toStdString(), &parseError);
    }

    const auto profile = makeskin::AvatarMaterialProfile::fromMakeHuman(
        proxy.name(), proxy.baseMesh(), hasMaterial ? &material : nullptr,
        [&]() {
            std::vector<std::string> names;
            for (const auto& name : m_preview3D->materialSlotNames())
                names.push_back(name.toStdString());
            return names;
        }());

    QString report = "Proxy: " + QFileInfo(path).fileName() +
                     "\nMesh: " + QFileInfo(objPath).fileName() +
                     "\nDetected material role: " +
                     QString::fromLatin1(makeskin::AvatarMaterialProfile::roleName(profile.detectedRole));
    if (!proxy.baseMesh().empty())
        report += "\nDeclared basemesh: " + QString::fromStdString(proxy.baseMesh());

    if (!proxy.materialFile().empty()) {
        if (hasMaterial) {
            const auto diffuse = material.value("diffuseTexture");
            if (!diffuse.empty()) {
                const QString texturePath = QString::fromStdString(
                    makeskin::MhMatDocument::resolveTexturePath(
                        materialPath.toStdString(), diffuse));
                if (QFileInfo::exists(texturePath) && m_uvEditor->setBaseTexture(texturePath))
                    report += "\nSkin texture loaded: " + QFileInfo(texturePath).fileName();
                else
                    report += "\nMaterial texture could not be loaded: " + texturePath;
            }
        } else {
            report += "\nMaterial file missing or unreadable: " + materialPath;
        }
    } else {
        report += "\nNo material entry; choose a skin separately from MakeHuman Assets.";
    }

    // Only apply unambiguous role-name matches. Generic slots remain manual.
    QString suggestedHead;
    QString suggestedBody;
    for (const auto& suggestion : profile.suggestions) {
        if (suggestion.confidence < 80) continue;
        if (suggestion.role == makeskin::AvatarMaterialRole::Head && suggestedHead.isEmpty())
            suggestedHead = QString::fromStdString(suggestion.slotName);
        if (suggestion.role == makeskin::AvatarMaterialRole::Body && suggestedBody.isEmpty())
            suggestedBody = QString::fromStdString(suggestion.slotName);
    }
    if (!suggestedHead.isEmpty() && suggestedHead != suggestedBody) {
        const int index = m_headMaterialSlot->findData(suggestedHead);
        if (index > 0) {
            m_headMaterialSlot->setCurrentIndex(index);
            QSettings().setValue("textureLayout/material/head", suggestedHead);
            report += "\nSuggested Head slot: " + suggestedHead + " (high-confidence name match)";
        }
    }
    if (!suggestedBody.isEmpty() && suggestedBody != suggestedHead) {
        const int index = m_bodyMaterialSlot->findData(suggestedBody);
        if (index > 0) {
            m_bodyMaterialSlot->setCurrentIndex(index);
            QSettings().setValue("textureLayout/material/body", suggestedBody);
            report += "\nSuggested Body slot: " + suggestedBody + " (high-confidence name match)";
        }
    }
    if (profile.suggestions.empty())
        report += "\nNo reliable Head/Body slot names found; manual mapping is required.";


    if (proxy.hasFittingData())
        report += "\nProxy fitting metadata detected (not applied to this static preview).";
    QMessageBox::information(this, "MakeHuman Proxy Loaded", report +
        "\n\nNote: this loads the proxy's static OBJ for visual preview. "
        "It does not yet apply MakeHuman's vertex-fitting weights or rigging.");
    statusBar()->showMessage("MakeHuman proxy preview loaded: " + QFileInfo(path).fileName(), 6000);
}

void MainWindow::switchTextureTarget()
{
    const QString target = m_textureTarget->currentData().toString();
    if (target == "head") {
        m_uvEditor = m_headEditor;
        m_uvEditorStack->setCurrentWidget(m_headEditor);
    } else if (target == "body") {
        m_uvEditor = m_bodyEditor;
        m_uvEditorStack->setCurrentWidget(m_bodyEditor);
    } else {
        m_uvEditor = m_atlasEditor;
        m_uvEditorStack->setCurrentWidget(m_atlasEditor);
    }
    if (m_uvGuideVisibleCheck) {
        const QSignalBlocker guideBlocker(m_uvGuideVisibleCheck);
        m_uvGuideVisibleCheck->setChecked(m_uvEditor->uvGuideVisible());
    }
    QSettings().setValue("textureLayout/target", target);
    const int savedWidth = QSettings().value(
        "textureLayout/resolution/" + target + "/width",
        m_uvEditor->baseTextureSize().isEmpty() ? 2048 : m_uvEditor->baseTextureSize().width()
    ).toInt();
    if (m_targetExportWidth) {
        const QSignalBlocker resolutionBlocker(m_targetExportWidth);
        m_targetExportWidth->setValue(qBound(16, savedWidth, 8192));
    }
    refreshLayerList();
    updateLayerControls(m_uvEditor->hasSelectedPhotoLayer(),
                        m_uvEditor->selectedLayerScalePercent(),
                        m_uvEditor->selectedLayerRotation(),
                        m_uvEditor->selectedLayerOpacityPercent());
    updatePreviewMaterialTextures();
    statusBar()->showMessage(tr("Editing texture target: %1").arg(m_textureTarget->currentText()), 4000);
}

void MainWindow::refreshMaterialSlotSelectors()
{
    const QStringList discovered = m_preview3D->materialSlotNames();
    const QString savedHead = QSettings().value("textureLayout/material/head").toString();
    const QString savedBody = QSettings().value("textureLayout/material/body").toString();
    const QSignalBlocker headBlocker(m_headMaterialSlot);
    const QSignalBlocker bodyBlocker(m_bodyMaterialSlot);
    m_headMaterialSlot->clear();
    m_bodyMaterialSlot->clear();
    m_headMaterialSlot->addItem(tr("Not assigned"), QString());
    m_bodyMaterialSlot->addItem(tr("Not assigned"), QString());
    for (const QString &name : discovered) {
        m_headMaterialSlot->addItem(name, name);
        m_bodyMaterialSlot->addItem(name, name);
    }
    const int headIndex = m_headMaterialSlot->findData(savedHead);
    const int bodyIndex = m_bodyMaterialSlot->findData(savedBody);
    m_headMaterialSlot->setCurrentIndex(headIndex >= 0 ? headIndex : 0);
    m_bodyMaterialSlot->setCurrentIndex(bodyIndex >= 0 ? bodyIndex : 0);
    const bool split = m_textureLayoutMode->currentData().toString() == "split";
    m_headMaterialSlot->setEnabled(split);
    m_bodyMaterialSlot->setEnabled(split);
}

void MainWindow::updatePreviewMaterialTextures()
{
    const bool split = m_textureLayoutMode->currentData().toString() == "split";
    m_headMaterialSlot->setEnabled(split);
    m_bodyMaterialSlot->setEnabled(split);
    m_preview3D->setImportedMaterialTexturesEnabled(split);
    if (!split) {
        m_preview3D->setMaterialPreviewImages({});
        m_preview3D->setPreviewImage(m_uvEditor->compositeImage());
        return;
    }

    QHash<QString, QImage> images;
    const QString headSlot = m_headMaterialSlot->currentData().toString();
    const QString bodySlot = m_bodyMaterialSlot->currentData().toString();
    if (!headSlot.isEmpty() && !m_headEditor->compositeImage().isNull())
        images.insert(headSlot, m_headEditor->compositeImage());
    if (!bodySlot.isEmpty() && bodySlot != headSlot &&
        !m_bodyEditor->compositeImage().isNull())
        images.insert(bodySlot, m_bodyEditor->compositeImage());

    m_preview3D->setPreviewImage(QImage());
    m_preview3D->setMaterialPreviewImages(images);
    if (!headSlot.isEmpty() && headSlot == bodySlot)
        statusBar()->showMessage(tr("Head and Body must use different material slots."), 6000);
}


void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue("workspace/windowState", saveState());
    settings.setValue("workspace/windowGeometry", saveGeometry());
    QMainWindow::closeEvent(event);
}
