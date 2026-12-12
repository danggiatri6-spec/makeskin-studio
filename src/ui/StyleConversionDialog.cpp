#include "StyleConversionDialog.h"

#include "material/AIStyleTextureBackend.h"
#include "material/ComfyUIImageToImageProvider.h"
#include "material/StyleConversionProfile.h"
#include "material/StyleTextureInput.h"
#include "material/StyleTextureBatchManifest.h"
#include "material/StyleTextureBatchProcessor.h"
#include "material/StyleTextureProcessor.h"

#include <QCheckBox>
#include <atomic>
#include <memory>
#include <QCoreApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QPainter>
#include <QMouseEvent>
#include <QSlider>
#include <QDialogButtonBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QLineEdit>
#include <QMessageBox>
#include <QMap>
#include <QMetaObject>
#include <QPointer>
#include <QPushButton>
#include <QPixmap>
#include <QRegularExpression>
#include <QSpinBox>
#include <QThread>
#include <QVBoxLayout>

namespace {

makeskin::StyleAssetCategory selectedCategory(const QString &value)
{
    if (value == QStringLiteral("cloth")) return makeskin::StyleAssetCategory::Cloth;
    if (value == QStringLiteral("hair")) return makeskin::StyleAssetCategory::Hair;
    if (value == QStringLiteral("shoes")) return makeskin::StyleAssetCategory::Shoes;
    if (value == QStringLiteral("accessories")) return makeskin::StyleAssetCategory::Accessories;
    return makeskin::StyleAssetCategory::Skin;
}

QString safeAssetId(QString value)
{
    value.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
    while (value.startsWith(QLatin1Char('.'))) value.remove(0, 1);
    return value.isEmpty() ? QStringLiteral("texture_asset") : value.left(80);
}

class RegionMaskCanvas final : public QWidget
{
public:
    RegionMaskCanvas(const QImage &source, const QImage &mask, QWidget *parent = nullptr)
        : QWidget(parent), m_source(source.convertToFormat(QImage::Format_ARGB32)),
          m_mask(mask.convertToFormat(QImage::Format_ARGB32))
    {
        setMinimumSize(420, 320);
        setMouseTracking(true);
    }

    QSize sizeHint() const override { return QSize(680, 520); }
    const QImage &mask() const { return m_mask; }
    void setBrushRadius(int radius) { m_brushRadius = qMax(1, radius); }
    void setErase(bool erase) { m_erase = erase; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().dark());
        const QRect target = imageRect();
        painter.drawImage(target, m_source);
        QImage overlay = m_mask.scaled(target.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < overlay.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(overlay.scanLine(y));
            for (int x = 0; x < overlay.width(); ++x) {
                const int alpha = qGray(line[x]) * 110 / 255;
                line[x] = qRgba(40, 220, 90, alpha);
            }
        }
        painter.drawImage(target.topLeft(), overlay);
        painter.setPen(palette().mid().color());
        painter.drawRect(target.adjusted(0, 0, -1, -1));
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !imageRect().contains(event->position().toPoint())) return;
        m_drawing = true;
        m_lastPoint = imagePoint(event->position().toPoint());
        paintStroke(m_lastPoint, m_lastPoint);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!m_drawing) return;
        if (!imageRect().contains(event->position().toPoint())) return;
        const QPoint next = imagePoint(event->position().toPoint());
        paintStroke(m_lastPoint, next);
        m_lastPoint = next;
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) m_drawing = false;
    }

private:
    QRect imageRect() const
    {
        if (m_source.isNull()) return {};
        QSize fitted = m_source.size();
        fitted.scale(size(), Qt::KeepAspectRatio);
        return QRect(QPoint((width() - fitted.width()) / 2,
                            (height() - fitted.height()) / 2), fitted);
    }

    QPoint imagePoint(const QPoint &widgetPoint) const
    {
        const QRect target = imageRect();
        if (target.isEmpty()) return {};
        const QPoint local = widgetPoint - target.topLeft();
        return QPoint(qBound(0, local.x() * m_source.width() / qMax(1, target.width()),
                             m_source.width() - 1),
                      qBound(0, local.y() * m_source.height() / qMax(1, target.height()),
                             m_source.height() - 1));
    }

    void paintStroke(const QPoint &from, const QPoint &to)
    {
        if (m_mask.isNull()) return;
        QPainter painter(&m_mask);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QColor color = m_erase ? Qt::black : Qt::white;
        QPen pen(color, m_brushRadius * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.drawLine(from, to);
        update();
    }

    QImage m_source;
    QImage m_mask;
    QPoint m_lastPoint;
    int m_brushRadius = 24;
    bool m_erase = false;
    bool m_drawing = false;
};

} // namespace

StyleConversionDialog::StyleConversionDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("AI Style Conversion — Semi-realistic"));
    resize(760, 820);

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();

    auto *sourceRow = new QWidget(this);
    auto *sourceLayout = new QHBoxLayout(sourceRow);
    sourceLayout->setContentsMargins(0, 0, 0, 0);
    m_source = new QLineEdit(sourceRow);
    auto *sourceButton = new QPushButton(tr("Browse..."), sourceRow);
    sourceLayout->addWidget(m_source, 1);
    sourceLayout->addWidget(sourceButton);
    form->addRow(tr("Source Base Color"), sourceRow);
    connect(sourceButton, &QPushButton::clicked, this, &StyleConversionDialog::chooseSource);

    auto *maskRow = new QWidget(this);
    auto *maskLayout = new QHBoxLayout(maskRow);
    maskLayout->setContentsMargins(0, 0, 0, 0);
    m_regionMask = new QLineEdit(maskRow);
    m_regionMask->setPlaceholderText(tr("Optional grayscale PNG — white converts, black preserves"));
    auto *maskButton = new QPushButton(tr("Browse..."), maskRow);
    auto *editMaskButton = new QPushButton(tr("Paint..."), maskRow);
    auto *clearMaskButton = new QPushButton(tr("Clear"), maskRow);
    maskLayout->addWidget(m_regionMask, 1);
    maskLayout->addWidget(maskButton);
    maskLayout->addWidget(editMaskButton);
    maskLayout->addWidget(clearMaskButton);
    form->addRow(tr("Region mask"), maskRow);
    connect(maskButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Choose Grayscale Region Mask"), QString(),
            tr("PNG Images (*.png);;Image Files (*.png *.tif *.tiff *.bmp)"));
        if (!path.isEmpty()) m_regionMask->setText(QFileInfo(path).canonicalFilePath());
    });
    connect(clearMaskButton, &QPushButton::clicked, this, [this] { m_regionMask->clear(); });
    connect(editMaskButton, &QPushButton::clicked, this, [this] {
        const QString sourcePath = QFileInfo(m_source->text()).canonicalFilePath();
        const QImage source(sourcePath);
        if (source.isNull()) {
            QMessageBox::warning(this, tr("Source Required"),
                                 tr("Choose a readable Base Color image before painting a region mask."));
            return;
        }
        QImage mask(source.size(), QImage::Format_ARGB32);
        mask.fill(Qt::black);
        const QString existingMask = QFileInfo(m_regionMask->text()).canonicalFilePath();
        if (!existingMask.isEmpty()) {
            const QImage loaded(existingMask);
            if (loaded.isNull() || loaded.size() != source.size()) {
                QMessageBox::warning(this, tr("Invalid Region Mask"),
                    tr("The existing mask must be readable and match the Base Color dimensions."));
                return;
            }
            mask = loaded.convertToFormat(QImage::Format_ARGB32);
        }

        QDialog editor(this);
        editor.setWindowTitle(tr("Paint Material Region Mask"));
        editor.resize(760, 700);
        auto *editorLayout = new QVBoxLayout(&editor);
        auto *instructions = new QLabel(
            tr("Paint green areas to allow conversion. Black areas preserve the original texture. "
               "Use Erase to restore black. The mask keeps the exact Base Color dimensions."), &editor);
        instructions->setWordWrap(true);
        editorLayout->addWidget(instructions);
        auto *canvas = new RegionMaskCanvas(source, mask, &editor);
        editorLayout->addWidget(canvas, 1);

        auto *controls = new QHBoxLayout();
        controls->addWidget(new QLabel(tr("Brush size"), &editor));
        auto *brush = new QSlider(Qt::Horizontal, &editor);
        brush->setRange(1, qMax(2, qMin(source.width(), source.height()) / 4));
        brush->setValue(qBound(1, qMin(source.width(), source.height()) / 32, brush->maximum()));
        controls->addWidget(brush, 1);
        auto *erase = new QCheckBox(tr("Erase / preserve"), &editor);
        controls->addWidget(erase);
        editorLayout->addLayout(controls);
        connect(brush, &QSlider::valueChanged, canvas, &RegionMaskCanvas::setBrushRadius);
        connect(erase, &QCheckBox::toggled, canvas, &RegionMaskCanvas::setErase);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &editor);
        editorLayout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &editor, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &editor, &QDialog::accept);
        if (editor.exec() != QDialog::Accepted) return;

        QString savePath = QFileInfo(m_regionMask->text()).canonicalFilePath();
        if (savePath.isEmpty())
            savePath = QFileInfo(sourcePath).absolutePath() + QLatin1Char('/') +
                       QFileInfo(sourcePath).completeBaseName() + QStringLiteral("-region-mask.png");
        savePath = QFileDialog::getSaveFileName(this, tr("Save Region Mask"), savePath,
                                                tr("PNG Image (*.png)"));
        if (savePath.isEmpty()) return;
        if (QFileInfo(savePath).suffix().compare(QStringLiteral("png"), Qt::CaseInsensitive) != 0)
            savePath += QStringLiteral(".png");
        const QString sourceDirectory = QFileInfo(sourcePath).absolutePath();
        const QString targetDirectory = QFileInfo(QFileInfo(savePath).absolutePath()).canonicalFilePath();
        const QString canonicalTarget = QFileInfo(savePath).canonicalFilePath();
        if (targetDirectory.isEmpty() || targetDirectory != sourceDirectory ||
            (!canonicalTarget.isEmpty() && canonicalTarget == sourcePath) ||
            QFileInfo(savePath).fileName().compare(QFileInfo(sourcePath).fileName(), Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, tr("Mask Location"),
                tr("Save a new PNG mask beside the Base Color image. The source texture itself can never be used as a mask destination."));
            return;
        }
        QImage saved = canvas->mask().convertToFormat(QImage::Format_Grayscale8);
        if (!saved.save(savePath, "PNG")) {
            QMessageBox::warning(this, tr("Mask Save Failed"), tr("The region mask could not be saved."));
            return;
        }
        m_regionMask->setText(QFileInfo(savePath).canonicalFilePath());
    });

    auto *batchRow = new QWidget(this);
    auto *batchLayout = new QHBoxLayout(batchRow);
    batchLayout->setContentsMargins(0, 0, 0, 0);
    m_batchManifest = new QLineEdit(batchRow);
    m_batchManifest->setReadOnly(true);
    m_batchManifest->setPlaceholderText(tr("Optional asset-level JSON with multiple material slots"));
    auto *batchButton = new QPushButton(tr("Load Batch Manifest..."), batchRow);
    auto *clearBatchButton = new QPushButton(tr("Clear"), batchRow);
    batchLayout->addWidget(m_batchManifest, 1);
    batchLayout->addWidget(batchButton);
    batchLayout->addWidget(clearBatchButton);
    form->addRow(tr("Multi-material asset"), batchRow);
    connect(batchButton, &QPushButton::clicked, this, &StyleConversionDialog::chooseBatchManifest);
    connect(clearBatchButton, &QPushButton::clicked, this, [this] {
        m_batchManifest->clear();
        m_batchQueue->clear();
        m_batchInfo->setText(tr("Single-slot mode is used when no batch manifest is loaded."));
    });
    m_batchInfo = new QLabel(tr("Single-slot mode is used when no batch manifest is loaded."), this);
    m_batchInfo->setWordWrap(true);
    form->addRow(tr("Batch queue"), m_batchInfo);
    m_batchQueue = new QListWidget(this);
    m_batchQueue->setMaximumHeight(120);
    m_batchQueue->setAlternatingRowColors(true);
    m_batchQueue->setToolTip(tr("Per-material-slot progress for the current batch. Select a row to compare its source and converted texture."));
    connect(m_batchQueue, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0 || !m_batchQueue->item(row)) return;
        QListWidgetItem *item = m_batchQueue->item(row);
        const QImage source(item->data(Qt::UserRole + 1).toString());
        if (source.isNull()) {
            m_sourcePreview->setPixmap(QPixmap());
            m_sourcePreview->setText(tr("Source preview unavailable"));
        } else {
            m_sourcePreview->setText(QString());
            m_sourcePreview->setPixmap(QPixmap::fromImage(source).scaled(
                m_sourcePreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        const QImage converted(item->data(Qt::UserRole + 2).toString());
        if (converted.isNull()) {
            m_resultPreview->setPixmap(QPixmap());
            m_resultPreview->setText(tr("No converted result for this material slot yet"));
        } else {
            m_resultPreview->setText(QString());
            m_resultPreview->setPixmap(QPixmap::fromImage(converted).scaled(
                m_resultPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    });
    layout->addWidget(m_batchQueue);

    m_assetId = new QLineEdit(this);
    m_assetId->setPlaceholderText(tr("Stable source asset identifier"));
    form->addRow(tr("Asset ID"), m_assetId);

    m_uvLayoutId = new QLineEdit(QStringLiteral("user_supplied_uv_layout"), this);
    form->addRow(tr("UV Layout ID"), m_uvLayoutId);

    m_materialSlot = new QLineEdit(QStringLiteral("default"), this);
    form->addRow(tr("Material Slot"), m_materialSlot);

    const auto addMapField = [this, form](const QString &channel, const QString &label) {
        auto *row = new QWidget(this);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto *path = new QLineEdit(row);
        path->setPlaceholderText(tr("Optional — leave empty if unavailable"));
        auto *browse = new QPushButton(tr("Browse..."), row);
        rowLayout->addWidget(path, 1);
        rowLayout->addWidget(browse);
        form->addRow(label, row);
        m_mapFields.insert(channel, path);
        connect(browse, &QPushButton::clicked, this, [this, channel] { chooseMap(channel); });
    };
    addMapField(QStringLiteral("normal"), tr("Normal map"));
    addMapField(QStringLiteral("roughness"), tr("Roughness map"));
    addMapField(QStringLiteral("metallic"), tr("Metallic map"));
    addMapField(QStringLiteral("ambient_occlusion"), tr("Ambient Occlusion map"));
    addMapField(QStringLiteral("emissive"), tr("Emissive map"));
    addMapField(QStringLiteral("opacity"), tr("Opacity map"));

    m_category = new QComboBox(this);
    m_category->addItem(tr("Skin"), QStringLiteral("skin"));
    m_category->addItem(tr("Cloth"), QStringLiteral("cloth"));
    m_category->addItem(tr("Hair"), QStringLiteral("hair"));
    m_category->addItem(tr("Shoes"), QStringLiteral("shoes"));
    m_category->addItem(tr("Accessories"), QStringLiteral("accessories"));
    form->addRow(tr("Asset category"), m_category);

    m_strength = new QSpinBox(this);
    m_strength->setRange(0, 100);
    m_strength->setValue(65);
    m_strength->setSuffix(QStringLiteral(" %"));
    form->addRow(tr("Conversion strength"), m_strength);

    m_preserve = new QCheckBox(tr("Preserve original design, logos, patterns and UV placement"), this);
    m_preserve->setChecked(true);
    form->addRow(tr("Design preservation"), m_preserve);

    m_server = new QLineEdit(QStringLiteral("http://127.0.0.1:8188"), this);
    form->addRow(tr("ComfyUI server"), m_server);

    auto *workflowRow = new QWidget(this);
    auto *workflowLayout = new QHBoxLayout(workflowRow);
    workflowLayout->setContentsMargins(0, 0, 0, 0);
    m_workflow = new QLineEdit(this);
    m_workflow->setText(QDir(QCoreApplication::applicationDirPath())
                            .filePath(QStringLiteral("assets/style-conversion/comfyui/makeskin-img2img-api.json")));
    auto *workflowButton = new QPushButton(tr("Browse..."), workflowRow);
    workflowLayout->addWidget(m_workflow, 1);
    workflowLayout->addWidget(workflowButton);
    form->addRow(tr("API workflow JSON"), workflowRow);
    connect(workflowButton, &QPushButton::clicked, this, &StyleConversionDialog::chooseWorkflow);

    m_model = new QLineEdit(QStringLiteral("REPLACE_WITH_INSTALLED_CHECKPOINT.safetensors"), this);
    form->addRow(tr("ComfyUI checkpoint filename"), m_model);

    m_maskNode = new QLineEdit(this);
    m_maskNode->setPlaceholderText(tr("Optional LoadImage node ID — required when a region mask is used"));
    m_maskNode->setToolTip(tr("Set this to the LoadImage node that receives the uploaded per-slot mask. The workflow must connect that node to an inpainting or latent-mask input."));
    form->addRow(tr("ComfyUI mask LoadImage node ID"), m_maskNode);

    auto *outputRow = new QWidget(this);
    auto *outputLayout = new QHBoxLayout(outputRow);
    outputLayout->setContentsMargins(0, 0, 0, 0);
    m_output = new QLineEdit(QDir::homePath() + QStringLiteral("/MakeSkinStyleVariants"), this);
    auto *outputButton = new QPushButton(tr("Browse..."), outputRow);
    outputLayout->addWidget(m_output, 1);
    outputLayout->addWidget(outputButton);
    form->addRow(tr("Output folder"), outputRow);
    connect(outputButton, &QPushButton::clicked, this, &StyleConversionDialog::chooseOutput);

    layout->addLayout(form);

    auto *previewRow = new QWidget(this);
    auto *previewLayout = new QHBoxLayout(previewRow);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    auto *sourcePreviewColumn = new QVBoxLayout();
    auto *resultPreviewColumn = new QVBoxLayout();
    sourcePreviewColumn->addWidget(new QLabel(tr("Source Preview"), previewRow));
    resultPreviewColumn->addWidget(new QLabel(tr("Converted Preview"), previewRow));
    m_sourcePreview = new QLabel(tr("Choose a Base Color image"), previewRow);
    m_resultPreview = new QLabel(tr("Conversion result will appear here"), previewRow);
    for (QLabel *preview : {m_sourcePreview, m_resultPreview}) {
        preview->setMinimumSize(260, 150);
        preview->setMaximumHeight(190);
        preview->setAlignment(Qt::AlignCenter);
        preview->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); background: palette(base); }"));
        preview->setScaledContents(false);
    }
    sourcePreviewColumn->addWidget(m_sourcePreview, 1);
    resultPreviewColumn->addWidget(m_resultPreview, 1);
    previewLayout->addLayout(sourcePreviewColumn, 1);
    previewLayout->addLayout(resultPreviewColumn, 1);
    layout->addWidget(previewRow);
    connect(m_source, &QLineEdit::textChanged, this, [this](const QString &path) {
        const QImage image(path);
        if (image.isNull()) {
            m_sourcePreview->setPixmap(QPixmap());
            m_sourcePreview->setText(tr("Source image preview unavailable"));
            return;
        }
        m_sourcePreview->setText(QString());
        m_sourcePreview->setPixmap(QPixmap::fromImage(image).scaled(
            m_sourcePreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    });

    auto *note = new QLabel(
        tr("Select all maps belonging to the same material and place them in one folder. "
           "Every supplied map must use the same dimensions and UV layout. Base Color is AI-converted; "
           "other maps are preserved byte-for-byte in this version. Shape requires a separate geometry/morph pipeline."), this);
    note->setWordWrap(true);
    layout->addWidget(note);

    m_status = new QLabel(tr("Local ComfyUI is the default. Remote hosts require a separate explicit configuration."), this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto *buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto *close = new QPushButton(tr("Close"), this);
    m_run = new QPushButton(tr("Run AI Conversion"), this);
    m_run->setDefault(true);
    m_cancelBatch = new QPushButton(tr("Cancel Batch"), this);
    m_cancelBatch->setEnabled(false);
    buttons->addWidget(close);
    buttons->addWidget(m_cancelBatch);
    buttons->addWidget(m_run);
    layout->addLayout(buttons);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_run, &QPushButton::clicked, this, &StyleConversionDialog::startConversion);
    connect(m_cancelBatch, &QPushButton::clicked, this, [this] {
        if (m_batchCancel) {
            m_batchCancel->store(true);
            m_cancelBatch->setEnabled(false);
            m_status->setText(tr("Cancellation requested. The current material slot will finish before the batch stops."));
        }
    });
}

StyleConversionDialog::~StyleConversionDialog()
{
    if (m_worker && m_worker->isRunning())
        m_worker->wait();
}

void StyleConversionDialog::chooseSource()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choose Base Color Texture"), QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)"));
    if (!path.isEmpty()) {
        m_source->setText(path);
        if (m_assetId->text().trimmed().isEmpty())
            m_assetId->setText(safeAssetId(QFileInfo(path).completeBaseName()));
        if (m_output->text().trimmed().isEmpty())
            m_output->setText(QFileInfo(path).absolutePath() + QStringLiteral("/MakeSkinStyleVariants"));
    }
}

void StyleConversionDialog::chooseBatchManifest()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Load Asset Batch Manifest"), m_batchManifest->text(),
        tr("MakeSkin Batch Manifest (*.json);;JSON Files (*.json)"));
    if (path.isEmpty()) return;
    m_batchManifest->setText(QFileInfo(path).canonicalFilePath());
    m_batchInfo->setText(tr("Batch manifest selected. It will be validated before any material is processed."));
}

void StyleConversionDialog::chooseMap(const QString &channel)
{
    QLineEdit *field = m_mapFields.value(channel, nullptr);
    if (!field) return;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choose %1 Map").arg(channel), field->text().isEmpty()
            ? QFileInfo(m_source->text()).absolutePath() : QFileInfo(field->text()).absolutePath(),
        tr("Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)"));
    if (!path.isEmpty()) field->setText(path);
}

void StyleConversionDialog::chooseWorkflow()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choose ComfyUI API Workflow"), m_workflow->text(),
        tr("JSON Workflow (*.json)"));
    if (!path.isEmpty()) m_workflow->setText(path);
}

void StyleConversionDialog::chooseOutput()
{
    const QString path = QFileDialog::getExistingDirectory(this, tr("Choose Output Folder"), m_output->text());
    if (!path.isEmpty()) m_output->setText(path);
}

void StyleConversionDialog::startBatchConversion()
{
    if (m_worker && m_worker->isRunning()) return;

    if (!m_regionMask->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Per-Slot Masks Required"),
            tr("The single-slot mask picker is not used for asset batches. Add a separate region_mask path to each material entry in the batch JSON, or clear this picker."));
        return;
    }
    const QString manifestPath = QFileInfo(m_batchManifest->text()).canonicalFilePath();
    QFile manifestFile(manifestPath);
    if (manifestPath.isEmpty() || !manifestFile.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Batch Manifest Required"),
                             tr("Choose a readable asset-level batch manifest."));
        return;
    }
    const QByteArray manifestBytes = manifestFile.readAll();
    if (manifestFile.error() != QFileDevice::NoError) {
        QMessageBox::warning(this, tr("Manifest Read Failed"),
                             tr("The batch manifest could not be read completely."));
        return;
    }

    const QString assetRoot = QFileInfo(manifestPath).absolutePath();
    makeskin::StyleTextureBatchManifest parsedManifest;
    QString error;
    if (!makeskin::StyleTextureBatchManifest::fromJson(
            manifestBytes, assetRoot, &parsedManifest, &error)) {
        QMessageBox::warning(this, tr("Invalid Batch Manifest"), error);
        return;
    }

    const QString workflowPath = QFileInfo(m_workflow->text()).canonicalFilePath();
    const QString outputRoot = QDir::cleanPath(m_output->text());
    if (workflowPath.isEmpty() || outputRoot.isEmpty() ||
        m_model->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Configuration Required"),
            tr("Choose a valid ComfyUI workflow, checkpoint filename and output folder."));
        return;
    }

    makeskin::StyleTextureBatchRequest batch;
    for (const makeskin::StyleTextureInput &input : parsedManifest.materials) {
        makeskin::StyleTextureProcessRequest request;
        request.input = input;
        request.profile = makeskin::StyleConversionProfile::defaults();
        request.profile.strength = m_strength->value();
        request.profile.preserveOriginalDesign = m_preserve->isChecked();
        request.category = parsedManifest.category;
        request.outputRoot = outputRoot;
        batch.materials.append(request);
    }

    makeskin::ComfyUIImageToImageConfig config;
    config.baseUrl = m_server->text().trimmed();
    config.workflowTemplatePath = workflowPath;
    config.loadImageNodeId = QStringLiteral("2");
    config.positivePromptNodeId = QStringLiteral("3");
    config.negativePromptNodeId = QStringLiteral("4");
    config.samplerNodeId = QStringLiteral("6");
    config.saveImageNodeId = QStringLiteral("8");
    config.maskImageNodeId = m_maskNode->text().trimmed();
    const QString modelId = m_model->text().trimmed();
    const int slotCount = batch.materials.size();

    m_batchQueue->clear();
    for (const makeskin::StyleTextureProcessRequest &item : batch.materials) {
        auto *row = new QListWidgetItem(tr("%1 — Waiting").arg(item.input.materialSlot), m_batchQueue);
        row->setData(Qt::UserRole, item.input.materialSlot);
        const makeskin::StyleTextureMapInput *baseColor =
            item.input.find(makeskin::StyleTextureChannel::BaseColor);
        row->setData(Qt::UserRole + 1, baseColor ? baseColor->canonicalPath : QString());
        row->setData(Qt::UserRole + 2, QString());
    }
    if (m_batchQueue->count() > 0) m_batchQueue->setCurrentRow(0);
    m_run->setEnabled(false);
    m_cancelBatch->setEnabled(true);
    m_batchCancel = std::make_shared<std::atomic_bool>(false);
    m_batchInfo->setText(tr("Validated %1 material slots. Processing sequentially; completed slots are kept if a later slot fails.")
                             .arg(slotCount));
    m_status->setText(tr("Submitting multi-material batch to ComfyUI. Keep MakeSkin Studio open..."));

    QPointer<StyleConversionDialog> guard(this);
    const auto cancelFlag = m_batchCancel;
    m_worker = QThread::create([guard, batch, config, modelId, slotCount, cancelFlag] {
        makeskin::ComfyUIImageToImageProvider provider(config);
        makeskin::AIStyleTextureBackend backend(
            &provider, makeskin::AIStyleTextureBackendConfig{modelId, 0, false});
        makeskin::StyleTextureBatchResult result;
        const auto progress = [guard](const QString &slot, const QString &state,
                                      int current, int total) {
            if (!guard) return;
            QMetaObject::invokeMethod(guard, [guard, slot, state, current, total] {
                if (!guard || !guard->m_batchQueue) return;
                for (int row = 0; row < guard->m_batchQueue->count(); ++row) {
                    QListWidgetItem *entry = guard->m_batchQueue->item(row);
                    if (entry->data(Qt::UserRole).toString() != slot) continue;
                    QString label;
                    if (state == QStringLiteral("processing")) label = guard->tr("Processing");
                    else if (state == QStringLiteral("completed")) label = guard->tr("Completed");
                    else if (state == QStringLiteral("skipped")) label = guard->tr("Already complete — skipped");
                    else if (state == QStringLiteral("failed")) label = guard->tr("Failed");
                    else label = state;
                    entry->setText(QStringLiteral("%1 — %2").arg(slot, label));
                    break;
                }
                guard->m_status->setText(guard->tr("Material slot %1 of %2: %3")
                    .arg(current).arg(total).arg(slot));
            }, Qt::QueuedConnection);
        };
        makeskin::StyleTextureBatchProcessor::process(batch, &result, &backend, progress, [cancelFlag] { return cancelFlag && cancelFlag->load(); });
        if (guard) {
            QMetaObject::invokeMethod(guard, [guard, result, slotCount] {
                if (!guard) return;
                guard->m_run->setEnabled(true);
                guard->m_cancelBatch->setEnabled(false);
                guard->m_batchCancel.reset();
                QStringList summary;
                for (const makeskin::StyleTextureBatchItemResult &item : result.items) {
                    for (int row = 0; row < guard->m_batchQueue->count(); ++row) {
                        QListWidgetItem *entry = guard->m_batchQueue->item(row);
                        if (entry->data(Qt::UserRole).toString() == item.materialSlot) {
                            if (item.result.success && !item.result.outputBaseColorPath.isEmpty())
                                entry->setData(Qt::UserRole + 2, item.result.outputBaseColorPath);
                            break;
                        }
                    }
                    summary.append(QStringLiteral("%1: %2")
                        .arg(item.materialSlot,
                             item.skipped ? guard->tr("already complete (skipped)")
                                 : (item.result.success ? guard->tr("complete") : item.result.error)));
                }
                const int selectedPreviewRow = guard->m_batchQueue->currentRow();
                guard->m_batchQueue->setCurrentRow(-1);
                guard->m_batchQueue->setCurrentRow(selectedPreviewRow);
                if (!result.success) {
                    const QString message = guard->tr("Batch stopped after %1 of %2 slots.\n%3\n%4")
                        .arg(result.completedCount).arg(slotCount)
                        .arg(result.error, summary.join(QLatin1Char('\n')));
                    guard->m_batchInfo->setText(message);
                    guard->m_status->setText(result.cancelled
                        ? guard->tr("Batch cancelled; successful slots were retained.")
                        : guard->tr("Batch incomplete; successful slots were retained."));
                    if (result.cancelled) {
                        QMessageBox::information(guard, guard->tr("Batch Cancelled"), message);
                        return;
                    }
                    QMessageBox::warning(guard, guard->tr("Batch Conversion Incomplete"), message);
                    return;
                }
                const QString message = guard->tr("Created %1 variants; skipped %2 matching completed variants.\n%3")
                    .arg(result.completedCount).arg(result.skippedCount)
                    .arg(summary.join(QLatin1Char('\n')));
                guard->m_batchInfo->setText(message);
                guard->m_status->setText(guard->tr("Multi-material batch conversion complete."));
                QMessageBox::information(guard, guard->tr("Batch Conversion Complete"), message);
            }, Qt::QueuedConnection);
        }
    });
    connect(m_worker, &QThread::finished, this, [this] {
        if (m_worker) {
            m_worker->deleteLater();
            m_worker = nullptr;
        }
    });
    m_worker->start();
}

void StyleConversionDialog::startConversion()
{
    if (m_worker && m_worker->isRunning()) return;
    if (!m_batchManifest->text().trimmed().isEmpty()) {
        startBatchConversion();
        return;
    }
    const QString sourcePath = QFileInfo(m_source->text()).canonicalFilePath();
    if (sourcePath.isEmpty()) {
        QMessageBox::warning(this, tr("Source Required"), tr("Choose a readable Base Color image."));
        return;
    }
    const QFileInfo sourceInfo(sourcePath);
    const QString workflowPath = QFileInfo(m_workflow->text()).canonicalFilePath();
    const QString outputRoot = QDir::cleanPath(m_output->text());
    if (workflowPath.isEmpty() || outputRoot.isEmpty() || m_model->text().trimmed().isEmpty()
        || m_assetId->text().trimmed().isEmpty() || m_uvLayoutId->text().trimmed().isEmpty()
        || m_materialSlot->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Configuration Required"),
                             tr("Choose a valid workflow, output folder, model filename, Asset ID, UV Layout ID and Material Slot."));
        return;
    }

    QJsonObject maps;
    maps.insert(QStringLiteral("base_color"), sourceInfo.fileName());
    const QString assetRoot = sourceInfo.absolutePath();
    for (auto it = m_mapFields.cbegin(); it != m_mapFields.cend(); ++it) {
        const QString selectedPath = it.value()->text().trimmed();
        if (selectedPath.isEmpty()) continue;
        const QFileInfo mapInfo(selectedPath);
        const QString canonicalMapPath = mapInfo.canonicalFilePath();
        if (canonicalMapPath.isEmpty()
            || QFileInfo(canonicalMapPath).absolutePath() != QFileInfo(sourcePath).absolutePath()) {
            QMessageBox::warning(this, tr("Material Map Folder"),
                tr("All maps must be in the same folder as the Base Color image. "
                   "Copy the material set into one folder first."));
            return;
        }
        maps.insert(it.key(), mapInfo.fileName());
    }
    QJsonObject manifest{
        {QStringLiteral("asset_id"), safeAssetId(m_assetId->text().trimmed())},
        {QStringLiteral("uv_layout_id"), safeAssetId(m_uvLayoutId->text().trimmed())},
        {QStringLiteral("material_slot"), safeAssetId(m_materialSlot->text().trimmed())},
        {QStringLiteral("maps"), maps}
    };
    const QString selectedMask = m_regionMask->text().trimmed();
    if (!selectedMask.isEmpty()) {
        const QString canonicalMask = QFileInfo(selectedMask).canonicalFilePath();
        if (canonicalMask.isEmpty() ||
            QFileInfo(canonicalMask).absolutePath() != QFileInfo(sourcePath).absolutePath()) {
            QMessageBox::warning(this, tr("Material Region Mask"),
                tr("The region mask must be in the same asset folder as the Base Color image."));
            return;
        }
        manifest.insert(QStringLiteral("region_mask"), QFileInfo(canonicalMask).fileName());
    }
    makeskin::StyleTextureInput input;
    QString error;
    if (!makeskin::StyleTextureInput::fromJson(
            QJsonDocument(manifest).toJson(QJsonDocument::Compact),
            assetRoot, &input, &error)) {
        QMessageBox::warning(this, tr("Invalid Texture"), error);
        return;
    }

    makeskin::StyleTextureProcessRequest request;
    request.input = input;
    request.profile = makeskin::StyleConversionProfile::defaults();
    request.profile.strength = m_strength->value();
    request.profile.preserveOriginalDesign = m_preserve->isChecked();
    const QString categoryId = m_category->currentData().toString();
    request.category = selectedCategory(categoryId);
    request.outputRoot = outputRoot;

    makeskin::ComfyUIImageToImageConfig config;
    config.baseUrl = m_server->text().trimmed();
    config.workflowTemplatePath = workflowPath;
    config.loadImageNodeId = QStringLiteral("2");
    config.positivePromptNodeId = QStringLiteral("3");
    config.negativePromptNodeId = QStringLiteral("4");
    config.samplerNodeId = QStringLiteral("6");
    config.saveImageNodeId = QStringLiteral("8");
    config.maskImageNodeId = m_maskNode->text().trimmed();

    const QString modelId = m_model->text().trimmed();
    m_run->setEnabled(false);
    m_status->setText(tr("Submitting texture to ComfyUI. Keep MakeSkin Studio open until the run finishes..."));

    QPointer<StyleConversionDialog> guard(this);
    m_worker = QThread::create([guard, request, config, modelId] {
        makeskin::ComfyUIImageToImageProvider provider(config);
        makeskin::AIStyleTextureBackend backend(
            &provider, makeskin::AIStyleTextureBackendConfig{modelId, 0, false});
        makeskin::StyleTextureProcessResult result;
        makeskin::StyleTextureProcessor::process(request, &result, &backend);
        if (guard) {
            QMetaObject::invokeMethod(guard, [guard, result] {
                if (!guard) return;
                guard->m_run->setEnabled(true);
                if (!result.success) {
                    guard->m_status->setText(result.error);
                    QMessageBox::warning(guard, guard->tr("AI Conversion Failed"), result.error);
                    return;
                }
                const QImage convertedImage(result.outputBaseColorPath);
                if (!convertedImage.isNull()) {
                    guard->m_resultPreview->setText(QString());
                    guard->m_resultPreview->setPixmap(QPixmap::fromImage(convertedImage).scaled(
                        guard->m_resultPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
                }
                guard->m_status->setText(
                    guard->tr("Conversion complete: %1").arg(result.outputDirectory));
                QMessageBox::information(guard, guard->tr("AI Conversion Complete"),
                    guard->tr("The new variant was saved without overwriting the source:\n%1")
                        .arg(result.outputDirectory));
            }, Qt::QueuedConnection);
        }
    });
    connect(m_worker, &QThread::finished, this, [this] {
        if (m_worker) {
            m_worker->deleteLater();
            m_worker = nullptr;
        }
    });
    m_worker->start();
}
