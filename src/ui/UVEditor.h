#pragma once
#include <QGraphicsView>
#include <QImage>
#include <QList>
#include <QSize>
#include <QRectF>
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QGraphicsScene;
class QWheelEvent;
class QResizeEvent;
class UVEditor final : public QGraphicsView
{
    Q_OBJECT
public:
    explicit UVEditor(QWidget *parent = nullptr);
    bool setBaseTexture(const QString &path);
    bool setUvGuideImage(const QString &path);
    bool setUvGuideImage(const QImage &image);
    void setUvGuideVisible(bool visible);
    bool uvGuideVisible() const;
    QSize baseTextureSize() const;
    QImage baseTextureImage() const;
    QImage featureMappingBaseImage() const;
    void setFeatureCompositeImage(const QImage &image);
    void clearFeatureComposite();
    QImage selectedPhotoLayerImage() const;
    void setFeatureOverlayRect(const QRectF &normalizedRect);
    void clearFeatureOverlay();
    bool addPhotoLayer(const QString &path);
    QImage compositeImage() const;
    bool hasSelectedPhotoLayer() const;
    qreal selectedLayerScalePercent() const;
    qreal selectedLayerRotation() const;
    int selectedLayerOpacityPercent() const;
    int selectedLayerMaskShape() const;
    int selectedLayerFeather() const;
    void setSelectedLayerMask(int shape, int featherPixels);
    int selectedLayerIndex() const;
    int photoLayerCount() const;
    QString photoLayerName(int index) const;
    bool photoLayerVisible(int index) const;
    bool photoLayerLocked(int index) const;
    void selectPhotoLayer(int index);
    void setPhotoLayerVisible(int index, bool visible);
    void setPhotoLayerLocked(int index, bool locked);
    void movePhotoLayer(int index, int direction);
    void setSelectedLayerTransform(qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    void resetSelectedPhotoLayer();
signals:
    void compositeChanged(const QImage &image);
    void selectedLayerChanged(bool hasLayer, qreal scalePercent, qreal rotationDegrees, int opacityPercent);
    void layerListChanged();
    void layerSelectionChanged(int index);
protected:
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private:
    QGraphicsPixmapItem *selectedPhotoLayer() const;
    void updateLayerStack();
    void updateUvGuideItem();
    void updateComposite();
    void emitSelectedLayerChanged();
    QGraphicsScene *m_scene = nullptr;
    QGraphicsPixmapItem *m_baseItem = nullptr;
    QGraphicsPixmapItem *m_uvGuideItem = nullptr;
    QGraphicsRectItem *m_featureOverlayItem = nullptr;
    QImage m_uvGuideImage;
    bool m_uvGuideVisible = true;
    QList<QGraphicsPixmapItem *> m_photoLayers;
    QImage m_baseImage;
    QImage m_featureCompositeImage;
    qreal m_zoom = 1.0;
};
