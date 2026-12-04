#pragma once

#include "material/MorphTargetBlend.h"

#include <QImage>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLBuffer>
#include <QOpenGLWidget>
#include <QPoint>
#include <QVector>
#include <QStringList>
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
    bool setSeamCandidateOverlay(const QString &sourceObjPath,
                                 const QVector<QVector3D> &points,
                                 int planeAxis, float planeCoordinate,
                                 QString *error = nullptr);
    void clearSeamCandidateOverlay();
    void setSeamCandidateEditingEnabled(bool enabled);
    bool undoSeamCandidateEdit();
    bool redoSeamCandidateEdit();
    bool seamCandidateEditingEnabled() const { return m_seamEditingEnabled; }
    int renderedTriangleCount() const { return m_indices.size() / 3; }
    // Computes proxy component positions against the currently morphed basemesh.
    // This is CPU fitting only; it does not yet add the component to the GL scene.
    bool fitProxyComponent(const QString &proxyPath,
                           QVector<QVector3D> *fittedPositions,
                           QString *error = nullptr) const;
    bool loadMorphTarget(const QString &path, QString *error = nullptr);
    bool loadMorphTargetPair(const QString &channelId, const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    bool loadMorphTargetGroup(const QString &channelId, const QStringList &lowPaths, const QStringList &highPaths, const QString &label, QString *error = nullptr);
    void refreshMorphs();
    bool loadMuscleTargetPair(const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    void setMorphWeight(float weight);
    void setMorphChannelWeight(const QString &channelId, float weight);
    QString morphTargetName() const { return m_morphTargetName; }
    QStringList materialSlotNames() const { return m_materialSlotNames; }
    QStringList importedMaterialTextureNames() const { return m_importedMaterialImages.keys(); }
    bool hasMesh() const { return !m_vertices.isEmpty(); }

signals:
    void seamCandidatePointsCommitted(const QVector<QVector3D> &points);

public slots:
    void setPreviewImage(const QImage &image);
    void setMaterialPreviewImages(const QHash<QString, QImage> &images);
    void setImportedMaterialTexturesEnabled(bool enabled);

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    struct MaterialRange { QString name; int firstIndex = 0; int indexCount = 0; };

    struct Vertex {
        float px, py, pz;
        float nx, ny, nz;
        float u, v;
        int sourcePosition = -1;
    };

    bool uploadMesh();
    bool uploadSeamCandidate();
    void refreshSeamCandidateBuffer();
    int seamPointAt(const QPoint &screenPoint, float sceneDepth = 1.0f) const;
    void applyMorphWeight();
    void uploadTexture();
    void uploadMaterialTextures();
    void releaseGLResources();

    QVector<Vertex> m_vertices;
    QVector<Vertex> m_baseVertices;
    QVector<QVector3D> m_sourcePositions;
    QHash<int, QVector3D> m_morphDeltas;
    QHash<QString, makeskin::MorphTargetChannel> m_morphChannels;
    QString m_morphTargetName;
    float m_morphWeight = 0.0f;
    QVector<quint32> m_indices;
    QVector<MaterialRange> m_materialRanges;
    QStringList m_materialSlotNames;
    QImage m_previewImage;
    QHash<QString, QImage> m_materialPreviewImages;
    QHash<QString, QImage> m_importedMaterialImages;
    bool m_importedMaterialTexturesEnabled = true;
    QHash<QString, GLuint> m_materialTextures;
    QString m_meshName;
    QString m_meshPath;
    QVector<QVector3D> m_seamCandidatePoints;
    QVector<float> m_seamVertexData;
    int m_seamPlaneAxis = 1;
    float m_seamPlaneCoordinate = 0.0f;
    QString m_meshBaseMesh;
    QOpenGLShaderProgram m_program;
    QOpenGLShaderProgram m_seamProgram;
    QOpenGLVertexArrayObject m_seamVao;
    QOpenGLBuffer m_seamVertexBuffer{QOpenGLBuffer::VertexBuffer};
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vertexBuffer{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer m_indexBuffer{QOpenGLBuffer::IndexBuffer};
    GLuint m_texture = 0;
    bool m_glReady = false;
    bool m_seamGlReady = false;
    bool m_seamEditingEnabled = false;
    int m_draggedSeamPoint = -1;
    QVector<QVector3D> m_seamDragStart;
    QVector<QVector<QVector3D>> m_seamUndoStack;
    QVector<QVector<QVector3D>> m_seamRedoStack;
    QVector3D m_center;
    float m_modelScale = 1.0f;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    float m_distance = 3.0f;
    QPoint m_lastMouse;
    QVector3D m_cameraPan;
    bool m_panGesture = false;
};
