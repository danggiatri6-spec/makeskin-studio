#include "UVEditor.h"
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QPen>
#include <QBrush>
#include <QSignalBlocker>
#include <QGraphicsScene>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QFrame>
#include <QVariant>
#include <QFileInfo>
#include <QtMath>
#include <limits>

namespace {
constexpr int OriginalScaleData = 0;
constexpr int OriginalPositionData = 1;
constexpr int LayerNameData = 2;
constexpr int LayerLockedData = 3;
constexpr int LayerMaskShapeData = 4; // 0 = none, 1 = ellipse
constexpr int LayerFeatherData = 5;
}

UVEditor::UVEditor(QWidget *parent)
    : QGraphicsView(parent), m_scene(new QGraphicsScene(this))
{
    setScene(m_scene);
    setBackgroundBrush(QColor(38, 42, 48));
    setRenderHint(QPainter::Antialiasing);
    setRenderHint(QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setFrameShape(QFrame::StyledPanel);
    connect(m_scene, &QGraphicsScene::changed, this,
            [this](const QList<QRectF> &) { updateComposite(); });
    connect(m_scene, &QGraphicsScene::selectionChanged,
            this, &UVEditor::emitSelectedLayerChanged);
}

bool UVEditor::setBaseTexture(const QString &path)
{
    QImage image(path);
    if (image.isNull()) return false;
    m_baseImage = image.convertToFormat(QImage::Format_ARGB32);
    m_featureCompositeImage = QImage();
    m_previousFeatureCompositeImage = QImage();
    m_uvGuideItem = nullptr; // QGraphicsScene::clear() owns and deletes scene items.
    m_featureOverlayItem = nullptr;
    m_selectionRectItem = nullptr;
    m_selectionMode = SelectionMode::None;
    m_scene->clear();
    m_photoLayers.clear();
    m_baseItem = m_scene->addPixmap(QPixmap::fromImage(m_baseImage));
    m_baseItem->setZValue(0);
    updateUvGuideItem();
    m_scene->setSceneRect(m_baseItem->boundingRect());
    m_zoom = 1.0;
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    emitSelectedLayerChanged();
    emit layerListChanged();
    emit layerSelectionChanged(-1);
    updateComposite();
    return true;
}

bool UVEditor::setUvGuideImage(const QString &path)
{
    return setUvGuideImage(QImage(path));
}

bool UVEditor::setUvGuideImage(const QImage &image)
{
    if (image.isNull()) return false;
    m_uvGuideImage = image.convertToFormat(QImage::Format_ARGB32);
    updateUvGuideItem();
    viewport()->update();
    return true;
}

void UVEditor::setUvGuideVisible(bool visible)
{
    m_uvGuideVisible = visible;
    if (m_uvGuideItem) m_uvGuideItem->setVisible(visible);
    viewport()->update();
}

bool UVEditor::uvGuideVisible() const { return m_uvGuideVisible; }

QSize UVEditor::baseTextureSize() const { return m_baseImage.size(); }
QImage UVEditor::baseTextureImage() const { return m_baseImage.copy(); }
QImage UVEditor::featureMappingBaseImage() const
{
    return m_featureCompositeImage.isNull() ? m_baseImage.copy() : m_featureCompositeImage.copy();
}
void UVEditor::setFeatureCompositeImage(const QImage &image)
{
    if (image.isNull() || image.size() != m_baseImage.size()) return;
    m_previousFeatureCompositeImage = m_featureCompositeImage.isNull()
        ? m_baseImage.copy() : m_featureCompositeImage.copy();
    m_featureCompositeImage = image.convertToFormat(QImage::Format_ARGB32);
    updateComposite();
}
void UVEditor::clearFeatureComposite()
{
    if (m_featureCompositeImage.isNull()) {
        m_previousFeatureCompositeImage = QImage();
        return;
    }
    m_featureCompositeImage = QImage();
    m_previousFeatureCompositeImage = QImage();
    updateComposite();
}
bool UVEditor::undoFeatureComposite()
{
    if (m_previousFeatureCompositeImage.isNull()) return false;
    m_featureCompositeImage = m_previousFeatureCompositeImage;
    m_previousFeatureCompositeImage = QImage();
    updateComposite();
    return true;
}
QImage UVEditor::selectedPhotoLayerImage() const
{
    const auto *item = selectedPhotoLayer();
    return item ? item->pixmap().toImage() : QImage();
}
void UVEditor::setFeatureOverlayRect(const QRectF &normalizedRect)
{
    const QSignalBlocker sceneSignals(m_scene);
    clearFeatureOverlay();
    if (m_baseImage.isNull() || !normalizedRect.isValid() || normalizedRect.isEmpty() ||
        normalizedRect.left() < 0.0 || normalizedRect.top() < 0.0 ||
        normalizedRect.right() > 1.0 || normalizedRect.bottom() > 1.0) return;
    m_featureOverlayItem = m_scene->addRect(
        QRectF(normalizedRect.x() * m_baseImage.width(), normalizedRect.y() * m_baseImage.height(),
               normalizedRect.width() * m_baseImage.width(), normalizedRect.height() * m_baseImage.height()),
        QPen(QColor(255, 190, 40), 2.0, Qt::DashLine), QBrush(Qt::NoBrush));
    m_featureOverlayItem->setZValue(200000.0);
    m_featureOverlayItem->setAcceptedMouseButtons(Qt::NoButton);
}
void UVEditor::clearFeatureOverlay()
{
    const QSignalBlocker sceneSignals(m_scene);
    if (!m_featureOverlayItem) return;
    m_scene->removeItem(m_featureOverlayItem);
    delete m_featureOverlayItem;
    m_featureOverlayItem = nullptr;
}

void UVEditor::updateUvGuideItem()
{
    if (m_uvGuideItem) {
        m_scene->removeItem(m_uvGuideItem);
        delete m_uvGuideItem;
        m_uvGuideItem = nullptr;
    }
    if (m_uvGuideImage.isNull() || m_baseImage.isNull()) return;

    // Scale the transparent guide to the active atlas dimensions. Alpha is
    // preserved; this item belongs only to the display scene, never the export composite.
    const QImage aligned = m_uvGuideImage.size() == m_baseImage.size()
        ? m_uvGuideImage
        : m_uvGuideImage.scaled(m_baseImage.size(), Qt::IgnoreAspectRatio,
                                Qt::SmoothTransformation);
    m_uvGuideItem = m_scene->addPixmap(QPixmap::fromImage(aligned));
    m_uvGuideItem->setPos(0, 0);
    m_uvGuideItem->setZValue(100000.0);
    m_uvGuideItem->setOpacity(0.70);
    m_uvGuideItem->setFlag(QGraphicsItem::ItemIsSelectable, false);
    m_uvGuideItem->setFlag(QGraphicsItem::ItemIsMovable, false);
    m_uvGuideItem->setAcceptedMouseButtons(Qt::NoButton);
    m_uvGuideItem->setVisible(m_uvGuideVisible);
}

bool UVEditor::addPhotoLayer(const QString &path)
{
    if (m_baseImage.isNull()) return false;
    QImage image(path);
    if (image.isNull()) return false;
    auto *item = m_scene->addPixmap(QPixmap::fromImage(image));
    item->setZValue(10 + m_photoLayers.size());
    item->setOpacity(0.85);
    item->setFlag(QGraphicsItem::ItemIsSelectable, true);
    item->setFlag(QGraphicsItem::ItemIsMovable, true);
    item->setTransformOriginPoint(item->boundingRect().center());
    item->setToolTip(tr("Photo layer — drag to move; use layer controls to transform."));
    const qreal factor = qMin(1.0, 0.45 * m_baseImage.width() / qMax(1, image.width()));
    const QPointF initialPos((m_baseImage.width() - image.width() * factor) / 2.0,
                             (m_baseImage.height() - image.height() * factor) / 2.0);
    item->setScale(factor);
    item->setPos(initialPos);
    item->setData(OriginalScaleData, factor);
    item->setData(OriginalPositionData, initialPos);
    item->setData(LayerNameData, QFileInfo(path).fileName());
    item->setData(LayerLockedData, false);
    item->setData(LayerMaskShapeData, 0);
    item->setData(LayerFeatherData, 24);
    m_photoLayers.append(item);
    m_scene->clearSelection();
    item->setSelected(true);
    emitSelectedLayerChanged();
    emit layerListChanged();
    emit layerSelectionChanged(selectedLayerIndex());
    updateComposite();
    return true;
}

QGraphicsPixmapItem *UVEditor::selectedPhotoLayer() const
{
    const auto selected = m_scene->selectedItems();
    for (QGraphicsItem *item : selected) {
        auto *pixmapItem = qgraphicsitem_cast<QGraphicsPixmapItem *>(item);
        if (m_photoLayers.contains(pixmapItem)) return pixmapItem;
    }
    return nullptr;
}

bool UVEditor::hasSelectedPhotoLayer() const { return selectedPhotoLayer() != nullptr; }

int UVEditor::selectedLayerIndex() const
{
    auto *item = selectedPhotoLayer();
    return item ? m_photoLayers.indexOf(item) : -1;
}

int UVEditor::photoLayerCount() const { return m_photoLayers.size(); }

QString UVEditor::photoLayerName(int index) const
{
    return index >= 0 && index < m_photoLayers.size()
        ? m_photoLayers.at(index)->data(LayerNameData).toString() : QString();
}

bool UVEditor::photoLayerVisible(int index) const
{
    return index >= 0 && index < m_photoLayers.size() && m_photoLayers.at(index)->isVisible();
}

bool UVEditor::photoLayerLocked(int index) const
{
    return index >= 0 && index < m_photoLayers.size()
        && m_photoLayers.at(index)->data(LayerLockedData).toBool();
}

void UVEditor::selectPhotoLayer(int index)
{
    if (index < 0 || index >= m_photoLayers.size()) {
        m_scene->clearSelection();
        return;
    }
    auto *item = m_photoLayers.at(index);
    if (!item->isVisible()) item->setVisible(true);
    m_scene->clearSelection();
    item->setSelected(true);
    emitSelectedLayerChanged();
    emit layerSelectionChanged(index);
}

void UVEditor::setPhotoLayerVisible(int index, bool visible)
{
    if (index < 0 || index >= m_photoLayers.size()) return;
    auto *item = m_photoLayers.at(index);
    item->setVisible(visible);
    if (!visible && item->isSelected()) item->setSelected(false);
    updateComposite();
    emit layerListChanged();
    emitSelectedLayerChanged();
    emit layerSelectionChanged(selectedLayerIndex());
}

void UVEditor::setPhotoLayerLocked(int index, bool locked)
{
    if (index < 0 || index >= m_photoLayers.size()) return;
    auto *item = m_photoLayers.at(index);
    item->setData(LayerLockedData, locked);
    item->setFlag(QGraphicsItem::ItemIsMovable, !locked);
    item->setToolTip(locked ? tr("Photo layer is locked.") : tr("Photo layer — drag to move."));
    emit layerListChanged();
}

void UVEditor::movePhotoLayer(int index, int direction)
{
    const int target = index + (direction > 0 ? 1 : -1);
    if (index < 0 || index >= m_photoLayers.size()
        || target < 0 || target >= m_photoLayers.size()) return;
    m_photoLayers.swapItemsAt(index, target);
    updateLayerStack();
    selectPhotoLayer(target);
    emit layerListChanged();
    updateComposite();
}

void UVEditor::updateLayerStack()
{
    for (int i = 0; i < m_photoLayers.size(); ++i)
        m_photoLayers.at(i)->setZValue(10 + i);
}

qreal UVEditor::selectedLayerScalePercent() const
{
    const auto *item = selectedPhotoLayer();
    if (!item) return 100.0;
    const qreal original = item->data(OriginalScaleData).toReal();
    return original > 0.0 ? item->scale() / original * 100.0 : 100.0;
}

qreal UVEditor::selectedLayerRotation() const
{
    const auto *item = selectedPhotoLayer();
    return item ? item->rotation() : 0.0;
}

int UVEditor::selectedLayerOpacityPercent() const
{
    const auto *item = selectedPhotoLayer();
    return item ? qRound(item->opacity() * 100.0) : 100;
}

int UVEditor::selectedLayerMaskShape() const
{
    const auto *item = selectedPhotoLayer();
    return item ? item->data(LayerMaskShapeData).toInt() : 0;
}

int UVEditor::selectedLayerFeather() const
{
    const auto *item = selectedPhotoLayer();
    return item ? item->data(LayerFeatherData).toInt() : 24;
}

void UVEditor::setSelectedLayerMask(int shape, int featherPixels)
{
    auto *item = selectedPhotoLayer();
    if (!item) return;
    item->setData(LayerMaskShapeData, qBound(0, shape, 1));
    item->setData(LayerFeatherData, qBound(0, featherPixels, 128));
    updateComposite();
}

void UVEditor::setSelectedLayerTransform(qreal scalePercent, qreal rotationDegrees, int opacityPercent)
{
    auto *item = selectedPhotoLayer();
    if (!item) return;
    const qreal original = item->data(OriginalScaleData).toReal();
    if (original > 0.0)
        item->setScale(original * qBound(1.0, scalePercent, 500.0) / 100.0);
    item->setRotation(qBound(-180.0, rotationDegrees, 180.0));
    item->setOpacity(qBound(0, opacityPercent, 100) / 100.0);
    emitSelectedLayerChanged();
    updateComposite();
}

void UVEditor::resetSelectedPhotoLayer()
{
    auto *item = selectedPhotoLayer();
    if (!item) return;
    item->setScale(item->data(OriginalScaleData).toReal());
    item->setRotation(0.0);
    item->setOpacity(0.85);
    item->setPos(item->data(OriginalPositionData).toPointF());
    emitSelectedLayerChanged();
    updateComposite();
}

QImage UVEditor::compositeImage() const
{
    if (!m_featureCompositeImage.isNull()) return m_featureCompositeImage.copy();
    if (m_baseImage.isNull()) return {};
    QImage result(m_baseImage.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QPoint(0, 0), m_baseImage);
    for (const auto *item : m_photoLayers) {
        if (!item->isVisible()) continue;
        painter.save();
        painter.setOpacity(item->opacity());
        painter.setWorldTransform(item->sceneTransform());
        const int maskShape = item->data(LayerMaskShapeData).toInt();
        if (maskShape == 1) {
            // Per-layer soft elliptical alpha mask. The signed radial distance is
            // approximated in pixels so the feather width remains predictable.
            QImage masked = item->pixmap().toImage().convertToFormat(QImage::Format_ARGB32);
            const int width = masked.width();
            const int height = masked.height();
            const qreal rx = qMax(1.0, width / 2.0);
            const qreal ry = qMax(1.0, height / 2.0);
            const qreal feather = item->data(LayerFeatherData).toInt();
            const qreal featherSpan = qMax(1.0, feather * 2.0);
            for (int y = 0; y < height; ++y) {
                auto *line = reinterpret_cast<QRgb *>(masked.scanLine(y));
                const qreal ny = (y + 0.5 - ry) / ry;
                for (int x = 0; x < width; ++x) {
                    const qreal nx = (x + 0.5 - rx) / rx;
                    const qreal radial = qSqrt(nx * nx + ny * ny);
                    qreal maskAlpha = 0.0;
                    if (feather <= 0) {
                        maskAlpha = radial <= 1.0 ? 1.0 : 0.0;
                    } else {
                        const qreal signedDistance = (1.0 - radial) * qMin(rx, ry);
                        qreal t = qBound(0.0, (signedDistance + feather) / featherSpan, 1.0);
                        t = t * t * (3.0 - 2.0 * t);
                        maskAlpha = t;
                    }
                    const int alpha = qRound(qAlpha(line[x]) * maskAlpha);
                    line[x] = qRgba(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), alpha);
                }
            }
            painter.drawImage(QPointF(0, 0), masked);
        } else {
            painter.drawPixmap(QPointF(0, 0), item->pixmap());
        }
        painter.restore();
    }
    painter.end();
    return result;
}

void UVEditor::updateComposite() { emit compositeChanged(compositeImage()); }

void UVEditor::emitSelectedLayerChanged()
{
    emit selectedLayerChanged(hasSelectedPhotoLayer(), selectedLayerScalePercent(),
                              selectedLayerRotation(), selectedLayerOpacityPercent());
    emit layerSelectionChanged(selectedLayerIndex());
}


bool UVEditor::beginFeatureRegionSelection()
{
    if (m_baseImage.isNull()) return false;
    m_selectionMode = SelectionMode::UVRegion;
    if (m_selectionRectItem) {
        QSignalBlocker blocker(m_scene);
        m_scene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }
    viewport()->setCursor(Qt::CrossCursor);
    return true;
}

bool UVEditor::beginPhotoCropSelection()
{
    if (!selectedPhotoLayer()) return false;
    m_selectionMode = SelectionMode::PhotoCrop;
    if (m_selectionRectItem) {
        QSignalBlocker blocker(m_scene);
        m_scene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }
    viewport()->setCursor(Qt::CrossCursor);
    return true;
}

void UVEditor::updateSelectionRect(const QPointF &scenePoint)
{
    const QRectF rect(m_selectionStartScene, scenePoint);
    const QRectF normalized = rect.normalized();
    QSignalBlocker blocker(m_scene);
    if (!m_selectionRectItem) {
        m_selectionRectItem = m_scene->addRect(
            normalized, QPen(QColor(255, 230, 80), 2.0, Qt::DashLine), QBrush(Qt::NoBrush));
        m_selectionRectItem->setZValue(300000.0);
        m_selectionRectItem->setAcceptedMouseButtons(Qt::NoButton);
    } else {
        m_selectionRectItem->setRect(normalized);
    }
}

void UVEditor::finishSelection()
{
    if (m_selectionMode == SelectionMode::None) return;
    const auto mode = m_selectionMode;
    m_selectionMode = SelectionMode::None;
    viewport()->unsetCursor();
    if (!m_selectionRectItem) return;
    const QRectF sceneRect = m_selectionRectItem->rect().normalized();
    {
        QSignalBlocker blocker(m_scene);
        m_scene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }
    if (sceneRect.width() < 2.0 || sceneRect.height() < 2.0) return;
    if (mode == SelectionMode::UVRegion) {
        if (m_baseImage.isNull()) return;
        const QRectF normalized(sceneRect.x() / m_baseImage.width(),
                                sceneRect.y() / m_baseImage.height(),
                                sceneRect.width() / m_baseImage.width(),
                                sceneRect.height() / m_baseImage.height());
        const QRectF clipped = normalized.intersected(QRectF(0.0, 0.0, 1.0, 1.0));
        if (clipped.width() > 0.001 && clipped.height() > 0.001)
            emit featureRegionSelected(clipped);
        return;
    }
    auto *item = selectedPhotoLayer();
    if (!item) return;
    const QPointF sceneCorners[] = {sceneRect.topLeft(), sceneRect.topRight(),
                                      sceneRect.bottomLeft(), sceneRect.bottomRight()};
    qreal minX = std::numeric_limits<qreal>::max();
    qreal minY = std::numeric_limits<qreal>::max();
    qreal maxX = std::numeric_limits<qreal>::lowest();
    qreal maxY = std::numeric_limits<qreal>::lowest();
    for (const QPointF &corner : sceneCorners) {
        const QPointF local = item->mapFromScene(corner);
        minX = qMin(minX, local.x()); minY = qMin(minY, local.y());
        maxX = qMax(maxX, local.x()); maxY = qMax(maxY, local.y());
    }
    const QRectF localRect(QPointF(minX, minY), QPointF(maxX, maxY));
    const QRectF normalized(localRect.x() / item->boundingRect().width(),
                            localRect.y() / item->boundingRect().height(),
                            localRect.width() / item->boundingRect().width(),
                            localRect.height() / item->boundingRect().height());
    const QRectF clipped = normalized.intersected(QRectF(0.0, 0.0, 1.0, 1.0));
    if (clipped.width() > 0.001 && clipped.height() > 0.001)
        emit photoCropSelected(clipped);
}

void UVEditor::mousePressEvent(QMouseEvent *event)
{
    if (m_selectionMode != SelectionMode::None && event->button() == Qt::LeftButton) {
        m_selectionStartScene = mapToScene(event->pos());
        updateSelectionRect(m_selectionStartScene);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void UVEditor::mouseMoveEvent(QMouseEvent *event)
{
    if (m_selectionMode != SelectionMode::None && m_selectionRectItem) {
        updateSelectionRect(mapToScene(event->pos()));
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void UVEditor::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_selectionMode != SelectionMode::None && event->button() == Qt::LeftButton) {
        updateSelectionRect(mapToScene(event->pos()));
        finishSelection();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void UVEditor::wheelEvent(QWheelEvent *event)
{
    const qreal factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    m_zoom *= factor;
    scale(factor, factor);
    event->accept();
}

void UVEditor::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_baseItem && qFuzzyCompare(m_zoom, 1.0))
        fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
}
