#include "UVEditor.h"
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QFrame>
#include <QVariant>
#include <QFileInfo>
#include <QtMath>
#include <QTimer>

namespace {
constexpr int OriginalScaleData = 0;
constexpr int OriginalPositionData = 1;
constexpr int LayerNameData = 2;
constexpr int LayerLockedData = 3;
constexpr int LayerMaskShapeData = 4; // 0 = none, 1 = ellipse
constexpr int LayerFeatherData = 5;
constexpr int LayerMaskCacheData = 6; // Cached source-space alpha-masked image.
constexpr qint64 MaxCachedMaskBytes = 64LL * 1024 * 1024;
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
    m_compositeUpdateTimer.setSingleShot(true);
    m_compositeUpdateTimer.setInterval(16);
    connect(&m_compositeUpdateTimer, &QTimer::timeout, this, &UVEditor::updateComposite);
    connect(m_scene, &QGraphicsScene::changed, this,
            [this](const QList<QRectF> &) { scheduleCompositeUpdate(); });
    connect(m_scene, &QGraphicsScene::selectionChanged,
            this, &UVEditor::emitSelectedLayerChanged);
}

bool UVEditor::setBaseTexture(const QString &path)
{
    QImage image(path);
    if (image.isNull()) return false;
    m_baseImage = image.convertToFormat(QImage::Format_ARGB32);
    m_uvGuideItem = nullptr; // QGraphicsScene::clear() owns and deletes scene items.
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
    scheduleCompositeUpdate();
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
    scheduleCompositeUpdate();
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
    if (!visible) {
        // Hidden layers do not need to retain their derived mask image.
        item->setData(LayerMaskCacheData, QVariant());
        if (item->isSelected()) item->setSelected(false);
    }
    scheduleCompositeUpdate();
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
    scheduleCompositeUpdate();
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
    item->setData(LayerMaskCacheData, QVariant());
    scheduleCompositeUpdate();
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
    scheduleCompositeUpdate();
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
    scheduleCompositeUpdate();
}

QImage UVEditor::compositeImage() const
{
    if (m_baseImage.isNull()) return {};
    QImage result(m_baseImage.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QPoint(0, 0), m_baseImage);
    for (auto *item : m_photoLayers) {
        if (!item->isVisible()) continue;
        painter.save();
        painter.setOpacity(item->opacity());
        painter.setWorldTransform(item->sceneTransform());
        const int maskShape = item->data(LayerMaskShapeData).toInt();
        if (maskShape == 1) {
            // Cache the expensive source-space alpha mask. Transform, opacity and
            // layer stacking do not affect the mask and therefore reuse this image.
            QImage masked = item->data(LayerMaskCacheData).value<QImage>();
            bool cacheMask = false;
            if (masked.isNull()) {
                masked = item->pixmap().toImage().convertToFormat(QImage::Format_ARGB32);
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
                // Keep the derived cache bounded per editor. Large source images
                // are still composited correctly, but their masks remain temporary.
                qint64 cachedBytes = 0;
                for (const auto *layer : m_photoLayers) {
                    const QImage cached = layer->data(LayerMaskCacheData).value<QImage>();
                    if (!cached.isNull()) cachedBytes += cached.sizeInBytes();
                }
                cacheMask = masked.sizeInBytes() <= MaxCachedMaskBytes - cachedBytes;
                if (cacheMask)
                    item->setData(LayerMaskCacheData, masked);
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

void UVEditor::scheduleCompositeUpdate()
{
    if (!m_compositeUpdateTimer.isActive())
        m_compositeUpdateTimer.start();
}

void UVEditor::updateComposite() { emit compositeChanged(compositeImage()); }

void UVEditor::emitSelectedLayerChanged()
{
    emit selectedLayerChanged(hasSelectedPhotoLayer(), selectedLayerScalePercent(),
                              selectedLayerRotation(), selectedLayerOpacityPercent());
    emit layerSelectionChanged(selectedLayerIndex());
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
