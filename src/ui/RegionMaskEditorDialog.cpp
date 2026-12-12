#include "RegionMaskEditorDialog.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

RegionMaskCanvas::RegionMaskCanvas(const QImage &source, const QImage &mask,
                                   QWidget *parent)
    : QWidget(parent),
      m_source(source.convertToFormat(QImage::Format_RGB32)),
      m_mask(mask.isNull()
          ? QImage(source.size(), QImage::Format_ARGB32)
          : mask.convertToFormat(QImage::Format_ARGB32))
{
    if (mask.isNull() || m_mask.isNull() || m_mask.size() != m_source.size()) {
        m_mask = QImage(m_source.size(), QImage::Format_ARGB32);
        m_mask.fill(Qt::black);
    }
    m_mask.detach();
    setMinimumSize(520, 360);
    setMouseTracking(true);
    setToolTip(tr("Paint white to convert; erase to black to preserve the source."));
}

QImage RegionMaskCanvas::maskImage() const
{
    return m_mask.convertToFormat(QImage::Format_Grayscale8);
}

void RegionMaskCanvas::setBrushSize(int pixels)
{
    m_brushSize = qBound(1, pixels, 2048);
}

void RegionMaskCanvas::setPaintWhite(bool enabled)
{
    m_paintWhite = enabled;
}

QRectF RegionMaskCanvas::imageRect() const
{
    if (m_source.isNull()) return {};
    const QSizeF scaled = QSizeF(m_source.size()).scaled(size(), Qt::KeepAspectRatio);
    return QRectF((width() - scaled.width()) / 2.0,
                  (height() - scaled.height()) / 2.0,
                  scaled.width(), scaled.height());
}

QPoint RegionMaskCanvas::imagePoint(const QPoint &widgetPoint) const
{
    const QRectF rect = imageRect();
    if (rect.isEmpty()) return {};
    const qreal x = (widgetPoint.x() - rect.left()) / rect.width();
    const qreal y = (widgetPoint.y() - rect.top()) / rect.height();
    return QPoint(qBound(0, qRound(x * (m_mask.width() - 1)), m_mask.width() - 1),
                  qBound(0, qRound(y * (m_mask.height() - 1)), m_mask.height() - 1));
}

void RegionMaskCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().dark());
    const QRectF target = imageRect();
    if (target.isEmpty()) return;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(target, m_source);

    const QSize previewSize = target.size().toSize();
    const QImage scaledMask = m_mask.scaled(previewSize, Qt::IgnoreAspectRatio,
                                            Qt::FastTransformation)
                                  .convertToFormat(QImage::Format_ARGB32);
    QImage overlay(previewSize, QImage::Format_ARGB32);
    for (int y = 0; y < overlay.height(); ++y) {
        const QRgb *maskLine = reinterpret_cast<const QRgb *>(scaledMask.constScanLine(y));
        QRgb *overlayLine = reinterpret_cast<QRgb *>(overlay.scanLine(y));
        for (int x = 0; x < overlay.width(); ++x) {
            const int alpha = (qGray(maskLine[x]) * 150) / 255;
            overlayLine[x] = qRgba(255, 48, 48, alpha);
        }
    }
    painter.drawImage(target.topLeft(), overlay);
    painter.setPen(QPen(palette().mid().color(), 1));
    painter.drawRect(target);
}

void RegionMaskCanvas::pushUndo()
{
    m_undo.append(m_mask.copy());
    if (m_undo.size() > 30) m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged(canUndo(), canRedo());
}

void RegionMaskCanvas::beginStroke(const QPoint &point)
{
    pushUndo();
    m_drawing = true;
    m_lastPoint = point;
    QPainter painter(&m_mask);
    QPen pen(m_paintWhite ? Qt::white : Qt::black);
    pen.setWidth(m_brushSize);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.drawPoint(point);
    update();
}

void RegionMaskCanvas::continueStroke(const QPoint &point)
{
    if (!m_drawing) return;
    QPainter painter(&m_mask);
    QPen pen(m_paintWhite ? Qt::white : Qt::black);
    pen.setWidth(m_brushSize);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.drawLine(m_lastPoint, point);
    m_lastPoint = point;
    update();
}

void RegionMaskCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !imageRect().contains(event->position()))
        return;
    beginStroke(imagePoint(event->position().toPoint()));
    event->accept();
}

void RegionMaskCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_drawing && imageRect().contains(event->position()))
        continueStroke(imagePoint(event->position().toPoint()));
}

void RegionMaskCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_drawing) {
        if (imageRect().contains(event->position()))
            continueStroke(imagePoint(event->position().toPoint()));
        m_drawing = false;
        event->accept();
    }
}

bool RegionMaskCanvas::canUndo() const noexcept { return !m_undo.isEmpty(); }
bool RegionMaskCanvas::canRedo() const noexcept { return !m_redo.isEmpty(); }

void RegionMaskCanvas::undo()
{
    if (!canUndo()) return;
    m_redo.append(m_mask.copy());
    m_mask = m_undo.takeLast();
    update();
    emit historyChanged(canUndo(), canRedo());
}

void RegionMaskCanvas::redo()
{
    if (!canRedo()) return;
    m_undo.append(m_mask.copy());
    m_mask = m_redo.takeLast();
    update();
    emit historyChanged(canUndo(), canRedo());
}

RegionMaskEditorDialog::RegionMaskEditorDialog(const QImage &source,
                                               const QImage &initialMask,
                                               const QString &sourcePath,
                                               QWidget *parent)
    : QDialog(parent), m_sourcePath(QFileInfo(sourcePath).canonicalFilePath())
{
    setWindowTitle(tr("Material Region Mask Editor"));
    resize(820, 620);
    auto *layout = new QVBoxLayout(this);
    auto *help = new QLabel(
        tr("Paint over the texture to select regions for AI conversion. "
           "Red overlay / white mask = convert; unpainted black = preserve source. "
           "Brush size is measured in source texture pixels."), this);
    help->setWordWrap(true);
    layout->addWidget(help);

    m_canvas = new RegionMaskCanvas(source, initialMask, this);
    layout->addWidget(m_canvas, 1);

    auto *controls = new QHBoxLayout();
    controls->addWidget(new QLabel(tr("Brush size (px)"), this));
    m_brushSize = new QSpinBox(this);
    m_brushSize->setRange(1, 2048);
    m_brushSize->setValue(32);
    controls->addWidget(m_brushSize);
    controls->addSpacing(12);
    controls->addWidget(new QLabel(tr("Mode"), this));
    m_mode = new QComboBox(this);
    m_mode->addItem(tr("Paint — convert"), true);
    m_mode->addItem(tr("Erase — preserve"), false);
    controls->addWidget(m_mode);
    m_undo = new QPushButton(tr("Undo"), this);
    m_redo = new QPushButton(tr("Redo"), this);
    m_undo->setEnabled(false);
    m_redo->setEnabled(false);
    controls->addWidget(m_undo);
    controls->addWidget(m_redo);
    controls->addStretch(1);
    layout->addLayout(controls);

    auto *buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto *cancel = new QPushButton(tr("Cancel"), this);
    auto *save = new QPushButton(tr("Save Mask As..."), this);
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);

    connect(m_brushSize, qOverload<int>(&QSpinBox::valueChanged),
            m_canvas, &RegionMaskCanvas::setBrushSize);
    connect(m_mode, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) { m_canvas->setPaintWhite(index == 0); });
    connect(m_undo, &QPushButton::clicked, m_canvas, &RegionMaskCanvas::undo);
    connect(m_redo, &QPushButton::clicked, m_canvas, &RegionMaskCanvas::redo);
    connect(m_canvas, &RegionMaskCanvas::historyChanged, this, [this](bool canUndo, bool canRedo) {
        m_undo->setEnabled(canUndo);
        m_redo->setEnabled(canRedo);
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(save, &QPushButton::clicked, this, &RegionMaskEditorDialog::saveMask);
}

QString RegionMaskEditorDialog::savedPath() const
{
    return m_savedPath;
}

void RegionMaskEditorDialog::saveMask()
{
    const QString defaultPath = QFileInfo(m_sourcePath).absolutePath() + QLatin1Char('/') +
        QFileInfo(m_sourcePath).completeBaseName() + QStringLiteral("-region-mask.png");
    QString path = QFileDialog::getSaveFileName(
        this, tr("Save Region Mask"), defaultPath, tr("PNG Image (*.png)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().compare(QStringLiteral("png"), Qt::CaseInsensitive) != 0)
        path += QStringLiteral(".png");
    const QString sourceDirectory = QFileInfo(m_sourcePath).absolutePath();
    const QString targetDirectory = QFileInfo(QFileInfo(path).absolutePath()).canonicalFilePath();
    const QString canonicalTarget = QFileInfo(path).canonicalFilePath();
    if (m_sourcePath.isEmpty() || targetDirectory.isEmpty() ||
        targetDirectory != sourceDirectory ||
        QFileInfo(path).fileName().compare(QFileInfo(m_sourcePath).fileName(), Qt::CaseInsensitive) == 0 ||
        (!canonicalTarget.isEmpty() &&
         (canonicalTarget == m_sourcePath ||
          QFileInfo(canonicalTarget).absolutePath() != sourceDirectory))) {
        QMessageBox::warning(this, tr("Unsafe Mask Destination"),
            tr("Save a new PNG mask beside the Base Color image. The source texture must never be overwritten."));
        return;
    }
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) ||
        !m_canvas->maskImage().save(&output, "PNG") || !output.commit()) {
        output.cancelWriting();
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("The region mask could not be saved atomically as PNG."));
        return;
    }
    m_savedPath = QFileInfo(path).canonicalFilePath();
    if (m_savedPath.isEmpty()) {
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("The saved region mask path could not be resolved."));
        return;
    }
    accept();
}
