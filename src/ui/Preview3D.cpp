#include "Preview3D.h"
#include "material/MorphTargetDocument.h"
#include "material/MhProxyDocument.h"
#include "material/MtlDocument.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QHash>
#include <QPainter>
#include <QOpenGLShader>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>
#include <QWheelEvent>
#include <QMatrix4x4>
#include <QSurfaceFormat>
#include <QDebug>
#include <cmath>
#include <cstddef>
#include <limits>

namespace {
struct ObjIndex { int p = 0; int t = 0; int n = 0; };

bool parseObjIndex(const QString &token, ObjIndex &out)
{
    const QStringList parts = token.split('/');
    bool ok = false;
    if (parts.isEmpty() || parts[0].isEmpty()) return false;
    out.p = parts[0].toInt(&ok);
    if (!ok || out.p == 0) return false;
    if (parts.size() > 1 && !parts[1].isEmpty()) {
        out.t = parts[1].toInt(&ok);
        if (!ok) return false;
    }
    if (parts.size() > 2 && !parts[2].isEmpty()) {
        out.n = parts[2].toInt(&ok);
        if (!ok) return false;
    }
    return true;
}

int resolveObjIndex(int index, int count)
{
    return index > 0 ? index - 1 : count + index;
}
}

Preview3D::Preview3D(QWidget *parent) : QOpenGLWidget(parent)
{
    // hm08 helper and joint groups are fitting/rigging guides, not visible avatar parts.
    // The default base preview is therefore body-only; real proxy parts are assembled separately.
    setMinimumSize(320, 320);
    setFocusPolicy(Qt::StrongFocus);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
}

Preview3D::~Preview3D()
{
    if (context() && m_glReady) {
        makeCurrent();
        releaseGLResources();
        doneCurrent();
    }
}

bool Preview3D::loadObjMesh(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QString("Cannot open OBJ: %1").arg(path);
        return false;
    }

    QVector<QVector3D> positions, normals;
    QString meshBaseMesh;
    QString materialLibraryReference;
    QVector<QVector2D> texcoords;
    QVector<Vertex> vertices;
    QVector<quint32> indices;
    QVector<QString> materialOrder;
    QHash<QString, QVector<quint32>> materialIndices;
    QString activeMaterial = QStringLiteral("default");
    QString activeGroup;
    // The official hm08 topology contains visible body faces plus hidden
    // helper/joint guides. Only the body group is part of the visible basemesh.
    materialOrder.append(activeMaterial);
    materialIndices.insert(activeMaterial, QVector<quint32>());
    QHash<QString, quint32> vertexMap;
    QVector3D minP(std::numeric_limits<float>::max(),
                   std::numeric_limits<float>::max(),
                   std::numeric_limits<float>::max());
    QVector3D maxP(-std::numeric_limits<float>::max(),
                   -std::numeric_limits<float>::max(),
                   -std::numeric_limits<float>::max());

    auto vertexFor = [&](const ObjIndex &idx) -> int {
        const int pi = resolveObjIndex(idx.p, positions.size());
        const int ti = idx.t == 0 ? -1 : resolveObjIndex(idx.t, texcoords.size());
        const int ni = idx.n == 0 ? -1 : resolveObjIndex(idx.n, normals.size());
        if (pi < 0 || pi >= positions.size() ||
            (ti != -1 && (ti < 0 || ti >= texcoords.size())) ||
            (ni != -1 && (ni < 0 || ni >= normals.size())))
            return -1;

        const QString key = QString("%1/%2/%3").arg(pi).arg(ti).arg(ni);
        const auto found = vertexMap.constFind(key);
        if (found != vertexMap.cend()) return int(found.value());

        const QVector3D p = positions[pi];
        const QVector2D uv = ti >= 0 ? texcoords[ti] : QVector2D();
        const QVector3D n = ni >= 0 ? normals[ni] : QVector3D();
        Vertex v{p.x(), p.y(), p.z(), n.x(), n.y(), n.z(), uv.x(), uv.y(), pi};
        const quint32 id = quint32(vertices.size());
        vertices.append(v);
        vertexMap.insert(key, id);
        return int(id);
    };

    while (!file.atEnd()) {
        const QByteArray raw = file.readLine().trimmed();
        if (raw.isEmpty()) continue;
        if (raw.startsWith('#')) {
            const QList<QByteArray> comment = raw.simplified().split(' ');
            if (comment.size() >= 3 && comment[1].compare("basemesh", Qt::CaseInsensitive) == 0)
                meshBaseMesh = QString::fromLatin1(comment[2]);
            continue;
        }
        const QList<QByteArray> values = raw.simplified().split(' ');
        if (values.isEmpty()) continue;

        if (values[0] == "v" && values.size() >= 4) {
            QVector3D p(values[1].toFloat(), values[2].toFloat(), values[3].toFloat());
            positions.append(p);
        } else if (values[0] == "vt" && values.size() >= 3) {
            texcoords.append(QVector2D(values[1].toFloat(), values[2].toFloat()));
        } else if (values[0] == "vn" && values.size() >= 4) {
            normals.append(QVector3D(values[1].toFloat(), values[2].toFloat(), values[3].toFloat()).normalized());
        } else if (values[0] == "mtllib" && raw.size() > 7) {
            materialLibraryReference = QString::fromUtf8(raw.mid(7)).trimmed();
            if (materialLibraryReference.size() >= 2 &&
                ((materialLibraryReference.startsWith('"') && materialLibraryReference.endsWith('"')) ||
                 (materialLibraryReference.startsWith('\'') && materialLibraryReference.endsWith('\''))))
                materialLibraryReference = materialLibraryReference.mid(1, materialLibraryReference.size() - 2);
        } else if (values[0] == "g" && values.size() >= 2) {
            activeGroup = QString::fromUtf8(values.mid(1).join(' ')).trimmed().toLower();
        } else if (values[0] == "usemtl" && values.size() >= 2) {
            activeMaterial = QString::fromUtf8(values.mid(1).join(' '));
            if (!materialIndices.contains(activeMaterial)) {
                materialOrder.append(activeMaterial);
                materialIndices.insert(activeMaterial, QVector<quint32>());
            }
        } else if (values[0] == "f" && values.size() >= 4) {
            // The official hm08 topology contains visible body faces plus hidden
            // helper/joint guides. Render only the body group, never helper geometry.
            const bool fullHm08 = meshBaseMesh.compare(QStringLiteral("hm08"), Qt::CaseInsensitive) == 0
                && positions.size() == 19158;
            if (fullHm08 && activeGroup != QStringLiteral("body")) continue;
            QVector<quint32> polygon;
            for (int i = 1; i < values.size(); ++i) {
                if (values[i].startsWith('#')) break;
                ObjIndex idx;
                if (!parseObjIndex(QString::fromLatin1(values[i]), idx)) {
                    if (error) *error = "Malformed OBJ face index.";
                    return false;
                }
                const int vertex = vertexFor(idx);
                if (vertex < 0) {
                    if (error) *error = "OBJ face references an out-of-range vertex, UV or normal.";
                    return false;
                }
                polygon.append(quint32(vertex));
            }
            for (int i = 1; i + 1 < polygon.size(); ++i) {
                materialIndices[activeMaterial].append(polygon[0]);
                materialIndices[activeMaterial].append(polygon[i]);
                materialIndices[activeMaterial].append(polygon[i + 1]);
            }
        }
    }

    if (positions.isEmpty() || vertices.isEmpty()) {
        if (error) *error = "OBJ contains no renderable triangle mesh.";
        return false;
    }

    // Flatten material-grouped triangle indices into contiguous draw ranges.
    QVector<MaterialRange> materialRanges;
    indices.clear();
    for (const QString &materialName : materialOrder) {
        const QVector<quint32> &groupIndices = materialIndices[materialName];
        if (groupIndices.isEmpty()) continue;
        MaterialRange range;
        range.name = materialName;
        range.firstIndex = indices.size();
        range.indexCount = groupIndices.size();
        indices += groupIndices;
        materialRanges.append(range);
    }
    if (materialRanges.isEmpty() && !materialIndices.value(QStringLiteral("default")).isEmpty()) {
        MaterialRange range;
        range.name = QStringLiteral("default");
        range.firstIndex = 0;
        range.indexCount = materialIndices.value(QStringLiteral("default")).size();
        indices = materialIndices.value(QStringLiteral("default"));
        materialRanges.append(range);
    }
    if (indices.isEmpty()) {
        if (error) *error = "OBJ contains no renderable triangle mesh after component visibility filtering.";
        return false;
    }

    // Frame visible geometry only; hidden helpers must not distort camera scale.
    for (quint32 index : indices) {
        const Vertex &vertex = vertices[int(index)];
        const QVector3D point(vertex.px, vertex.py, vertex.pz);
        minP.setX(qMin(minP.x(), point.x())); minP.setY(qMin(minP.y(), point.y())); minP.setZ(qMin(minP.z(), point.z()));
        maxP.setX(qMax(maxP.x(), point.x())); maxP.setY(qMax(maxP.y(), point.y())); maxP.setZ(qMax(maxP.z(), point.z()));
    }

    // Load the diffuse texture for each named OBJ material when an MTL library is declared.
    // Explicit editor composites remain higher-priority preview overrides.
    QHash<QString, QImage> importedMaterialImages;
    if (!materialLibraryReference.isEmpty()) {
        const QString materialPath = QFileInfo(path).absoluteDir().filePath(materialLibraryReference);
        makeskin::MtlDocument materialDocument;
        std::string materialError;
        if (materialDocument.loadFromFile(materialPath.toStdString(), &materialError)) {
            for (const auto &material : materialDocument.materials()) {
                const std::string rawMap = material.value("map_Kd");
                if (rawMap.empty()) continue;
                std::string mapError;
                const std::string textureReference =
                    makeskin::MtlDocument::extractTextureReference(rawMap, &mapError);
                if (textureReference.empty()) continue;
                const std::string resolved = makeskin::MtlDocument::resolveTexturePath(
                    materialPath.toStdString(), textureReference);
                QImage texture(QString::fromStdString(resolved));
                if (!texture.isNull())
                    importedMaterialImages.insert(QString::fromStdString(material.name), texture);
            }
        }
    }

    // Generate smooth vertex normals if the OBJ does not provide them.
    if (normals.isEmpty()) {
        QVector<QVector3D> accumulated(vertices.size(), QVector3D());
        for (int i = 0; i + 2 < indices.size(); i += 3) {
            const quint32 a = indices[i], b = indices[i + 1], c = indices[i + 2];
            const QVector3D pa(vertices[a].px, vertices[a].py, vertices[a].pz);
            const QVector3D pb(vertices[b].px, vertices[b].py, vertices[b].pz);
            const QVector3D pc(vertices[c].px, vertices[c].py, vertices[c].pz);
            const QVector3D faceNormal = QVector3D::crossProduct(pb - pa, pc - pa);
            accumulated[a] += faceNormal; accumulated[b] += faceNormal; accumulated[c] += faceNormal;
        }
        for (int i = 0; i < vertices.size(); ++i) {
            const QVector3D n = accumulated[i].normalized();
            vertices[i].nx = n.x(); vertices[i].ny = n.y(); vertices[i].nz = n.z();
        }
    }

    m_center = (minP + maxP) * 0.5f;
    const QVector3D extent = maxP - minP;
    const float largest = qMax(extent.x(), qMax(extent.y(), extent.z()));
    m_modelScale = largest > 0.00001f ? 2.0f / largest : 1.0f;
    m_sourcePositions = positions;
    m_vertices = std::move(vertices);
    m_baseVertices = m_vertices;
    m_indices = std::move(indices);
    m_materialRanges = std::move(materialRanges);
    m_importedMaterialImages = std::move(importedMaterialImages);
    m_materialSlotNames.clear();
    for (const MaterialRange &range : m_materialRanges)
        m_materialSlotNames.append(range.name);
    m_morphDeltas.clear();
    m_morphChannels.clear();
    m_morphTargetName.clear();
    m_morphWeight = 0.0f;
    m_meshName = QFileInfo(path).fileName();
    m_meshPath = QFileInfo(path).canonicalFilePath();
    if (m_meshPath.isEmpty()) m_meshPath = QFileInfo(path).absoluteFilePath();
    m_seamCandidatePoints.clear();
    m_seamVertexData.clear();
    m_seamUndoStack.clear();
    m_seamRedoStack.clear();
    m_seamEditingEnabled = false;
    setCursor(Qt::ArrowCursor);
    m_meshBaseMesh = meshBaseMesh;

    if (m_glReady) {
        makeCurrent();
        const bool uploaded = uploadMesh();
        uploadMaterialTextures();
        doneCurrent();
        if (!uploaded) {
            if (error) *error = "Mesh parsed, but OpenGL buffer upload failed.";
            return false;
        }
    }
    update();
    return true;
}

bool Preview3D::setSeamCandidateOverlay(const QString &sourceObjPath,
                                                const QVector<QVector3D> &points,
                                                int planeAxis, float planeCoordinate,
                                                QString *error)
{
    QString requested = QFileInfo(sourceObjPath).canonicalFilePath();
    if (requested.isEmpty()) requested = QFileInfo(sourceObjPath).absoluteFilePath();
    if (m_meshPath.isEmpty() || requested.compare(m_meshPath, Qt::CaseInsensitive) != 0) {
        if (error) *error = tr("The seam profile source OBJ is not the mesh currently loaded in the 3D preview. Load that exact OBJ first.");
        return false;
    }
    if (points.size() < 3) {
        if (error) *error = tr("A seam candidate overlay requires at least three contour points.");
        return false;
    }
    if (m_glReady && !m_seamGlReady) {
        if (error) *error = tr("The OpenGL seam overlay could not be initialized on this graphics context.");
        return false;
    }
    if (planeAxis < 0 || planeAxis > 2) {
        if (error) *error = tr("Seam plane axis must be X, Y or Z.");
        return false;
    }
    m_seamPlaneAxis = planeAxis;
    m_seamPlaneCoordinate = planeCoordinate;
    m_seamCandidatePoints = points;
    m_seamUndoStack.clear();
    m_seamRedoStack.clear();
    m_seamVertexData.clear();
    m_seamVertexData.reserve(points.size() * 3);
    for (const QVector3D &point : points) {
        m_seamVertexData.append(point.x());
        m_seamVertexData.append(point.y());
        m_seamVertexData.append(point.z());
    }
    if (m_glReady && m_seamGlReady) {
        makeCurrent();
        uploadSeamCandidate();
        doneCurrent();
    }
    update();
    if (error) error->clear();
    return true;
}

void Preview3D::clearSeamCandidateOverlay()
{
    m_seamCandidatePoints.clear();
    m_seamVertexData.clear();
    m_seamUndoStack.clear();
    m_seamRedoStack.clear();
    m_draggedSeamPoint = -1;
    update();
}

void Preview3D::setSeamCandidateEditingEnabled(bool enabled)
{
    m_seamEditingEnabled = enabled && m_seamCandidatePoints.size() >= 3;
    m_draggedSeamPoint = -1;
    setCursor(m_seamEditingEnabled ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
}

void Preview3D::refreshSeamCandidateBuffer()
{
    m_seamVertexData.clear();
    m_seamVertexData.reserve(m_seamCandidatePoints.size() * 3);
    for (const QVector3D &point : m_seamCandidatePoints) {
        m_seamVertexData.append(point.x());
        m_seamVertexData.append(point.y());
        m_seamVertexData.append(point.z());
    }
    if (m_glReady && m_seamGlReady) {
        makeCurrent();
        uploadSeamCandidate();
        doneCurrent();
    }
    update();
}

int Preview3D::seamPointAt(const QPoint &screenPoint, float sceneDepth) const
{
    if (m_seamCandidatePoints.isEmpty() || width() <= 0 || height() <= 0)
        return -1;
    QMatrix4x4 projection, view, model;
    projection.perspective(35.0f, float(width()) / float(qMax(1, height())), 0.01f, 100.0f);
    view.lookAt(m_cameraPan + QVector3D(0, 0, m_distance), m_cameraPan, QVector3D(0, 1, 0));
    model.rotate(m_yaw, 0, 1, 0);
    model.rotate(m_pitch, 1, 0, 0);
    model.scale(m_modelScale);
    model.translate(-m_center);
    const QMatrix4x4 mvp = projection * view * model;
    int nearest = -1;
    float nearestDistance = 144.0f;
    for (int i = 0; i < m_seamCandidatePoints.size(); ++i) {
        const QVector4D clip = mvp * QVector4D(m_seamCandidatePoints[i], 1.0f);
        if (clip.w() <= 0.0f) continue;
        const float z = clip.z() / clip.w();
        if (z < -1.0f || z > 1.0f || (z * 0.5f + 0.5f) > sceneDepth + 0.003f) continue;
        const QPointF p((clip.x() / clip.w() + 1.0f) * 0.5f * width(),
                        (1.0f - clip.y() / clip.w()) * 0.5f * height());
        const float dx = float(p.x() - screenPoint.x());
        const float dy = float(p.y() - screenPoint.y());
        const float d2 = dx * dx + dy * dy;
        if (d2 < nearestDistance) {
            nearestDistance = d2;
            nearest = i;
        }
    }
    return nearest;
}

bool Preview3D::undoSeamCandidateEdit()
{
    if (m_seamUndoStack.isEmpty()) return false;
    m_seamRedoStack.append(m_seamCandidatePoints);
    m_seamCandidatePoints = m_seamUndoStack.takeLast();
    refreshSeamCandidateBuffer();
    emit seamCandidatePointsCommitted(m_seamCandidatePoints);
    return true;
}

bool Preview3D::redoSeamCandidateEdit()
{
    if (m_seamRedoStack.isEmpty()) return false;
    m_seamUndoStack.append(m_seamCandidatePoints);
    m_seamCandidatePoints = m_seamRedoStack.takeLast();
    refreshSeamCandidateBuffer();
    emit seamCandidatePointsCommitted(m_seamCandidatePoints);
    return true;
}

bool Preview3D::fitProxyComponent(const QString &proxyPath,
                                    QVector<QVector3D> *fittedPositions,
                                    QString *error) const
{
    if (!fittedPositions) {
        if (error) *error = "Proxy fitting output buffer is null.";
        return false;
    }
    if (m_sourcePositions.isEmpty()) {
        if (error) *error = "Load the MakeHuman basemesh before fitting a proxy component.";
        return false;
    }

    makeskin::MhProxyDocument proxy;
    std::string parseError;
    if (!proxy.loadFromFile(proxyPath.toStdString(), &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }
    if (proxy.baseMesh().empty() || m_meshBaseMesh.isEmpty() ||
        QString::fromStdString(proxy.baseMesh()).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Proxy basemesh '%1' does not match loaded avatar basemesh '%2'.")
            .arg(QString::fromStdString(proxy.baseMesh()), m_meshBaseMesh);
        return false;
    }

    const std::string resolvedObj = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.toStdString(), proxy.objFile(), ".obj");
    if (resolvedObj.empty() || !QFileInfo::exists(QString::fromStdString(resolvedObj))) {
        if (error) *error = "Proxy OBJ reference cannot be resolved.";
        return false;
    }

    QFile objFile(QString::fromStdString(resolvedObj));
    if (!objFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "Cannot open proxy OBJ: " + objFile.fileName();
        return false;
    }
    std::size_t sourceVertexCount = 0;
    while (!objFile.atEnd()) {
        const QByteArray line = objFile.readLine().trimmed();
        if (line.size() > 1 && line[0] == 'v' && (line[1] == ' ' || line[1] == '\t'))
            ++sourceVertexCount;
    }
    objFile.close();
    if (sourceVertexCount == 0) {
        if (error) *error = "Proxy OBJ contains no source position vertices.";
        return false;
    }

    const QVector<QVector3D> deformed = makeskin::MorphTargetBlend::apply(
        m_sourcePositions, m_morphDeltas, m_morphWeight, m_morphChannels);
    std::vector<makeskin::ProxyVector3> baseCoordinates;
    baseCoordinates.reserve(static_cast<std::size_t>(deformed.size()));
    for (const QVector3D &point : deformed)
        baseCoordinates.push_back({{point.x(), point.y(), point.z()}});

    std::vector<makeskin::ProxyVector3> fitted;
    if (!proxy.fitVertices(baseCoordinates, sourceVertexCount, &fitted, &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }

    QVector<QVector3D> result;
    result.reserve(static_cast<int>(fitted.size()));
    for (const auto &point : fitted)
        result.append(QVector3D(float(point[0]), float(point[1]), float(point[2])));
    *fittedPositions = std::move(result);
    if (error) error->clear();
    return true;
}

bool Preview3D::loadMorphTarget(const QString &path, QString *error)
{
    makeskin::MorphTargetDocument document;
    std::string parseError;
    if (!document.loadFromFile(path.toStdString(), &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }
    if (m_sourcePositions.isEmpty() || m_baseVertices.isEmpty()) {
        if (error) *error = "Load the matching base OBJ mesh before loading a morph target.";
        return false;
    }
    if (!document.baseMesh().empty() && !m_meshBaseMesh.isEmpty() &&
        QString::fromStdString(document.baseMesh()).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Morph target basemesh is %1, but the loaded OBJ declares %2.")
            .arg(QString::fromStdString(document.baseMesh()), m_meshBaseMesh);
        return false;
    }
    if (document.maximumVertexIndex() >= m_sourcePositions.size()) {
        if (error) *error = QString("Morph target references vertex %1, but the loaded OBJ has only %2 position vertices.")
            .arg(document.maximumVertexIndex()).arg(m_sourcePositions.size());
        return false;
    }

    m_morphDeltas.clear();
    m_morphChannels.clear();
    for (const auto &delta : document.deltas())
        m_morphDeltas.insert(delta.vertexIndex, delta.offset);
    m_morphTargetName = QFileInfo(path).completeBaseName();
    m_morphWeight = 0.0f;
    applyMorphWeight();
    return true;
}

bool Preview3D::loadMorphTargetPair(const QString &channelId, const QString &lowPath,
                                         const QString &highPath, const QString &label,
                                         QString *error)
{
    if (m_sourcePositions.isEmpty() || m_baseVertices.isEmpty()) {
        if (error) *error = "Load the matching MakeHuman base OBJ mesh first.";
        return false;
    }
    if (m_meshBaseMesh.compare("hm08", Qt::CaseInsensitive) != 0 ||
        m_sourcePositions.size() != 19158) {
        if (error) *error = QString(
            "This MakeHuman muscle channel requires hm08 with exactly 19,158 source position vertices. "
            "Loaded OBJ declares '%1' and has %2 position vertices.")
            .arg(m_meshBaseMesh).arg(m_sourcePositions.size());
        return false;
    }

    makeskin::MorphTargetDocument low, high;
    std::string lowError, highError;
    if (!low.loadFromFile(lowPath.toStdString(), &lowError)) {
        if (error) *error = "Cannot load low/decrease target: " + QString::fromStdString(lowError);
        return false;
    }
    if (!high.loadFromFile(highPath.toStdString(), &highError)) {
        if (error) *error = "Cannot load high/increase target: " + QString::fromStdString(highError);
        return false;
    }
    if (low.baseMesh().empty() || high.baseMesh().empty() || low.baseMesh() != high.baseMesh() ||
        QString::fromStdString(low.baseMesh()).compare("hm08", Qt::CaseInsensitive) != 0) {
        if (error) *error = "Both regional targets must declare the same hm08 basemesh.";
        return false;
    }
    if (low.maximumVertexIndex() >= m_sourcePositions.size() ||
        high.maximumVertexIndex() >= m_sourcePositions.size()) {
        if (error) *error = "Morph target vertex indices exceed the loaded OBJ position count.";
        return false;
    }

    makeskin::MorphTargetChannel channel;
    for (const auto &delta : low.deltas()) channel.decreaseDeltas.insert(delta.vertexIndex, delta.offset);
    for (const auto &delta : high.deltas()) channel.increaseDeltas.insert(delta.vertexIndex, delta.offset);
    channel.weight = 0.5f;
    m_morphChannels.insert(channelId, channel);
    // Preserve the gender/base macro morph while adding another independent channel.
    m_morphTargetName = "MakeHuman muscle preset";
    applyMorphWeight();
    return true;
}

bool Preview3D::loadMorphTargetGroup(const QString &channelId,
                                      const QStringList &lowPaths,
                                      const QStringList &highPaths,
                                      const QString &label,
                                      QString *error)
{
    if (m_sourcePositions.isEmpty() || m_baseVertices.isEmpty()) {
        if (error) *error = "Load the matching MakeHuman base OBJ mesh first.";
        return false;
    }
    if (m_meshBaseMesh.compare("hm08", Qt::CaseInsensitive) != 0 ||
        m_sourcePositions.size() != 19158) {
        if (error) *error = QString(
            "These MakeHuman controls require hm08 with exactly 19,158 source position vertices. "
            "Loaded OBJ declares '%1' and has %2 position vertices.")
            .arg(m_meshBaseMesh).arg(m_sourcePositions.size());
        return false;
    }
    if (lowPaths.isEmpty() || highPaths.isEmpty()) {
        if (error) *error = "Both decrease and increase target groups must contain at least one file.";
        return false;
    }

    makeskin::MorphTargetChannel channel;
    const auto appendTargets = [this](const QStringList &paths,
                                      QHash<int, QVector3D> &destination,
                                      QString *targetError) {
        for (const QString &path : paths) {
            makeskin::MorphTargetDocument document;
            std::string parseError;
            if (!document.loadFromFile(path.toStdString(), &parseError)) {
                if (targetError) *targetError =
                    "Cannot load morph target " + path + ": " + QString::fromStdString(parseError);
                return false;
            }
            if (document.baseMesh().empty() ||
                QString::fromStdString(document.baseMesh()).compare("hm08", Qt::CaseInsensitive) != 0) {
                if (targetError) *targetError = "Every grouped target must declare the hm08 basemesh: " + path;
                return false;
            }
            if (document.maximumVertexIndex() >= m_sourcePositions.size()) {
                if (targetError) *targetError = "Morph target vertex indices exceed the loaded hm08 mesh: " + path;
                return false;
            }
            for (const auto &delta : document.deltas())
                destination[delta.vertexIndex] += delta.offset;
        }
        return true;
    };

    if (!appendTargets(lowPaths, channel.decreaseDeltas, error) ||
        !appendTargets(highPaths, channel.increaseDeltas, error))
        return false;

    channel.weight = 0.5f;
    m_morphChannels.insert(channelId, channel);
    // Keep the already-loaded gender/base morph active alongside these channels.
    m_morphTargetName = label;
    applyMorphWeight();
    if (error) error->clear();
    return true;
}

void Preview3D::refreshMorphs()
{
    applyMorphWeight();
}

bool Preview3D::loadMuscleTargetPair(const QString &lowPath, const QString &highPath,
                                     const QString &label, QString *error)
{
    return loadMorphTargetPair("muscularity", lowPath, highPath, label, error);
}

void Preview3D::setMorphWeight(float weight)
{
    const float clamped = qBound(0.0f, weight, 1.0f);
    if (m_morphChannels.contains("muscularity")) {
        setMorphChannelWeight("muscularity", clamped);
        return;
    }
    if (m_morphDeltas.isEmpty() || qAbs(clamped - m_morphWeight) < 0.0001f) return;
    m_morphWeight = clamped;
    applyMorphWeight();
}

void Preview3D::setMorphChannelWeight(const QString &channelId, float weight)
{
    auto it = m_morphChannels.find(channelId);
    if (it == m_morphChannels.end()) return;
    const float clamped = qBound(0.0f, weight, 1.0f);
    if (qAbs(clamped - it->weight) < 0.0001f) return;
    it->weight = clamped;
    applyMorphWeight();
}

void Preview3D::applyMorphWeight()
{
    if (m_baseVertices.isEmpty()) return;

    const QVector<QVector3D> morphedPositions = makeskin::MorphTargetBlend::apply(
        m_sourcePositions, m_morphDeltas, m_morphWeight, m_morphChannels);
    m_vertices = m_baseVertices;
    bool hasActiveMorph = !m_morphDeltas.isEmpty() && m_morphWeight > 0.0001f;
    for (auto it = m_morphChannels.cbegin(); it != m_morphChannels.cend(); ++it) {
        if (qAbs(it->weight - 0.5f) > 0.0001f) {
            hasActiveMorph = true;
            break;
        }
    }

    for (auto &vertex : m_vertices) {
        if (vertex.sourcePosition < 0 || vertex.sourcePosition >= morphedPositions.size())
            continue;
        const QVector3D &position = morphedPositions[vertex.sourcePosition];
        vertex.px = position.x();
        vertex.py = position.y();
        vertex.pz = position.z();
    }

    if (hasActiveMorph) {
        // Rebuild smooth normals across UV/normal seam duplicates using source OBJ position indices.
        QVector<QVector3D> accumulated(m_sourcePositions.size(), QVector3D());
        for (int i = 0; i + 2 < m_indices.size(); i += 3) {
            const auto a = m_indices[i], b = m_indices[i + 1], c = m_indices[i + 2];
            const QVector3D pa(m_vertices[a].px, m_vertices[a].py, m_vertices[a].pz);
            const QVector3D pb(m_vertices[b].px, m_vertices[b].py, m_vertices[b].pz);
            const QVector3D pc(m_vertices[c].px, m_vertices[c].py, m_vertices[c].pz);
            const QVector3D faceNormal = QVector3D::crossProduct(pb - pa, pc - pa);
            accumulated[m_vertices[a].sourcePosition] += faceNormal;
            accumulated[m_vertices[b].sourcePosition] += faceNormal;
            accumulated[m_vertices[c].sourcePosition] += faceNormal;
        }
        for (auto &vertex : m_vertices) {
            const QVector3D normal = accumulated[vertex.sourcePosition].normalized();
            vertex.nx = normal.x(); vertex.ny = normal.y(); vertex.nz = normal.z();
        }
    }

    if (m_glReady) {
        makeCurrent();
        uploadMesh();
        doneCurrent();
    }
    update();
}

void Preview3D::setPreviewImage(const QImage &image)
{
    m_previewImage = image;
    if (m_glReady) {
        makeCurrent();
        uploadTexture();
        doneCurrent();
    }
    update();
}

void Preview3D::setMaterialPreviewImages(const QHash<QString, QImage> &images)
{
    m_materialPreviewImages = images;
    if (m_glReady) {
        makeCurrent();
        uploadMaterialTextures();
        doneCurrent();
    }
    update();
}

void Preview3D::setImportedMaterialTexturesEnabled(bool enabled)
{
    if (m_importedMaterialTexturesEnabled == enabled) return;
    m_importedMaterialTexturesEnabled = enabled;
    if (m_glReady) {
        makeCurrent();
        uploadMaterialTextures();
        doneCurrent();
    }
    update();
}

void Preview3D::initializeGL()
{
    initializeOpenGLFunctions();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.10f, 0.12f, 0.15f, 1.0f);

    const char *vertexShader = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec3 aNormal;
        layout(location = 2) in vec2 aUv;
        uniform mat4 uMvp;
        uniform mat4 uModel;
        out vec3 vNormal;
        out vec2 vUv;
        void main() {
            gl_Position = uMvp * vec4(aPosition, 1.0);
            vNormal = mat3(transpose(inverse(uModel))) * aNormal;
            vUv = aUv;
        }
    )";
    const char *fragmentShader = R"(
        #version 330 core
        in vec3 vNormal;
        in vec2 vUv;
        uniform sampler2D uSkin;
        uniform bool uHasTexture;
        out vec4 fragColor;
        void main() {
            vec3 base = uHasTexture ? texture(uSkin, vUv).rgb
                                    : vec3(0.68, 0.63, 0.58);
            vec3 normal = normalize(vNormal);
            vec3 lightDir = normalize(vec3(-0.35, 0.65, 0.7));
            float diffuse = max(dot(normal, lightDir), 0.0);
            float lighting = 0.32 + 0.68 * diffuse;
            fragColor = vec4(base * lighting, 1.0);
        }
    )";

    if (!m_program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader) ||
        !m_program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader) ||
        !m_program.link()) {
        qWarning() << "Preview3D shader error:" << m_program.log();
        return;
    }

    m_vao.create();
    m_vertexBuffer.create();
    m_indexBuffer.create();

    const char *seamVertexShader = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        uniform mat4 uMvp;
        void main() {
            gl_Position = uMvp * vec4(aPosition, 1.0);
            gl_PointSize = 9.0;
        }
    )";
    const char *seamFragmentShader = R"(
        #version 330 core
        uniform vec4 uColor;
        out vec4 fragColor;
        void main() {
            fragColor = uColor;
        }
    )";
    if (m_seamProgram.addShaderFromSourceCode(QOpenGLShader::Vertex, seamVertexShader) &&
        m_seamProgram.addShaderFromSourceCode(QOpenGLShader::Fragment, seamFragmentShader) &&
        m_seamProgram.link() && m_seamVao.create() && m_seamVertexBuffer.create()) {
        m_seamGlReady = true;
    } else {
        qWarning() << "Seam overlay shader/resource initialization failed:" << m_seamProgram.log();
    }

    m_glReady = true;
    if (!m_vertices.isEmpty()) uploadMesh();
    if (m_seamGlReady && m_seamVertexData.size() >= 9) uploadSeamCandidate();
    uploadTexture();
    uploadMaterialTextures();
}

bool Preview3D::uploadMesh()
{
    if (!m_glReady || m_vertices.isEmpty() || m_indices.isEmpty()) return false;
    m_vao.bind();
    m_vertexBuffer.bind();
    m_vertexBuffer.allocate(m_vertices.constData(), m_vertices.size() * int(sizeof(Vertex)));
    m_indexBuffer.bind();
    m_indexBuffer.allocate(m_indices.constData(), m_indices.size() * int(sizeof(quint32)));
    // Keep the element buffer associated with this VAO; only rebind the
    // array buffer before defining vertex attribute pointers.
    m_vertexBuffer.bind();

    m_program.bind();
    const int stride = int(sizeof(Vertex));
    m_program.enableAttributeArray(0);
    m_program.setAttributeBuffer(0, GL_FLOAT, offsetof(Vertex, px), 3, stride);
    m_program.enableAttributeArray(1);
    m_program.setAttributeBuffer(1, GL_FLOAT, offsetof(Vertex, nx), 3, stride);
    m_program.enableAttributeArray(2);
    m_program.setAttributeBuffer(2, GL_FLOAT, offsetof(Vertex, u), 2, stride);
    m_program.release();
    m_vertexBuffer.release();
    m_vao.release();
    return true;
}

bool Preview3D::uploadSeamCandidate()
{
    if (!m_glReady || !m_seamGlReady || m_seamVertexData.size() < 9)
        return false;

    m_seamVao.bind();
    m_seamVertexBuffer.bind();
    m_seamVertexBuffer.allocate(m_seamVertexData.constData(),
                                m_seamVertexData.size() * int(sizeof(float)));
    m_seamProgram.bind();
    m_seamProgram.enableAttributeArray(0);
    m_seamProgram.setAttributeBuffer(0, GL_FLOAT, 0, 3, 3 * int(sizeof(float)));
    m_seamProgram.release();
    m_seamVertexBuffer.release();
    m_seamVao.release();
    return true;
}

void Preview3D::uploadTexture()
{
    if (!m_glReady) return;
    if (m_texture) glDeleteTextures(1, &m_texture);
    m_texture = 0;
    if (m_previewImage.isNull()) return;

    QImage image = m_previewImage.convertToFormat(QImage::Format_RGBA8888).mirrored();
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(),
                 0, GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Preview3D::uploadMaterialTextures()
{
    if (!m_glReady) return;
    for (auto it = m_materialTextures.begin(); it != m_materialTextures.end(); ++it) {
        if (it.value()) { GLuint texture = it.value(); glDeleteTextures(1, &texture); }
    }
    m_materialTextures.clear();

    QHash<QString, QImage> images;
    if (m_importedMaterialTexturesEnabled)
        images = m_importedMaterialImages;
    for (auto it = m_materialPreviewImages.cbegin(); it != m_materialPreviewImages.cend(); ++it)
        images.insert(it.key(), it.value());

    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        if (it.value().isNull()) continue;
        QImage image = it.value().convertToFormat(QImage::Format_RGBA8888).mirrored();
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(),
                     0, GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
        glGenerateMipmap(GL_TEXTURE_2D);
        m_materialTextures.insert(it.key(), texture);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Preview3D::resizeGL(int width, int height)
{
    glViewport(0, 0, width, height);
}

void Preview3D::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    QPainter painter(this);
    painter.setPen(QColor(225, 230, 235));
    QFont heading = painter.font();
    heading.setBold(true); heading.setPointSize(11);
    painter.setFont(heading);
    painter.drawText(QRect(14, 8, width() - 28, 24), Qt::AlignLeft | Qt::AlignVCenter,
                     tr("3D AVATAR PREVIEW"));
    painter.end();

    if (!m_glReady || m_vertices.isEmpty() || m_indices.isEmpty()) {
        QPainter overlay(this);
        overlay.setPen(QColor(185, 195, 205));
        overlay.drawText(rect().adjusted(24, 38, -24, -24),
                         Qt::AlignCenter | Qt::TextWordWrap,
                         tr("Load a MakeHuman OBJ model to begin.\n\n") +
                         tr("The preview will display the current UV composite on the mesh."));
        return;
    }

    QMatrix4x4 projection, view, model;
    projection.perspective(35.0f, float(width()) / float(qMax(1, height())), 0.01f, 100.0f);
    view.lookAt(m_cameraPan + QVector3D(0, 0, m_distance), m_cameraPan, QVector3D(0, 1, 0));
    model.rotate(m_yaw, 0, 1, 0);
    model.rotate(m_pitch, 1, 0, 0);
    model.scale(m_modelScale);
    model.translate(-m_center);

    m_program.bind();
    m_vao.bind();
    m_program.setUniformValue("uMvp", projection * view * model);
    m_program.setUniformValue("uModel", model);
    m_program.setUniformValue("uSkin", 0);
    glActiveTexture(GL_TEXTURE0);
    for (const MaterialRange &range : m_materialRanges) {
        const GLuint texture = m_materialTextures.value(range.name, m_texture);
        m_program.setUniformValue("uHasTexture", texture != 0);
        glBindTexture(GL_TEXTURE_2D, texture);
        const quintptr byteOffset = quintptr(range.firstIndex) * sizeof(quint32);
        glDrawElements(GL_TRIANGLES, range.indexCount, GL_UNSIGNED_INT,
                       reinterpret_cast<const void *>(byteOffset));
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    m_vao.release();
    m_program.release();

    if (m_seamCandidatePoints.size() >= 3 && m_seamGlReady) {
        // Draw in model space with the avatar depth buffer still active.
        // Fragments hidden behind the body are rejected by GL_DEPTH_TEST.
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glLineWidth(2.5f);
        m_seamProgram.bind();
        m_seamProgram.setUniformValue("uMvp", projection * view * model);
        m_seamProgram.setUniformValue("uColor", QVector4D(1.0f, 0.20f, 0.14f, 1.0f));
        m_seamVao.bind();
        glDrawArrays(GL_LINE_LOOP, 0, m_seamVertexData.size() / 3);
        if (m_seamEditingEnabled) {
            glEnable(GL_PROGRAM_POINT_SIZE);
            glDrawArrays(GL_POINTS, 0, m_seamVertexData.size() / 3);
            glDisable(GL_PROGRAM_POINT_SIZE);
        }
        m_seamVao.release();
        m_seamProgram.release();
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);

        QPainter seamLabel(this);
        seamLabel.setPen(QColor(255, 235, 225));
        seamLabel.drawText(QRect(12, 34, width() - 24, 20),
                           Qt::AlignLeft | Qt::AlignVCenter,
                           tr("UNAPPROVED SEAM CANDIDATE"));
    }

    if (m_seamEditingEnabled && m_seamCandidatePoints.size() >= 3) {
        QPainter editHint(this);
        editHint.setPen(QColor(255, 245, 220));
        editHint.drawText(QRect(12, 54, width() - 24, 20),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          tr("EDIT MODE: drag a visible red point | Undo / Redo in MakeHuman Assets menu"));
    }

    QPainter label(this);
    label.setPen(QColor(205, 215, 225));
    label.drawText(QRect(12, height() - 26, width() - 24, 18),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString(tr("%1  |  Left-drag: rotate  |  Right-drag: pan  |  Wheel: zoom  |  %2 triangles"))
                       .arg(m_meshName).arg(m_indices.size() / 3));
}

void Preview3D::mousePressEvent(QMouseEvent *event)
{
    m_lastMouse = event->pos();
    m_panGesture = event->button() == Qt::RightButton || event->button() == Qt::MiddleButton;
    if (m_seamEditingEnabled && event->button() == Qt::LeftButton) {
        float sceneDepth = 1.0f;
        makeCurrent();
        const qreal dpr = devicePixelRatioF();
        const int px = qBound(0, qRound(event->pos().x() * dpr), qRound(width() * dpr) - 1);
        const int py = qBound(0, qRound((height() - 1 - event->pos().y()) * dpr),
                              qRound(height() * dpr) - 1);
        glReadPixels(px, py, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &sceneDepth);
        doneCurrent();
        const int selected = seamPointAt(event->pos(), sceneDepth);
        if (selected >= 0) {
            m_draggedSeamPoint = selected;
            m_seamDragStart = m_seamCandidatePoints;
            event->accept();
            return;
        }
    }
    event->accept();
}

void Preview3D::mouseMoveEvent(QMouseEvent *event)
{
    if (m_seamEditingEnabled && m_draggedSeamPoint >= 0 &&
        m_draggedSeamPoint < m_seamCandidatePoints.size()) {
        QMatrix4x4 projection, view, model;
        projection.perspective(35.0f, float(width()) / float(qMax(1, height())),
                               0.01f, 100.0f);
        view.lookAt(m_cameraPan + QVector3D(0, 0, m_distance),
                    m_cameraPan, QVector3D(0, 1, 0));
        model.rotate(m_yaw, 0, 1, 0);
        model.rotate(m_pitch, 1, 0, 0);
        model.scale(m_modelScale);
        model.translate(-m_center);
        bool invertible = false;
        const QMatrix4x4 inverse = (projection * view * model).inverted(&invertible);
        if (invertible && width() > 0 && height() > 0) {
            const float x = 2.0f * float(event->pos().x()) / float(width()) - 1.0f;
            const float y = 1.0f - 2.0f * float(event->pos().y()) / float(height());
            QVector4D nearPoint = inverse * QVector4D(x, y, -1.0f, 1.0f);
            QVector4D farPoint = inverse * QVector4D(x, y, 1.0f, 1.0f);
            if (!qFuzzyIsNull(nearPoint.w()) && !qFuzzyIsNull(farPoint.w())) {
                nearPoint /= nearPoint.w();
                farPoint /= farPoint.w();
                const QVector3D origin = nearPoint.toVector3D();
                const QVector3D direction = farPoint.toVector3D() - origin;
                const float denominator = direction[m_seamPlaneAxis];
                if (!qFuzzyIsNull(denominator)) {
                    const float t = (m_seamPlaneCoordinate - origin[m_seamPlaneAxis]) / denominator;
                    const QVector3D world = origin + direction * t;
                    m_seamCandidatePoints[m_draggedSeamPoint] = world;
                    refreshSeamCandidateBuffer();
                }
            }
        }
        m_lastMouse = event->pos();
        event->accept();
        return;
    }
    const QPoint delta = event->pos() - m_lastMouse;
    if (m_panGesture || (event->buttons() & (Qt::RightButton | Qt::MiddleButton))) {
        const float worldPerPixel = m_distance / float(qMax(1, height())) * 1.8f;
        m_cameraPan.setX(m_cameraPan.x() - float(delta.x()) * worldPerPixel);
        m_cameraPan.setY(m_cameraPan.y() + float(delta.y()) * worldPerPixel);
        update();
    } else if (event->buttons() & Qt::LeftButton) {
        m_yaw += float(delta.x()) * 0.6f;
        m_pitch = qBound(-85.0f, m_pitch + float(delta.y()) * 0.6f, 85.0f);
        update();
    }
    m_lastMouse = event->pos();
    event->accept();
}

void Preview3D::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_draggedSeamPoint >= 0) {
        if (m_seamCandidatePoints != m_seamDragStart) {
            m_seamUndoStack.append(m_seamDragStart);
            if (m_seamUndoStack.size() > 100) m_seamUndoStack.removeFirst();
            m_seamRedoStack.clear();
            emit seamCandidatePointsCommitted(m_seamCandidatePoints);
        }
        m_seamDragStart.clear();
        m_draggedSeamPoint = -1;
    }
    m_panGesture = false;
    event->accept();
}

void Preview3D::wheelEvent(QWheelEvent *event)
{
    const float factor = event->angleDelta().y() > 0 ? 0.9f : 1.1f;
    m_distance = qBound(1.2f, m_distance * factor, 12.0f);
    update();
    event->accept();
}

void Preview3D::releaseGLResources()
{
    if (m_texture) glDeleteTextures(1, &m_texture);
    m_texture = 0;
    for (auto it = m_materialTextures.begin(); it != m_materialTextures.end(); ++it) {
        if (it.value()) glDeleteTextures(1, &it.value());
    }
    m_materialTextures.clear();
    m_seamVertexBuffer.destroy();
    m_seamVao.destroy();
    m_indexBuffer.destroy();
    m_vertexBuffer.destroy();
    m_vao.destroy();
    m_seamGlReady = false;
    m_glReady = false;
}
