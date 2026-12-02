#include "UVEditor.h"
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QFrame>
#include <QtMath>

UVEditor::UVEditor(QWidget *parent)
    : QGraphicsView(parent), m_scene(new QGraphicsScene(this))
{
    setScene(m_scene);
    setBackgroundBrush(QColor(38, 42, 48));
    setRenderHint(QPainter::Antialiasing);
    setRenderHint(QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::NoDrag); // Let movable photo items receive mouse drags.
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setFrameShape(QFrame::StyledPanel);

    // Rebuild the composite whenever a layer is moved or otherwise changes.
    connect(m_scene, &QGraphicsScene::changed, this,
            [this](const QList<QRectF> &) { updateComposite(); });
}

bool UVEditor::setBaseTexture(const QString &path)
{
    QImage image(path);
    if (image.isNull()) return false;

    m_baseImage = image.convertToFormat(QImage::Format_ARGB32);
    m_scene->clear();
    m_photoLayers.clear();
    m_baseItem = m_scene->addPixmap(QPixmap::fromImage(m_baseImage));
    m_baseItem->setZValue(0);
    m_scene->setSceneRect(m_baseItem->boundingRect());
    m_zoom = 1.0;
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    updateComposite();
    return true;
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
    item->setToolTip("Photo layer — drag to position.");
    const qreal factor = qMin(1.0, 0.45 * m_baseImage.width() / qMax(1, image.width()));
    item->setScale(factor);
    item->setPos((m_baseImage.width() - image.width() * factor) / 2.0,
                 (m_baseImage.height() - image.height() * factor) / 2.0);
    m_photoLayers.append(item);
    updateComposite();
    return true;
}

QImage UVEditor::compositeImage() const
{
    if (m_baseImage.isNull()) return {};
    QImage result(m_baseImage.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QPoint(0, 0), m_baseImage);
    for (const auto *item : m_photoLayers) {
        painter.save();
        painter.setOpacity(item->opacity());
        painter.translate(item->pos());
        painter.scale(item->scale(), item->scale());
        painter.drawPixmap(QPointF(0, 0), item->pixmap());
        painter.restore();
    }
    painter.end();
    return result;
}

void UVEditor::updateComposite()
{
    emit compositeChanged(compositeImage());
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
