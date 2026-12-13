#include "ui/RegionMaskEditorDialog.h"

#include <QApplication>
#include <QMouseEvent>
#include <QDebug>

#define CHECK(condition) do { \
    if (!(condition)) { \
        qCritical() << "CHECK failed at" << __FILE__ << __LINE__ << #condition; \
        return 1; \
    } \
} while (false)

static void stroke(RegionMaskCanvas &canvas, const QPoint &point)
{
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(point),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(point),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &release);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QImage source(16, 16, QImage::Format_RGB32);
    source.fill(Qt::gray);
    QImage initialMask(16, 16, QImage::Format_Grayscale8);
    initialMask.fill(0);

    RegionMaskCanvas canvas(source, initialMask);
    canvas.resize(160, 160);
    canvas.setBrushSize(1);
    canvas.show();
    QApplication::processEvents();

    // QWidget enforces a 520x360 minimum; use the actual displayed image center
    // instead of assuming resize(160, 160) changes the widget's effective size.
    const QPoint center(canvas.width() / 2, canvas.height() / 2);
    stroke(canvas, center);
    CHECK(qGray(canvas.maskImage().pixel(8, 8)) > 200);
    CHECK(qGray(canvas.maskImage().pixel(0, 0)) == 0);
    CHECK(canvas.canUndo());
    canvas.undo();
    CHECK(qGray(canvas.maskImage().pixel(8, 8)) == 0);
    CHECK(canvas.canRedo());
    canvas.redo();
    CHECK(qGray(canvas.maskImage().pixel(8, 8)) > 200);

    canvas.setPaintWhite(false);
    stroke(canvas, center);
    CHECK(qGray(canvas.maskImage().pixel(8, 8)) == 0);
    canvas.undo();
    CHECK(qGray(canvas.maskImage().pixel(8, 8)) > 200);

    RegionMaskCanvas soft(source, QImage());
    soft.resize(160, 160);
    soft.setBrushSize(8);
    soft.setBrushHardness(0);
    soft.setBrushOpacity(50);
    soft.show();
    QApplication::processEvents();
    const QPoint softCenter(soft.width() / 2, soft.height() / 2);
    stroke(soft, softCenter);
    const QImage feathered = soft.maskImage();
    CHECK(qGray(feathered.pixel(8, 8)) >= 100 && qGray(feathered.pixel(8, 8)) <= 155);
    CHECK(qGray(feathered.pixel(12, 8)) < 10);
    soft.fillMask(true);
    CHECK(qGray(soft.maskImage().pixel(0, 0)) == 255);
    soft.undo();
    CHECK(qGray(soft.maskImage().pixel(8, 8)) >= 100);
    soft.fillMask(false);
    CHECK(qGray(soft.maskImage().pixel(8, 8)) == 0);
    soft.undo();
    CHECK(qGray(soft.maskImage().pixel(8, 8)) >= 100);

    RegionMaskCanvas fresh(source, QImage());
    CHECK(qGray(fresh.maskImage().pixel(0, 0)) == 0);
    CHECK(fresh.maskImage().size() == source.size());
    return 0;
}
