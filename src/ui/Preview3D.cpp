#include "Preview3D.h"
#include <QPainter>

Preview3D::Preview3D(QWidget *parent) : QOpenGLWidget(parent)
{
    setMinimumSize(320, 320);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
}

void Preview3D::setPreviewImage(const QImage &image)
{
    m_previewImage = image;
    update();
}

void Preview3D::paintGL()
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(25, 29, 34));
    QFont heading = painter.font();
    heading.setBold(true);
    heading.setPointSize(12);
    painter.setFont(heading);
    painter.setPen(QColor(225, 230, 235));
    painter.drawText(QRect(16, 12, width() - 32, 28),
                     Qt::AlignLeft | Qt::AlignVCenter, "3D AVATAR PREVIEW");

    if (!m_previewImage.isNull()) {
        const QRect target(16, 50, width() - 32, height() - 88);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(target, m_previewImage);
        painter.setPen(QColor(180, 190, 200));
        painter.drawText(QRect(16, height() - 30, width() - 32, 20),
                         Qt::AlignCenter,
                         "Composite received — actual avatar mesh renderer is next milestone");
    } else {
        painter.setPen(QColor(180, 190, 200));
        painter.drawText(rect().adjusted(28, 48, -28, -28),
                         Qt::AlignCenter | Qt::TextWordWrap,
                         "3D avatar preview\n\n"
                         "The mesh renderer will be connected in a later milestone.\n"
                         "Load a UV texture to inspect the current 2D composite.");
    }
}
