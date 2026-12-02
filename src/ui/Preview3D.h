#pragma once

#include <QImage>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include <QOpenGLWidget>
#include <QPoint>
#include <QVector>
#include <QVector3D>
#include <QHash>
#include <memory>

class QMouseEvent;
class QWheelEvent;

class Preview3D final : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    explicit Preview3D(QWidget *parent = nullptr);
    ~Preview3D() override;

    bool loadObjMesh(const QString &path, QString *error = nullptr);
    bool loadMorphTarget(const QString &path, QString *error = nullptr);
    bool loadMorphTargetPair(const QString &channelId, const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    bool loadMorphTargetPair(const QString &channelId, const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    bool loadMuscleTargetPair(const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    void setMorphWeight(float weight);
    void setMorphChannelWeight(const QString &channelId, float weight);
    void setMorphChannelWeight(const QString &channelId, float weight);
    QString morphTargetName() const { return m_morphTargetName; }
    bool hasMesh() const { return !m_vertices.isEmpty(); }

public slots:
    void setPreviewImage(const QImage &image);

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    struct MorphChannel {
        QString label;
        QHash<int, QVector3D> lowDeltas;
        QHash<int, QVector3D> highDeltas;
        float weight = 0.5f;
    };

    struct MorphChannel {
        QString label;
        QHash<int, QVector3D> lowDeltas;
        QHash<int, QVector3D> highDeltas;
        float weight = 0.5f;
    };

    struct Vertex {
        float px, py, pz;
        float nx, ny, nz;
        float u, v;
        int sourcePosition = -1;
    };

    bool uploadMesh();
    void applyMorphWeight();
    void uploadTexture();
    void releaseGLResources();

    QVector<Vertex> m_vertices;
    QVector<Vertex> m_baseVertices;
    QVector<QVector3D> m_sourcePositions;
    QHash<int, QVector3D> m_morphDeltas;
    QHash<QString, MorphChannel> m_morphChannels;
    QString m_morphTargetName;
    float m_morphWeight = 0.0f;
    QVector<quint32> m_indices;
    QImage m_previewImage;
    QString m_meshName;
    QString m_meshBaseMesh;
    QOpenGLShaderProgram m_program;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vertexBuffer{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer m_indexBuffer{QOpenGLBuffer::IndexBuffer};
    GLuint m_texture = 0;
    bool m_glReady = false;
    QVector3D m_center;
    float m_modelScale = 1.0f;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    float m_distance = 3.0f;
    QPoint m_lastMouse;
};
