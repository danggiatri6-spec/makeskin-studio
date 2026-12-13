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
#include <QRadialGradient>
#include <QPaintEvent>
#include <QPen>
#include <QPushButton>
#include <QSaveFile>
#include <QtMath>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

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

void RegionMaskCanvas::setBrushHardness(int percent)
{
    m_brushHardness = qBound(0, percent, 100);
}

void RegionMaskCanvas::setBrushOpacity(int percent)
{
    m_brushOpacity = qBound(0, percent, 100);
}

void RegionMaskCanvas::fillMask(bool white)
{
    if (m_mask.isNull()) return;
    pushUndo();
    m_mask.fill(white ? Qt::white : Qt::black);
    update();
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

void RegionMaskCanvas::paintDab(const QPointF &point)
{
    // Paint in image-pixel space rather than relying on QPainter's ellipse
    // rasterization. This makes sub-pixel centers, 1px brushes and feathered
    // edges deterministic across Qt raster backends and headless CI.
    const qreal radius = qMax(0.5, m_brushSize / 2.0);
    const qreal innerRadius = radius * (m_brushHardness / 100.0);
    const qreal opacity = qBound(0, m_brushOpacity, 100) / 100.0;
    const int target = m_paintWhite ? 255 : 0;

    const int left = qMax(0, qFloor(point.x() - radius - 0.5));
    const int top = qMax(0, qFloor(point.y() - radius - 0.5));
    const int right = qMin(m_mask.width() - 1, qCeil(point.x() + radius - 0.5));
    const int bottom = qMin(m_mask.height() - 1, qCeil(point.y() + radius - 0.5));

    for (int y = top; y <= bottom; ++y) {
        auto *line = reinterpret_cast<QRgb *>(m_mask.scanLine(y));
        for (int x = left; x <= right; ++x) {
            const qreal dx = (x + 0.5) - (point.x() + 0.5);
            const qreal dy = (y + 0.5) - (point.y() + 0.5);
            const qreal distance = std::sqrt(dx * dx + dy * dy);
            if (distance >= radius) continue;

            qreal falloff = 1.0;
            if (distance > innerRadius) {
                const qreal featherWidth = radius - innerRadius;
                falloff = featherWidth > 0.0
                    ? (radius - distance) / featherWidth : 0.0;
            }
            const int alpha = qBound(0, qRound(255.0 * opacity * falloff), 255);
            if (alpha == 0) continue;

            const int current = qGray(line[x]);
            const int blended = (target * alpha + current * (255 - alpha) + 127) / 255;
            line[x] = qRgba(blended, blended, blended, 255);
        }
    }
}

void RegionMaskCanvas::paintSegment(const QPoint &from, const QPoint &to)
{
    const qreal dx = to.x() - from.x();
    const qreal dy = to.y() - from.y();
    const qreal distance = std::sqrt(dx * dx + dy * dy);
    const qreal spacing = qMax(1.0, m_brushSize * 0.2);
    const int steps = qMax(1, qCeil(distance / spacing));
    for (int i = 0; i <= steps; ++i) {
        const qreal t = static_cast<qreal>(i) / steps;
        paintDab(QPointF(from.x() + dx * t, from.y() + dy * t));
    }
}

void RegionMaskCanvas::beginStroke(const QPoint &point)
{
    pushUndo();
    m_drawing = true;
    m_lastPoint = point;
    paintDab(point);
    update();
}

void RegionMaskCanvas::continueStroke(const QPoint &point)
{
    if (!m_drawing || point == m_lastPoint) return;
    paintSegment(m_lastPoint, point);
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
           "Red overlay / white mask = convert; black = preserve source. "
           "Adjust brush size, hardness and opacity; use Fill to set the entire mask."), this);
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
    controls->addWidget(new QLabel(tr("Hardness (%)"), this));
    m_brushHardness = new QSpinBox(this);
    m_brushHardness->setRange(0, 100);
    m_brushHardness->setValue(80);
    controls->addWidget(m_brushHardness);
    controls->addWidget(new QLabel(tr("Opacity (%)"), this));
    m_brushOpacity = new QSpinBox(this);
    m_brushOpacity->setRange(0, 100);
    m_brushOpacity->setValue(100);
    controls->addWidget(m_brushOpacity);
    controls->addSpacing(12);
    controls->addWidget(new QLabel(tr("Mode"), this));
    m_mode = new QComboBox(this);
    m_mode->addItem(tr("Paint — convert"), true);
    m_mode->addItem(tr("Erase — preserve"), false);
    controls->addWidget(m_mode);
    layout->addLayout(controls);

    auto *actions = new QHBoxLayout();
    m_undo = new QPushButton(tr("Undo"), this);
    m_redo = new QPushButton(tr("Redo"), this);
    m_undo->setEnabled(false);
    m_redo->setEnabled(false);
    actions->addWidget(m_undo);
    actions->addWidget(m_redo);
    m_fillBlack = new QPushButton(tr("Fill: Preserve"), this);
    m_fillWhite = new QPushButton(tr("Fill: Convert"), this);
    actions->addWidget(m_fillBlack);
    actions->addWidget(m_fillWhite);
    actions->addStretch(1);
    layout->addLayout(actions);

    auto *buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto *cancel = new QPushButton(tr("Cancel"), this);
    auto *save = new QPushButton(tr("Save Mask As..."), this);
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);

    connect(m_brushSize, qOverload<int>(&QSpinBox::valueChanged),
            m_canvas, &RegionMaskCanvas::setBrushSize);
    connect(m_brushHardness, qOverload<int>(&QSpinBox::valueChanged),
            m_canvas, &RegionMaskCanvas::setBrushHardness);
    connect(m_brushOpacity, qOverload<int>(&QSpinBox::valueChanged),
            m_canvas, &RegionMaskCanvas::setBrushOpacity);
    connect(m_fillBlack, &QPushButton::clicked, this,
            [this]() { m_canvas->fillMask(false); });
    connect(m_fillWhite, &QPushButton::clicked, this,
            [this]() { m_canvas->fillMask(true); });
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
