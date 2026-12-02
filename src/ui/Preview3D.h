#pragma once
#include <QImage>
#include <QOpenGLWidget>

class Preview3D final : public QOpenGLWidget
{
    Q_OBJECT
public:
    explicit Preview3D(QWidget *parent = nullptr);

public slots:
    void setPreviewImage(const QImage &image);

protected:
    void paintGL() override;

private:
    QImage m_previewImage;
};
