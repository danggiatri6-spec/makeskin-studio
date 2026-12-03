#include "MainWindow.h"
#include "autofit/AvatarAutoFitDialog.h"
#include "material/MhMatDocument.h"
#include "material/MhProxyDocument.h"
#include "ui/FusionPanel.h"
#include "ui/AssetLibraryDock.h"
#include "ui/FaceMorphDock.h"
#include "ui/Preview3D.h"
#include "ui/SkinAssetBrowserDialog.h"
#include "ui/UVEditor.h"
#include "uv/UVGuideGenerator.h"
#include "headtexture/FacePatchComposer.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QSettings>
#include <QCoreApplication>
#include <QDir>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QPushButton>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QComboBox>
#include <QToolButton>
#include <QToolBar>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QInputDialog>
#include <QRegularExpression>
#include <QSplitter>
#include <QStackedWidget>
#include <QSpinBox>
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
    auto *uvPane = new QWidget(splitter);
    auto *uvLayout = new QVBoxLayout(uvPane);
    uvLayout->setContentsMargins(0, 0, 0, 0);
    auto *textureLayoutBar = new QWidget(uvPane);
    auto *textureLayoutBarLayout = new QHBoxLayout(textureLayoutBar);
    textureLayoutBarLayout->setContentsMargins(4, 2, 4, 2);
    textureLayoutBarLayout->addWidget(new QLabel(tr("Texture Layout"), textureLayoutBar));
    m_textureLayoutMode = new QComboBox(textureLayoutBar);
    m_textureLayoutMode->addItem(tr("Single Atlas"), "single");
    m_textureLayoutMode->addItem(tr("Head + Body"), "split");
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
    uvLayout->addWidget(textureLayoutBar);
    m_uvEditorStack = new QStackedWidget(uvPane);
    m_atlasEditor = new UVEditor(m_uvEditorStack);
    m_headEditor = new UVEditor(m_uvEditorStack);
    m_bodyEditor = new UVEditor(m_uvEditorStack);
    m_uvEditorStack->addWidget(m_atlasEditor);
    m_uvEditorStack->addWidget(m_headEditor);
    m_uvEditorStack->addWidget(m_bodyEditor);
    m_uvEditor = m_atlasEditor;
    uvLayout->addWidget(m_uvEditorStack, 1);
    auto *featurePanel = new QGroupBox(tr("Per-Feature UV Mapping"), uvPane);
    auto *featureGrid = new QGridLayout(featurePanel);
    m_featureSelector = new QComboBox(featurePanel);
    m_featureSelector->addItem(tr("Left Eye"), "left-eye");
    m_featureSelector->addItem(tr("Right Eye"), "right-eye");
    m_featureSelector->addItem(tr("Nose"), "nose");
    m_featureSelector->addItem(tr("Mouth"), "mouth");
    featureGrid->addWidget(new QLabel(tr("Feature"), featurePanel), 0, 0);
    featureGrid->addWidget(m_featureSelector, 0, 1, 1, 3);
    for (int i = 0; i < 4; ++i) {
        m_featureSourceRect[i] = new QDoubleSpinBox(featurePanel);
        m_featureSourceRect[i]->setRange(0.0, 1.0);
        m_featureSourceRect[i]->setDecimals(4);
        m_featureSourceRect[i]->setSingleStep(0.01);
        const QString axisNames[] = {tr("X"), tr("Y"), tr("W"), tr("H")};
        m_featureSourceRect[i]->setPrefix(axisNames[i] + " ");
        m_featureSourceRect[i]->setToolTip(tr("Normalized source photo crop: %1").arg(axisNames[i]));
        m_featureTargetRect[i] = new QDoubleSpinBox(featurePanel);
        m_featureTargetRect[i]->setRange(0.0, 1.0);
        m_featureTargetRect[i]->setDecimals(4);
        m_featureTargetRect[i]->setSingleStep(0.01);
        m_featureTargetRect[i]->setPrefix(axisNames[i] + " ");
        m_featureTargetRect[i]->setToolTip(tr("Normalized destination UV region: %1").arg(axisNames[i]));
    }
    featureGrid->addWidget(new QLabel(tr("Photo crop (normalized)"), featurePanel), 1, 0);
    for (int i = 0; i < 4; ++i) featureGrid->addWidget(m_featureSourceRect[i], 1, i + 1);
    featureGrid->addWidget(new QLabel(tr("UV region (normalized)"), featurePanel), 2, 0);
    for (int i = 0; i < 4; ++i) featureGrid->addWidget(m_featureTargetRect[i], 2, i + 1);
    m_featureScaleX = new QDoubleSpinBox(featurePanel);
    m_featureScaleY = new QDoubleSpinBox(featurePanel);
    for (auto *scale : {m_featureScaleX, m_featureScaleY}) {
        scale->setRange(0.1, 5.0); scale->setDecimals(3); scale->setSingleStep(0.05);
        scale->setValue(1.0);
    }
    m_featureOffsetX = new QDoubleSpinBox(featurePanel);
    m_featureOffsetY = new QDoubleSpinBox(featurePanel);
    for (auto *offset : {m_featureOffsetX, m_featureOffsetY}) {
        offset->setRange(-1.0, 1.0); offset->setDecimals(4); offset->setSingleStep(0.005);
    }
    m_featureFeather = new QDoubleSpinBox(featurePanel);
    m_featureFeather->setRange(0.0, 0.5); m_featureFeather->setDecimals(3);
    m_featureFeather->setSingleStep(0.01); m_featureFeather->setValue(0.08);
    m_featureColorMatch = new QDoubleSpinBox(featurePanel);
    m_featureColorMatch->setRange(0.0, 1.0);
    m_featureColorMatch->setDecimals(2);
    m_featureColorMatch->setSingleStep(0.05);
    m_featureColorMatch->setValue(0.65);
    m_featureColorMatch->setToolTip(tr("Adjust skin color only near the patch boundary; 0 disables matching."));
    m_featureRotation = new QDoubleSpinBox(featurePanel);
    m_featureRotation->setRange(-30.0, 30.0);
    m_featureRotation->setDecimals(1);
    m_featureRotation->setSingleStep(0.5);
    m_featureRotation->setSuffix(tr("°"));
    m_featureRotation->setValue(0.0);
    m_featureRotation->setToolTip(tr("Correct small camera roll in the selected frontal photo crop."));
    m_featureSymmetry = new QComboBox(featurePanel);
    m_featureSymmetry->addItem(tr("Linked mirror"), "linked-mirror");
    m_featureSymmetry->addItem(tr("Independent"), "independent");
    featureGrid->addWidget(new QLabel(tr("Scale X"), featurePanel), 3, 0);
    featureGrid->addWidget(m_featureScaleX, 3, 1);
    featureGrid->addWidget(new QLabel(tr("Scale Y"), featurePanel), 3, 2);
    featureGrid->addWidget(m_featureScaleY, 3, 3);
    featureGrid->addWidget(new QLabel(tr("Offset X"), featurePanel), 4, 0);
    featureGrid->addWidget(m_featureOffsetX, 4, 1);
    featureGrid->addWidget(new QLabel(tr("Offset Y"), featurePanel), 4, 2);
    featureGrid->addWidget(m_featureOffsetY, 4, 3);
    featureGrid->addWidget(new QLabel(tr("Feather fraction"), featurePanel), 5, 0);
    featureGrid->addWidget(m_featureFeather, 5, 1);
    featureGrid->addWidget(new QLabel(tr("Symmetry policy"), featurePanel), 5, 2);
    featureGrid->addWidget(m_featureSymmetry, 5, 3);
    featureGrid->addWidget(new QLabel(tr("Boundary color match"), featurePanel), 6, 0);
    featureGrid->addWidget(m_featureColorMatch, 6, 1);
    featureGrid->addWidget(new QLabel(tr("Photo roll correction"), featurePanel), 6, 2);
    featureGrid->addWidget(m_featureRotation, 6, 3);
    auto *applyFeature = new QPushButton(tr("Apply Feature to 3D Preview"), featurePanel);
    auto *saveFeatureProfile = new QPushButton(tr("Save Mapping..."), featurePanel);
    auto *loadFeatureProfile = new QPushButton(tr("Load Mapping..."), featurePanel);
    auto *clearFeaturePatches = new QPushButton(tr("Restore Base Template"), featurePanel);
    auto *undoFeaturePatch = new QPushButton(tr("Undo Last Patch"), featurePanel);
    auto *pickUVRegion = new QPushButton(tr("Draw UV Region"), featurePanel);
    auto *pickPhotoCrop = new QPushButton(tr("Draw Photo Crop"), featurePanel);
    featureGrid->addWidget(applyFeature, 7, 0, 1, 2);
    featureGrid->addWidget(saveFeatureProfile, 7, 2);
    featureGrid->addWidget(loadFeatureProfile, 7, 3);
    featureGrid->addWidget(clearFeaturePatches, 8, 0, 1, 2);
    featureGrid->addWidget(pickUVRegion, 8, 2);
    featureGrid->addWidget(pickPhotoCrop, 8, 3);
    featureGrid->addWidget(undoFeaturePatch, 9, 0, 1, 2);
    m_featureStatus = new QLabel(tr("Load a base texture, select a photo layer, then draw the source crop and destination UV region. Apply to update the 3D preview."), featurePanel);
    m_featureStatus->setWordWrap(true);
    featureGrid->addWidget(m_featureStatus, 10, 0, 1, 4);
    uvLayout->addWidget(featurePanel);
    connect(m_featureSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { refreshUVFeatureMappingControls(); });
    connect(applyFeature, &QPushButton::clicked, this, &MainWindow::applyUVFeatureMapping);
    connect(saveFeatureProfile, &QPushButton::clicked, this, &MainWindow::saveUVFeatureMappingProfile);
    connect(loadFeatureProfile, &QPushButton::clicked, this, &MainWindow::loadUVFeatureMappingProfile);
    connect(pickUVRegion, &QPushButton::clicked, this, [this] {
        if (!m_uvEditor->beginFeatureRegionSelection())
            m_featureStatus->setText(tr("Load a base texture before drawing a UV region."));
        else
            m_featureStatus->setText(tr("Drag on the 2D UV texture to mark the destination region."));
    });
    connect(pickPhotoCrop, &QPushButton::clicked, this, [this] {
        if (!m_uvEditor->beginPhotoCropSelection())
            m_featureStatus->setText(tr("Select a photo layer before drawing its source crop."));
        else
            m_featureStatus->setText(tr("Drag over the selected photo layer to mark the source crop."));
    });
    connect(clearFeaturePatches, &QPushButton::clicked, this, [this] {
        m_uvEditor->clearFeatureComposite();
        m_uvEditor->clearFeatureOverlay();
        m_featureStatus->setText(tr("Base template restored. The editable photo layers remain unchanged."));
    });
    connect(undoFeaturePatch, &QPushButton::clicked, this, [this] {
        if (m_uvEditor->undoFeatureComposite()) {
            m_uvEditor->clearFeatureOverlay();
            m_featureStatus->setText(tr("Last applied patch undone."));
        } else {
            m_featureStatus->setText(tr("There is no applied patch to undo."));
        }
    });
    refreshUVFeatureMappingControls();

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
    auto *layerPanel = new QWidget(uvPane);
    auto *layerPanelLayout = new QVBoxLayout(layerPanel);
    layerPanelLayout->setContentsMargins(4, 4, 4, 4);
    layerPanelLayout->setSpacing(3);
    layerPanelLayout->addWidget(new QLabel(tr("Layers (check to show/hide)"), layerPanel));
    m_layerList = new QListWidget(layerPanel);
    m_layerList->setMaximumHeight(125);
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
    uvLayout->addWidget(layerPanel);
    m_preview3D = new Preview3D(splitter);
    splitter->addWidget(uvPane);
    splitter->addWidget(m_preview3D);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({720, 720});

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);
    layout->addWidget(splitter, 1);

    auto *shapeControls = new QWidget(central);
    auto *shapeLayout = new QHBoxLayout(shapeControls);
    shapeLayout->setContentsMargins(6, 2, 6, 2);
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
    layout->addWidget(shapeControls);

    auto *regionalControls = new QWidget(central);
    auto *regionalLayout = new QHBoxLayout(regionalControls);
    regionalLayout->setContentsMargins(6, 0, 6, 2);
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
    layout->addWidget(regionalControls);

    auto *layerControls = new QWidget(central);
    auto *layerLayout = new QHBoxLayout(layerControls);
    layerLayout->setContentsMargins(6, 2, 6, 2);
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
    layout->addWidget(layerControls);

    m_fusionPanel = new FusionPanel(central);
    layout->addWidget(m_fusionPanel);
    setCentralWidget(central);

    QString assetRoot = QDir(QCoreApplication::applicationDirPath())
                            .filePath("assets/makehuman");
    if (!QDir(assetRoot).exists())
        assetRoot = QDir::current().filePath("assets/makehuman");
    m_assetLibrary = new AssetLibraryDock(assetRoot, this);
    addDockWidget(Qt::LeftDockWidgetArea, m_assetLibrary);
    m_faceMorphDock = new FaceMorphDock(m_preview3D, assetRoot, this);
    addDockWidget(Qt::RightDockWidgetArea, m_faceMorphDock);
    connect(m_assetLibrary, &AssetLibraryDock::assetActivated,
            this, &MainWindow::activateLibraryAsset);

    createMenus();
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
            if (editor == m_uvEditor) m_preview3D->setPreviewImage(image);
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
        connect(editor, &UVEditor::photoCropSelected, this, [this, editor](const QRectF &rect) {
            if (editor != m_uvEditor) return;
            const double values[] = {rect.x(), rect.y(), rect.width(), rect.height()};
            for (int i = 0; i < 4; ++i) m_featureSourceRect[i]->setValue(values[i]);
            m_featureStatus->setText(tr("Photo crop selected. Adjust the crop or draw the UV destination region."));
        });
        connect(editor, &UVEditor::featureRegionSelected, this, [this, editor](const QRectF &rect) {
            if (editor != m_uvEditor) return;
            const double values[] = {rect.x(), rect.y(), rect.width(), rect.height()};
            for (int i = 0; i < 4; ++i) m_featureTargetRect[i]->setValue(values[i]);
            m_featureStatus->setText(tr("UV destination selected. Adjust independent X/Y scale and offset, then Apply."));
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
        const int mode = qBound(0, QSettings().value("textureLayout/mode", 0).toInt(), 1);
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


void MainWindow::activateLibraryAsset(const QString &path, const QString &kind)
{
    if (kind == "skin_material") {
        makeskin::MhMatDocument material;
        std::string error;
        if (!material.loadFromFile(path.toStdString(), &error)) {
            QMessageBox::warning(this, tr("Cannot read material"), QString::fromStdString(error));
            return;
        }
        const auto diffuse = material.value("diffuseTexture");
        if (diffuse.empty()) {
            QMessageBox::information(this, tr("Skin material"), tr("This material has no diffuse texture."));
            return;
        }
        const QString texturePath = QString::fromStdString(
            makeskin::MhMatDocument::resolveTexturePath(path.toStdString(), diffuse));
        if (!QFileInfo::exists(texturePath) || !m_uvEditor->setBaseTexture(texturePath)) {
            QMessageBox::warning(this, tr("Cannot load skin"),
                                 tr("The material's diffuse texture could not be loaded: %1").arg(texturePath));
            return;
        }
        statusBar()->showMessage(
            tr("Skin texture loaded. UV compatibility is not verified: %1").arg(QFileInfo(path).fileName()), 7000);
        return;
    }

    if (kind == "skin_texture") {
        if (!m_uvEditor->setBaseTexture(path)) {
            QMessageBox::warning(this, tr("Cannot load skin"), tr("The selected image could not be loaded."));
            return;
        }
        statusBar()->showMessage(
            tr("Skin texture loaded. UV compatibility is not verified: %1").arg(QFileInfo(path).fileName()), 7000);
        return;
    }

    if (kind == "model") {
        QString error;
        if (!m_preview3D->loadObjMesh(path, &error)) {
            QMessageBox::warning(this, tr("Cannot load 3D mesh"), error);
            return;
        }
        m_faceMorphDock->setMeshLoaded(true);
        m_morphWeight->setEnabled(false);
        m_chestWeight->setEnabled(false);
        m_backWeight->setEnabled(false);
        m_morphWeight->setValue(50);
        m_chestWeight->setValue(50);
        m_backWeight->setValue(50);
        m_morphTargetLabel->setText(tr("No muscle preset loaded"));
        statusBar()->showMessage(tr("3D model loaded: %1").arg(QFileInfo(path).fileName()), 6000);
        return;
    }

    if (kind == "muscle_target" || kind == "morph_target") {
        if (!m_preview3D->hasMesh()) {
            QMessageBox::information(this, tr("Load Base Mesh First"),
                tr("Load the exact matching MakeHuman base OBJ before loading a morph target."));
            return;
        }
        const auto answer = QMessageBox::warning(
            this, tr("Verify Base Mesh Compatibility"),
            tr("Morph targets depend on the exact base mesh topology and vertex order. "
               "The application cannot prove this file matches the loaded model. Continue only if you have verified the pair."),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes)
            return;
        QString error;
        if (!m_preview3D->loadMorphTarget(path, &error)) {
            QMessageBox::warning(this, tr("Cannot load morph target"), error);
            return;
        }
        m_morphWeight->setValue(0);
        m_morphWeight->setEnabled(true);
        m_morphTargetLabel->setText(QFileInfo(path).completeBaseName() + " (0%)");
        statusBar()->showMessage(tr("Morph target loaded: %1").arg(QFileInfo(path).fileName()), 6000);
        return;
    }

    if (kind == "proxy") {
        QMessageBox::information(this, tr("MakeHuman Proxy"),
            tr("This proxy or clothing definition is indexed in the library. Automatic proxy fitting and assembly are not implemented yet.\n\n%1")
                .arg(path));
        return;
    }

    statusBar()->showMessage(
        tr("Resource indexed but not directly applicable as a base skin: %1").arg(QFileInfo(path).fileName()), 5000);
}

void MainWindow::createMenus()
{
    // File operations stay together; editing and workspace navigation are separate.
    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    auto *openBase = fileMenu->addAction(tr("Open Base Texture..."));
    connect(openBase, &QAction::triggered, this, &MainWindow::openBaseTexture);
    auto *addPhoto = fileMenu->addAction(tr("Add Photo Layer..."));
    connect(addPhoto, &QAction::triggered, this, &MainWindow::addPhotoLayer);
    fileMenu->addSeparator();
    auto *openMaterial = fileMenu->addAction(tr("Open MHMAT Material..."));
    connect(openMaterial, &QAction::triggered, this, &MainWindow::openMaterialFile);
    auto *exportSkin = fileMenu->addAction(tr("Export Skin Texture Only..."));
    connect(exportSkin, &QAction::triggered, this, &MainWindow::exportSkinTexture);
    auto *exportMaterial = fileMenu->addAction(tr("Export Combined Skin + MHMAT..."));
    connect(exportMaterial, &QAction::triggered, this, &MainWindow::exportMaterialFile);
    fileMenu->addSeparator();
    auto *quit = fileMenu->addAction(tr("Exit"));
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto *editMenu = menuBar()->addMenu(tr("&Edit"));
    auto *resetLayer = editMenu->addAction(tr("Reset Selected Photo Layer"));
    resetLayer->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    connect(resetLayer, &QAction::triggered, m_uvEditor, &UVEditor::resetSelectedPhotoLayer);

    auto *viewMenu = menuBar()->addMenu(tr("&View"));
    if (m_assetLibrary)
        viewMenu->addAction(m_assetLibrary->toggleViewAction());
    if (m_faceMorphDock)
        viewMenu->addAction(m_faceMorphDock->toggleViewAction());
    auto *statusAction = viewMenu->addAction(tr("Show Status Bar"));
    statusAction->setCheckable(true);
    statusAction->setChecked(true);
    connect(statusAction, &QAction::toggled, statusBar(), &QStatusBar::setVisible);

    auto *avatarMenu = menuBar()->addMenu(tr("&Avatar"));
    auto *autoFit = avatarMenu->addAction(tr("Offline Avatar Auto-Fit..."));
    connect(autoFit, &QAction::triggered, this, [this] {
        AvatarAutoFitDialog dialog(this);
        dialog.exec();
    });
    avatarMenu->addSeparator();
    auto *loadMesh = avatarMenu->addAction(tr("Load MakeHuman OBJ into 3D Preview..."));
    connect(loadMesh, &QAction::triggered, this, &MainWindow::loadAvatarMesh);
    auto *loadProxy = avatarMenu->addAction(tr("Load MakeHuman Proxy Model + Skin..."));
    connect(loadProxy, &QAction::triggered, this, &MainWindow::loadMakeHumanProxy);
    auto *loadTarget = avatarMenu->addAction(tr("Load MakeHuman Morph Target (.target)..."));
    connect(loadTarget, &QAction::triggered, this, &MainWindow::loadMorphTarget);
    auto *inspectMesh = avatarMenu->addAction(tr("Inspect MakeHuman Base Mesh..."));
    connect(inspectMesh, &QAction::triggered, this, &MainWindow::inspectMakeHumanBaseMesh);
    avatarMenu->addSeparator();
    auto *loadMuscles = avatarMenu->addAction(tr("Load Muscle Preset..."));
    connect(loadMuscles, &QAction::triggered, this, &MainWindow::loadMusclePreset);
    auto *browseFaceTargets = avatarMenu->addAction(tr("Browse Face Morph Targets"));
    connect(browseFaceTargets, &QAction::triggered, this, [this] {
        if (m_assetLibrary) {
            m_assetLibrary->show();
            m_assetLibrary->raise();
        }
        statusBar()->showMessage(
            tr("Choose a face morph target in the resource library. A matching base mesh is required."), 6000);
    });

    auto *skinMenu = menuBar()->addMenu(tr("&Skin"));
    auto *loadSkin = skinMenu->addAction(tr("Load MakeHuman Skin..."));
    connect(loadSkin, &QAction::triggered, this, &MainWindow::openMakeHumanSkin);
    auto *browseSkins = skinMenu->addAction(tr("Browse Installed Skin Library..."));
    connect(browseSkins, &QAction::triggered, this, &MainWindow::browseMakeHumanSkins);

    auto *resourcesMenu = menuBar()->addMenu(tr("&Resources"));
    auto *assetFolder = resourcesMenu->addAction(tr("Open MakeHuman Asset Folder..."));
    connect(assetFolder, &QAction::triggered, this, [this] {
        QString root = QDir(QCoreApplication::applicationDirPath()).filePath("assets/makehuman");
        if (!QDir(root).exists())
            root = QDir::current().filePath("assets/makehuman");
        if (!QDir(root).exists()) {
            QMessageBox::information(this, tr("MakeHuman Assets Not Installed"),
                tr("Run tools/Download-MakeHumanAssets.ps1 from the source repository before packaging to populate this folder."));
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(root));
    });

    auto *settingsMenu = menuBar()->addMenu(tr("&Settings"));
    auto *languageMenu = settingsMenu->addMenu(tr("&Language"));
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
            "Load OBJ avatar meshes, preview morph targets, and edit UV skin layers. "
            "Face morph target discovery is available; multi-target face blending is still in development.");
    });

    auto *quickAccess = addToolBar(tr("Quick Access"));
    quickAccess->setMovable(false);
    quickAccess->addAction(openBase);
    quickAccess->addAction(addPhoto);
    quickAccess->addSeparator();
    quickAccess->addAction(resetLayer);
    quickAccess->addAction(exportSkin);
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
                summary += "\n\
Base Color texture loaded into the UV editor.";
            } else {
                summary += "\n\
Base Color texture exists but could not be decoded.";
            }
        } else {
            summary += "\n\
Base Color texture file was not found: " + texturePath;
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
    m_faceMorphDock->setMeshLoaded(true);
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
            "The bundled CC0 MakeHuman muscle target pair was not found:\
" + presetDir);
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
                "A required MakeHuman target file is missing:\
" + targetPath);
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
            "The OBJ referenced by this proxy was not found:\
" + objPath);
        return;
    }

    QString error;
    if (!m_preview3D->loadObjMesh(objPath, &error)) {
        QMessageBox::warning(this, "Cannot load proxy mesh", error);
        return;
    }

    m_faceMorphDock->setMeshLoaded(true);
    m_morphWeight->setEnabled(false);
    m_morphWeight->setValue(50);
    m_morphTargetLabel->setText(tr("No muscle preset loaded"));

    QString report = "Proxy: " + QFileInfo(path).fileName() +
                     "\nMesh: " + QFileInfo(objPath).fileName();
    if (!proxy.baseMesh().empty())
        report += "\nDeclared basemesh: " + QString::fromStdString(proxy.baseMesh());

    if (!proxy.materialFile().empty()) {
        const QString materialPath = QString::fromStdString(
            makeskin::MhProxyDocument::resolveReferencePath(
                path.toStdString(), proxy.materialFile(), ".mhmat"));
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

    if (proxy.hasFittingData())
        report += "\nProxy fitting metadata detected (not applied to this static preview).";
    QMessageBox::information(this, "MakeHuman Proxy Loaded", report +
        "\n\
Note: this loads the proxy's static OBJ for visual preview. "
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
    m_preview3D->setPreviewImage(m_uvEditor->compositeImage());
    statusBar()->showMessage(tr("Editing texture target: %1").arg(m_textureTarget->currentText()), 4000);
}


void MainWindow::refreshUVFeatureMappingControls()
{
    if (!m_featureSelector) return;
    const QString id = m_featureSelector->currentData().toString();
    if (!m_uvFeatureProfile.contains(id)) {
        for (auto *field : m_featureSourceRect) field->setValue(0.0);
        for (auto *field : m_featureTargetRect) field->setValue(0.0);
        m_featureScaleX->setValue(1.0);
        m_featureScaleY->setValue(1.0);
        m_featureOffsetX->setValue(0.0);
        m_featureOffsetY->setValue(0.0);
        m_featureFeather->setValue(0.08);
        m_featureColorMatch->setValue(0.65);
        m_featureRotation->setValue(0.0);
        m_featureSymmetry->setCurrentIndex(0);
        m_featureStatus->setText(tr("No mapping saved for this feature. Enter photo crop and UV region coordinates in normalized 0–1 units."));
        return;
    }
    const auto m = m_uvFeatureProfile.mapping(id);
    const double source[] = {m.photoSourceRect.x(), m.photoSourceRect.y(),
                             m.photoSourceRect.width(), m.photoSourceRect.height()};
    const double target[] = {m.uvAnchorRect.x(), m.uvAnchorRect.y(),
                             m.uvAnchorRect.width(), m.uvAnchorRect.height()};
    for (int i = 0; i < 4; ++i) {
        m_featureSourceRect[i]->setValue(source[i]);
        m_featureTargetRect[i]->setValue(target[i]);
    }
    m_featureScaleX->setValue(m.scaleX);
    m_featureScaleY->setValue(m.scaleY);
    m_featureOffsetX->setValue(m.offsetX);
    m_featureOffsetY->setValue(m.offsetY);
    m_featureFeather->setValue(m.featherFraction);
    m_featureSymmetry->setCurrentIndex(m_featureSymmetry->findData(
        m.symmetry == makeskin::uv::FeatureSymmetryMode::LinkedMirror ? "linked-mirror" : "independent"));
    m_featureStatus->setText(tr("Mapping loaded. Apply to update the UV overlay and 3D texture preview."));
}

void MainWindow::applyUVFeatureMapping()
{
    if (!m_preview3D->hasMesh()) {
        m_featureStatus->setText(tr("Load the matching avatar OBJ before applying a feature mapping."));
        return;
    }
    const QImage base = m_uvEditor->featureMappingBaseImage();
    const QImage photo = m_uvEditor->selectedPhotoLayerImage();
    if (base.isNull() || photo.isNull()) {
        m_featureStatus->setText(tr("Load a base texture and select a photo layer first."));
        return;
    }
    const QRectF source(m_featureSourceRect[0]->value(), m_featureSourceRect[1]->value(),
                        m_featureSourceRect[2]->value(), m_featureSourceRect[3]->value());
    const QRectF anchor(m_featureTargetRect[0]->value(), m_featureTargetRect[1]->value(),
                        m_featureTargetRect[2]->value(), m_featureTargetRect[3]->value());
    makeskin::uv::UVFeatureMapping mapping;
    mapping.featureId = m_featureSelector->currentData().toString();
    mapping.photoSourceRect = source;
    mapping.uvAnchorRect = anchor;
    mapping.scaleX = m_featureScaleX->value();
    mapping.scaleY = m_featureScaleY->value();
    mapping.offsetX = m_featureOffsetX->value();
    mapping.offsetY = m_featureOffsetY->value();
    mapping.featherFraction = m_featureFeather->value();
    mapping.symmetry = m_featureSymmetry->currentData().toString() == "linked-mirror"
        ? makeskin::uv::FeatureSymmetryMode::LinkedMirror
        : makeskin::uv::FeatureSymmetryMode::Independent;

    const QString modelId = m_preview3D->meshIdentity();
    if (modelId.isEmpty()) {
        m_featureStatus->setText(tr("Cannot identify the loaded OBJ file. Reload the mesh from a readable local file."));
        return;
    }
    const QString uvSetId = QStringLiteral("obj-default");
    const QString targetId = m_textureTarget->currentData().toString();
    if (m_uvFeatureProfile.size() > 0 &&
        (m_uvFeatureProfile.modelId() != modelId ||
         m_uvFeatureProfile.uvSetId() != uvSetId ||
         m_uvFeatureProfile.textureTargetId() != targetId)) {
        m_uvFeatureProfile = makeskin::uv::UVFeatureMappingProfile();
    }
    m_uvFeatureProfile.setTargetBinding(modelId, uvSetId, targetId);
    QString error;
    const bool stored = m_uvFeatureProfile.contains(mapping.featureId)
        ? m_uvFeatureProfile.update(mapping, &error)
        : m_uvFeatureProfile.add(mapping, &error);
    if (!stored) {
        m_featureStatus->setText(error);
        return;
    }
    const QRectF destination = m_uvFeatureProfile.destinationRect(mapping.featureId, &error);
    if (destination.isEmpty()) {
        m_featureStatus->setText(error);
        return;
    }
    makeskin::headtexture::ComposeSettings settings;
    settings.featherFraction = mapping.featherFraction;
    settings.colorMatchStrength = m_featureColorMatch->value();
    settings.rotationDegrees = m_featureRotation->value();
    settings.preserveAspectRatio = false; // X/Y scales are intentionally independent.
    const auto composed = makeskin::headtexture::FacePatchComposer::compose(
        base, photo, mapping.photoSourceRect, destination, settings);
    if (!composed.ok) {
        m_featureStatus->setText(composed.error);
        return;
    }
    m_uvEditor->setFeatureOverlayRect(destination);
    m_uvEditor->setFeatureCompositeImage(composed.image);
    m_featureStatus->setText(tr("%1 applied. Independent X/Y scaling is active; save the profile to reuse this mapping.")
        .arg(mapping.featureId));
}

void MainWindow::saveUVFeatureMappingProfile()
{
    if (m_uvFeatureProfile.size() == 0) {
        m_featureStatus->setText(tr("Apply at least one feature mapping before saving."));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save UV Feature Mapping"), QString(), tr("UV Mapping Profile (*.json)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        m_featureStatus->setText(tr("Cannot write mapping profile: %1").arg(file.errorString()));
        return;
    }
    file.write(QJsonDocument(m_uvFeatureProfile.toJson()).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        m_featureStatus->setText(tr("Cannot finish saving mapping profile: %1").arg(file.errorString()));
        return;
    }
    m_featureStatus->setText(tr("Mapping profile saved: %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::loadUVFeatureMappingProfile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Load UV Feature Mapping"), QString(), tr("UV Mapping Profile (*.json)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_featureStatus->setText(tr("Cannot read mapping profile: %1").arg(file.errorString()));
        return;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        m_featureStatus->setText(tr("Invalid mapping JSON: %1").arg(parseError.errorString()));
        return;
    }
    makeskin::uv::UVFeatureMappingProfile loaded;
    QString error;
    if (!makeskin::uv::UVFeatureMappingProfile::fromJson(document.object(), &loaded, &error)) {
        m_featureStatus->setText(error);
        return;
    }
    if (!m_preview3D->hasMesh() || loaded.modelId() != m_preview3D->meshIdentity() ||
        loaded.uvSetId() != QStringLiteral("obj-default") ||
        loaded.textureTargetId() != m_textureTarget->currentData().toString()) {
        m_featureStatus->setText(tr("This profile belongs to a different model, UV set or texture target."));
        return;
    }
    m_uvFeatureProfile = loaded;
    refreshUVFeatureMappingControls();
    m_featureStatus->setText(tr("Mapping profile loaded. Select a feature and apply it to preview."));
}
