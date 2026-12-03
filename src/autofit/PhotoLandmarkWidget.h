#pragma once

#include <QMap>
#include <QGraphicsView>
#include <QList>
#include <QPointF>
#include <QPair>
#include <QSize>
#include <QStringList>
#include <QWidget>
#include <QGraphicsView>

class QComboBox;
class QGraphicsEllipseItem;
class QGraphicsItem;
class QGraphicsPixmapItem;
class QGraphicsScene;
class QLabel;
class QPushButton;

namespace makeskin::autofit {

class LandmarkGraphicsView final : public QGraphicsView
{
    Q_OBJECT
public:
    explicit LandmarkGraphicsView(QWidget *parent = nullptr);
    void setFitItem(QGraphicsItem *item);

signals:
    void scenePointClicked(const QPointF &point);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QGraphicsItem *m_fitItem = nullptr;
};

struct LandmarkDefinition {
    QString id;
    QString label;
};

class PhotoLandmarkWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit PhotoLandmarkWidget(QWidget *parent = nullptr);

    void setLandmarkNames(const QStringList &names);
    void setLandmarkDefinitions(const QList<LandmarkDefinition> &definitions);
    bool setImagePath(const QString &path);
    QString imagePath() const { return m_imagePath; }
    QSize imagePixelSize() const;

    // Coordinates are normalized to the source image: x and y in [0, 1].
    QMap<QString, QPointF> normalizedLandmarks() const { return m_landmarks; }
    void setNormalizedLandmarks(const QMap<QString, QPointF> &landmarks);

signals:
    void landmarksChanged();

private slots:
    void openImage();
    void recordCurrentLandmark(const QPointF &scenePoint);
    void removeCurrentLandmark();
    void clearLandmarks();
    void updateStatus();

private:
    void redrawMarkers();

    LandmarkGraphicsView *m_view = nullptr;
    QGraphicsScene *m_scene = nullptr;
    QGraphicsPixmapItem *m_imageItem = nullptr;
    QComboBox *m_landmarkSelector = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPushButton *m_removeButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QString m_imagePath;
    QStringList m_landmarkNames;
    QMap<QString, QString> m_landmarkLabels;
    QMap<QString, QPointF> m_landmarks;
    QList<QGraphicsItem *> m_markerItems;
};

} // namespace makeskin::autofit
