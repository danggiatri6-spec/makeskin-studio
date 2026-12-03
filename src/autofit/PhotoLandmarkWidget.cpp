#include "PhotoLandmarkWidget.h"

#include <QComboBox>
#include <QBrush>
#include <QPainter>
#include <QFileDialog>
#include <QGraphicsEllipseItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPen>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace makeskin::autofit {

LandmarkGraphicsView::LandmarkGraphicsView(QWidget *parent)
    : QGraphicsView(parent)
{
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setBackgroundBrush(QColor(35, 38, 43));
    setMinimumSize(320, 360);
}

void LandmarkGraphicsView::setFitItem(QGraphicsItem *item)
{
    m_fitItem = item;
    if (m_fitItem)
        fitInView(m_fitItem, Qt::KeepAspectRatio);
}

void LandmarkGraphicsView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit scenePointClicked(mapToScene(event->position().toPoint()));
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void LandmarkGraphicsView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_fitItem)
        fitInView(m_fitItem, Qt::KeepAspectRatio);
}

PhotoLandmarkWidget::PhotoLandmarkWidget(QWidget *parent)
    : QWidget(parent)
{
    m_scene = new QGraphicsScene(this);
    m_view = new LandmarkGraphicsView(this);
    m_view->setScene(m_scene);

    auto *openButton = new QPushButton(tr("Open photo…"), this);
    m_landmarkSelector = new QComboBox(this);
    m_removeButton = new QPushButton(tr("Remove selected point"), this);
    m_clearButton = new QPushButton(tr("Clear all points"), this);
    m_statusLabel = new QLabel(tr("Open a photo, select a landmark, then click its position."), this);
    m_statusLabel->setWordWrap(true);

    auto *toolbar = new QHBoxLayout;
    toolbar->addWidget(openButton);
    toolbar->addWidget(m_landmarkSelector, 1);
    toolbar->addWidget(m_removeButton);
    toolbar->addWidget(m_clearButton);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(toolbar);
    layout->addWidget(m_view, 1);
    layout->addWidget(m_statusLabel);
    setLayout(layout);

    connect(openButton, &QPushButton::clicked, this, &PhotoLandmarkWidget::openImage);
    connect(m_view, &LandmarkGraphicsView::scenePointClicked,
            this, &PhotoLandmarkWidget::recordCurrentLandmark);
    connect(m_landmarkSelector, &QComboBox::currentTextChanged,
            this, &PhotoLandmarkWidget::updateStatus);
    connect(m_removeButton, &QPushButton::clicked,
            this, &PhotoLandmarkWidget::removeCurrentLandmark);
    connect(m_clearButton, &QPushButton::clicked,
            this, &PhotoLandmarkWidget::clearLandmarks);

    setLandmarkNames({
        tr("Top of head"), tr("Chin"), tr("Left shoulder"), tr("Right shoulder"),
        tr("Left waist"), tr("Right waist"), tr("Left hip"), tr("Right hip"),
        tr("Left knee"), tr("Right knee"), tr("Left ankle"), tr("Right ankle")
    });
    m_removeButton->setEnabled(false);
    m_clearButton->setEnabled(false);
}

void PhotoLandmarkWidget::setLandmarkNames(const QStringList &names)
{
    QList<LandmarkDefinition> definitions;
    definitions.reserve(names.size());
    for (const QString &name : names)
        definitions.append({name, name});
    setLandmarkDefinitions(definitions);
}

void PhotoLandmarkWidget::setLandmarkDefinitions(
    const QList<LandmarkDefinition> &definitions)
{
    const QString previousId = m_landmarkSelector->currentData().toString();
    m_landmarkLabels.clear();
    m_landmarkNames.clear();
    m_landmarkSelector->clear();
    for (const LandmarkDefinition &definition : definitions) {
        if (definition.id.isEmpty() || definition.label.isEmpty())
            continue;
        m_landmarkLabels.insert(definition.id, definition.label);
        m_landmarkNames.append(definition.label);
        m_landmarkSelector->addItem(definition.label, definition.id);
    }
    const int previousIndex = m_landmarkSelector->findData(previousId);
    if (previousIndex >= 0)
        m_landmarkSelector->setCurrentIndex(previousIndex);
    updateStatus();
}

bool PhotoLandmarkWidget::setImagePath(const QString &path)
{
    QPixmap pixmap(path);
    if (pixmap.isNull())
        return false;

    m_scene->clear();
    m_markerItems.clear();
    m_imagePath = path;
    m_imageItem = m_scene->addPixmap(pixmap);
    m_imageItem->setZValue(0.0);
    m_scene->setSceneRect(m_imageItem->boundingRect());
    m_view->setFitItem(m_imageItem);
    redrawMarkers();
    updateStatus();
    return true;
}

QSize PhotoLandmarkWidget::imagePixelSize() const
{
    return m_imageItem ? m_imageItem->pixmap().size() : QSize();
}

void PhotoLandmarkWidget::setNormalizedLandmarks(
    const QMap<QString, QPointF> &landmarks)
{
    m_landmarks.clear();
    for (auto it = landmarks.cbegin(); it != landmarks.cend(); ++it) {
        const QPointF p = it.value();
        if (std::isfinite(p.x()) && std::isfinite(p.y()) &&
            p.x() >= 0.0 && p.x() <= 1.0 && p.y() >= 0.0 && p.y() <= 1.0) {
            m_landmarks.insert(it.key(), p);
        }
    }
    redrawMarkers();
    updateStatus();
    emit landmarksChanged();
}

void PhotoLandmarkWidget::openImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open reference photo"), QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All files (*)"));
    if (path.isEmpty())
        return;
    if (!setImagePath(path)) {
        m_statusLabel->setText(tr("The selected image could not be opened."));
        return;
    }
    m_landmarks.clear();
    redrawMarkers();
    updateStatus();
    emit landmarksChanged();
}

void PhotoLandmarkWidget::recordCurrentLandmark(const QPointF &scenePoint)
{
    const QString landmarkId = m_landmarkSelector->currentData().toString();
    if (!m_imageItem || landmarkId.isEmpty())
        return;

    const QRectF bounds = m_imageItem->boundingRect();
    if (!bounds.contains(scenePoint))
        return;

    const QPointF normalized(
        std::clamp((scenePoint.x() - bounds.left()) / bounds.width(), 0.0, 1.0),
        std::clamp((scenePoint.y() - bounds.top()) / bounds.height(), 0.0, 1.0));
    m_landmarks.insert(landmarkId, normalized);
    redrawMarkers();
    updateStatus();
    emit landmarksChanged();
}

void PhotoLandmarkWidget::removeCurrentLandmark()
{
    const QString key = m_landmarkSelector->currentData().toString();
    if (m_landmarks.remove(key) > 0) {
        redrawMarkers();
        updateStatus();
        emit landmarksChanged();
    }
}

void PhotoLandmarkWidget::clearLandmarks()
{
    if (m_landmarks.isEmpty())
        return;
    m_landmarks.clear();
    redrawMarkers();
    updateStatus();
    emit landmarksChanged();
}

void PhotoLandmarkWidget::updateStatus()
{
    const QString selected = m_landmarkSelector->currentData().toString();
    const bool selectedExists = m_landmarks.contains(selected);
    m_removeButton->setEnabled(selectedExists);
    m_clearButton->setEnabled(!m_landmarks.isEmpty());
    m_statusLabel->setText(
        tr("%1 of %2 landmarks marked. Select a landmark and click its location. "
           "Clicking the same landmark again replaces its point.")
            .arg(m_landmarks.size())
            .arg(m_landmarkNames.size()));
}

void PhotoLandmarkWidget::redrawMarkers()
{
    for (QGraphicsItem *item : m_markerItems) {
        m_scene->removeItem(item);
        delete item;
    }
    m_markerItems.clear();
    if (!m_imageItem)
        return;

    const QRectF bounds = m_imageItem->boundingRect();
    for (auto it = m_landmarks.cbegin(); it != m_landmarks.cend(); ++it) {
        const QPointF p(bounds.left() + it.value().x() * bounds.width(),
                        bounds.top() + it.value().y() * bounds.height());
        auto *dot = m_scene->addEllipse(
            p.x() - 5.0, p.y() - 5.0, 10.0, 10.0,
            QPen(QColor(255, 210, 65), 2.0), QBrush(QColor(20, 20, 20, 150)));
        dot->setZValue(10.0);
        auto *label = m_scene->addSimpleText(m_landmarkLabels.value(it.key(), it.key()));
        label->setBrush(QColor(255, 245, 190));
        label->setPos(p.x() + 7.0, p.y() + 5.0);
        label->setZValue(11.0);
        m_markerItems.append(dot);
        m_markerItems.append(label);
    }
}

} // namespace makeskin::autofit
