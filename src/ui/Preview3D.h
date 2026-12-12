#pragma once

#include "material/MorphTargetBlend.h"
#include "material/GarmentComponent.h"
#include "material/SkeletonDocument.h"

#include <QImage>
#include <QMatrix4x4>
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
#include <QPair>
#include <memory>
#include <vector>

class QMouseEvent;
class QWheelEvent;

class Preview3D final : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    explicit Preview3D(QWidget *parent = nullptr);
    ~Preview3D() override;

    bool loadObjMesh(const QString &path, QString *error = nullptr);
    // Exact source-position snapshot used by the avatar renderer (macro + ordinary + channel morphs).
    QVector<QVector3D> currentDeformedSourcePositions() const;
    // CPU-only fitting; requires a canonical reference OBJ to verify base vertex order/positions.
    bool fitProxyComponent(const QString &proxyPath, const QString &referenceBaseMeshPath,
                           QVector<QVector3D> *fittedPositions, QString *error = nullptr) const;
    bool createFittedGarmentComponent(const QString &proxyPath, const QString &referenceBaseMeshPath,
                                      std::unique_ptr<makeskin::GarmentComponent> *component,
                                      QString *error = nullptr) const;
    bool addFittedGarmentProxy(const QString &proxyPath, const QString &referenceBaseMeshPath,
                               QString *error = nullptr);
    void setBaseMeshBoneWeights(const makeskin::VertexBoneWeights::Groups &weights,
                                int sourceVertexCount) {
        m_baseBoneWeights = weights;
        m_baseMeshVertexCount = sourceVertexCount;
    }
    int fittedGarmentCount() const { return int(m_garments.size()); }
    bool applyGarmentBonePose(const QHash<QString, QMatrix4x4> &boneMatrices, QString *error = nullptr);
    // Resolve the loaded skeleton against the current shaped hm08 mesh, then
    // produce skinning matrices from the caller's absolute local-pose transforms.
    bool buildSkeletonSkinningMatrices(makeskin::SkeletonDocument *skeleton,
                                       const QHash<QString, QMatrix4x4> &localPose,
                                       QHash<QString, QMatrix4x4> *boneMatrices,
                                       QString *error = nullptr,
                                       float rigScaleFactor = 1.0f) const;
    bool loadMorphTarget(const QString &path, QString *error = nullptr);
    bool loadMorphTargetPair(const QString &channelId, const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    bool loadMorphTargetOneSided(const QString &channelId, const QString &path, const QString &label, QString *error = nullptr);
    bool setMacroTargetStack(const QVector<QPair<QString, float>> &targets, QString *error = nullptr);
    bool loadMuscleTargetPair(const QString &lowPath, const QString &highPath, const QString &label, QString *error = nullptr);
    void setMorphWeight(float weight);
    void setMorphChannelWeight(const QString &channelId, float weight);
    QString morphTargetName() const { return m_morphTargetName; }
    QStringList materialSlotNames() const { return m_materialSlotNames; }
    QStringList importedMaterialTextureNames() const { return m_importedMaterialImages.keys(); }
    bool hasMesh() const { return !m_vertices.isEmpty(); }
    QString meshBaseMeshName() const { return m_meshBaseMesh; }
    bool validateAgainstBaseMesh(const QString &referenceObjPath, QString *error = nullptr) const;
    void frameFace();
    void frameFullBody();
    void setFrontView();
    void setSideView();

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

    struct GarmentGpuResource {
        std::unique_ptr<makeskin::GarmentComponent> component;
        QString proxyPath;
        QString referenceBaseMeshPath;
        GLuint vao = 0;
        GLuint vertexBuffer = 0;
        GLuint indexBuffer = 0;
        QHash<QString, GLuint> textures;
    };
    bool uploadMesh();
    bool uploadGarmentResource(GarmentGpuResource *resource, bool uploadIndices);
    void releaseGarmentResource(GarmentGpuResource *resource);
    void refreshGarmentFits();
    void applyMorphWeight();
    void uploadTexture();
    void uploadMaterialTextures();
    void releaseGLResources();

    QVector<Vertex> m_vertices;
    QVector<Vertex> m_baseVertices;
    QVector<QVector3D> m_sourcePositions;
    QHash<int, QVector3D> m_morphDeltas;
    QHash<int, QVector3D> m_macroMorphDeltas;
    QHash<QString, QHash<int, QVector3D>> m_targetDeltaCache;
    QHash<QString, QString> m_targetBaseMeshCache;
    QHash<QString, int> m_targetMaxVertexCache;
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
    std::vector<std::unique_ptr<GarmentGpuResource>> m_garments;
    QHash<QString, QVector<int>> m_jointVertexGroups;
    makeskin::VertexBoneWeights::Groups m_baseBoneWeights;
    int m_baseMeshVertexCount = -1;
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
    QVector3D m_cameraPan;
    bool m_panGesture = false;
};
