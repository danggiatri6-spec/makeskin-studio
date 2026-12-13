#pragma once

#include <QDialog>
#include <QImage>
#include <QRectF>
#include <QVector>
#include <QWidget>
#include <QPoint>

class QLabel;
class QComboBox;
class QSpinBox;
class QPushButton;
class QMouseEvent;
class QPaintEvent;

class RegionMaskCanvas final : public QWidget
{
    Q_OBJECT
public:
    explicit RegionMaskCanvas(const QImage &source, const QImage &mask,
                              QWidget *parent = nullptr);
    QImage maskImage() const;
    void setBrushSize(int pixels);
    void setPaintWhite(bool enabled);
    void setBrushHardness(int percent);
    void setBrushOpacity(int percent);
    void fillMask(bool white);
    void undo();
    void redo();
    bool canUndo() const noexcept;
    bool canRedo() const noexcept;

signals:
    void historyChanged(bool canUndo, bool canRedo);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF imageRect() const;
    QPoint imagePoint(const QPoint &widgetPoint) const;
    void beginStroke(const QPoint &point);
    void continueStroke(const QPoint &point);
    void paintDab(const QPointF &point);
    void paintSegment(const QPoint &from, const QPoint &to);
    void pushUndo();

    QImage m_source;
    QImage m_mask;
    QVector<QImage> m_undo;
    QVector<QImage> m_redo;
    QPoint m_lastPoint;
    int m_brushSize = 32;
    int m_brushHardness = 80;
    int m_brushOpacity = 100;
    bool m_paintWhite = true;
    bool m_drawing = false;
};

class RegionMaskEditorDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit RegionMaskEditorDialog(const QImage &source,
                                    const QImage &initialMask = QImage(),
                                    const QString &sourcePath = QString(),
                                    QWidget *parent = nullptr);
    QString savedPath() const;

private:
    void saveMask();

    RegionMaskCanvas *m_canvas = nullptr;
    QSpinBox *m_brushSize = nullptr;
    QSpinBox *m_brushHardness = nullptr;
    QSpinBox *m_brushOpacity = nullptr;
    QComboBox *m_mode = nullptr;
    QPushButton *m_undo = nullptr;
    QPushButton *m_redo = nullptr;
    QPushButton *m_fillBlack = nullptr;
    QPushButton *m_fillWhite = nullptr;
    QString m_savedPath;
    QString m_sourcePath;
};
