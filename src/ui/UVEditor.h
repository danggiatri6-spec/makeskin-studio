#pragma once
#include <QGraphicsView>
#include <QImage>
#include <QList>
class QGraphicsPixmapItem;
class QGraphicsScene;
class QWheelEvent;
class QResizeEvent;
class UVEditor final : public QGraphicsView
{
    Q_OBJECT
public:
    explicit UVEditor(QWidget *parent = nullptr);
    bool setBaseTexture(const QString &path);
    bool addPhotoLayer(const QString &path);
    QImage compositeImage() const;
    bool hasSelectedPhotoLayer() const;
    qreal selectedLayerScalePercent() const;
    qreal selectedLayerRotation() const;
    int selectedLayerOpacityPercent() const;
    void setSelectedLayerTransform(qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    void resetSelectedPhotoLayer();
signals:
    void compositeChanged(const QImage &image);
    void selectedLayerChanged(bool hasLayer, qreal scalePercent, qreal rotationDegrees, int opacityPercent);
protected:
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private:
    QGraphicsPixmapItem *selectedPhotoLayer() const;
    void updateComposite();
    void emitSelectedLayerChanged();
    QGraphicsScene *m_scene = nullptr;
    QGraphicsPixmapItem *m_baseItem = nullptr;
    QList<QGraphicsPixmapItem *> m_photoLayers;
    QImage m_baseImage;
    qreal m_zoom = 1.0;
};
