#include "Preview3D.h"
#include "material/MorphTargetDocument.h"
#include "material/MhProxyDocument.h"
#include "material/GarmentComponent.h"
#include "material/MtlDocument.h"
#include "material/VertexBoneWeights.h"
#include "material/ObjJointGroupDocument.h"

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
            minP.setX(qMin(minP.x(), p.x())); minP.setY(qMin(minP.y(), p.y())); minP.setZ(qMin(minP.z(), p.z()));
            maxP.setX(qMax(maxP.x(), p.x())); maxP.setY(qMax(maxP.y(), p.y())); maxP.setZ(qMax(maxP.z(), p.z()));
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
        } else if (values[0] == "usemtl" && values.size() >= 2) {
            activeMaterial = QString::fromUtf8(values.mid(1).join(' '));
            if (!materialIndices.contains(activeMaterial)) {
                materialOrder.append(activeMaterial);
                materialIndices.insert(activeMaterial, QVector<quint32>());
            }
        } else if (values[0] == "f" && values.size() >= 4) {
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
        if (error) *error = "OBJ contains no renderable triangle mesh.";
        return false;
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

    if (!m_garments.empty()) {
        if (m_glReady) makeCurrent();
        for (auto &garment : m_garments) releaseGarmentResource(garment.get());
        m_garments.clear();
        if (m_glReady) doneCurrent();
    }

    m_center = (minP + maxP) * 0.5f;
    const QVector3D extent = maxP - minP;
    const float largest = qMax(extent.x(), qMax(extent.y(), extent.z()));
    m_modelScale = largest > 0.00001f ? 2.0f / largest : 1.0f;
    // Joint groups are optional for ordinary preview meshes. The canonical
    // hm08 base.obj carries them as OBJ group sections; other OBJ assets may not.
    makeskin::ObjJointGroupDocument jointGroups;
    QHash<QString,QVector<int>> parsedJointGroups;
    if (jointGroups.loadFromFile(path, nullptr) &&
        jointGroups.vertexCount() == positions.size())
        parsedJointGroups = jointGroups.jointVertexGroups();

    m_sourcePositions = positions;
    m_jointVertexGroups = std::move(parsedJointGroups);
    m_vertices = std::move(vertices);
    m_baseVertices = m_vertices;
    m_indices = std::move(indices);
    m_materialRanges = std::move(materialRanges);
    m_importedMaterialImages = std::move(importedMaterialImages);
    m_materialSlotNames.clear();
    for (const MaterialRange &range : m_materialRanges)
        m_materialSlotNames.append(range.name);
    m_morphDeltas.clear();
    m_macroMorphDeltas.clear();
    m_morphChannels.clear();
    m_morphTargetName.clear();
    m_morphWeight = 0.0f;
    m_meshName = QFileInfo(path).fileName();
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

bool Preview3D::validateAgainstBaseMesh(const QString &referenceObjPath, QString *error) const
{
    if (m_sourcePositions.isEmpty()) {
        if (error) *error = "No OBJ mesh is loaded.";
        return false;
    }
    QFile reference(referenceObjPath);
    if (!reference.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QString("Cannot open the bundled hm08 reference mesh: %1").arg(referenceObjPath);
        return false;
    }

    QVector<QVector3D> referencePositions;
    while (!reference.atEnd()) {
        const QByteArray line = reference.readLine().trimmed();
        if (!line.startsWith("v ")) continue;
        const QList<QByteArray> fields = line.simplified().split(' ');
        if (fields.size() < 4) {
            if (error) *error = "The bundled hm08 reference mesh contains a malformed vertex row.";
            return false;
        }
        bool xOk = false, yOk = false, zOk = false;
        const float x = fields[1].toFloat(&xOk);
        const float y = fields[2].toFloat(&yOk);
        const float z = fields[3].toFloat(&zOk);
        if (!xOk || !yOk || !zOk || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
            if (error) *error = "The bundled hm08 reference mesh contains invalid vertex coordinates.";
            return false;
        }
        referencePositions.append(QVector3D(x, y, z));
    }

    if (referencePositions.size() != m_sourcePositions.size()) {
        if (error) *error = QString("hm08 topology mismatch: reference has %1 positions, loaded mesh has %2.")
                                .arg(referencePositions.size()).arg(m_sourcePositions.size());
        return false;
    }
    constexpr float tolerance = 0.00015f;
    for (int i = 0; i < referencePositions.size(); ++i) {
        if ((referencePositions[i] - m_sourcePositions[i]).length() > tolerance) {
            if (error) *error = QString("hm08 vertex order/position mismatch at vertex %1; refusing to apply MPFB2 targets.")
                                    .arg(i);
            return false;
        }
    }
    return true;
}

QVector<QVector3D> Preview3D::currentDeformedSourcePositions() const
{
    if (m_sourcePositions.isEmpty()) return {};

    QHash<int, QVector3D> combinedDirect = m_macroMorphDeltas;
    for (auto it = m_morphDeltas.cbegin(); it != m_morphDeltas.cend(); ++it)
        combinedDirect[it.key()] += it.value() * m_morphWeight;

    return makeskin::MorphTargetBlend::apply(
        m_sourcePositions, combinedDirect, 1.0f, m_morphChannels);
}

bool Preview3D::fitProxyComponent(const QString &proxyPath,
                                  const QString &referenceBaseMeshPath,
                                  QVector<QVector3D> *fittedPositions,
                                  QString *error) const
{
    if (!fittedPositions) {
        if (error) *error = "Proxy fitting output buffer is null.";
        return false;
    }
    if (m_sourcePositions.isEmpty() || m_meshBaseMesh.isEmpty()) {
        if (error) *error = "Load a basemesh-identified avatar before fitting a proxy.";
        return false;
    }

    makeskin::MhProxyDocument proxy;
    std::string parseError;
    if (!proxy.loadFromFile(proxyPath.toStdString(), &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }
    if (proxy.baseMesh().empty() ||
        QString::fromStdString(proxy.baseMesh()).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Proxy basemesh '%1' does not match loaded avatar basemesh '%2'.")
                                .arg(QString::fromStdString(proxy.baseMesh()), m_meshBaseMesh);
        return false;
    }

    // Proxy indices are meaningful only against the canonical source-position order.
    // Fail closed unless the loaded avatar matches the supplied reference vertex array.
    if (!validateAgainstBaseMesh(referenceBaseMeshPath, error))
        return false;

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
    std::size_t proxyPositionCount = 0;
    while (!objFile.atEnd()) {
        const QByteArray line = objFile.readLine().trimmed();
        if (line.startsWith("v "))
            ++proxyPositionCount;
    }
    objFile.close();
    if (proxyPositionCount == 0) {
        if (error) *error = "Proxy OBJ contains no source position vertices.";
        return false;
    }

    const QVector<QVector3D> deformed = currentDeformedSourcePositions();
    std::vector<makeskin::ProxyVector3> baseCoordinates;
    baseCoordinates.reserve(static_cast<std::size_t>(deformed.size()));
    for (const QVector3D &point : deformed)
        baseCoordinates.push_back({{point.x(), point.y(), point.z()}});

    std::vector<makeskin::ProxyVector3> fitted;
    if (!proxy.fitVertices(baseCoordinates, proxyPositionCount, &fitted, &parseError)) {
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

bool Preview3D::createFittedGarmentComponent(
    const QString &proxyPath, const QString &referenceBaseMeshPath,
    std::unique_ptr<makeskin::GarmentComponent> *component, QString *error) const
{
    if (!component) { if (error) *error = "Garment component output is null."; return false; }
    makeskin::MhProxyDocument proxy;
    std::string parseError;
    if (!proxy.loadFromFile(proxyPath.toStdString(), &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }
    const std::string objPath = makeskin::MhProxyDocument::resolveReferencePath(
        proxyPath.toStdString(), proxy.objFile(), ".obj");
    if (objPath.empty() || !QFileInfo::exists(QString::fromStdString(objPath))) {
        if (error) *error = "Proxy garment OBJ reference cannot be resolved.";
        return false;
    }
    auto candidate = std::make_unique<makeskin::GarmentComponent>();
    if (!candidate->loadObj(QString::fromStdString(objPath), error)) return false;
    QVector<QVector3D> fittedPositions;
    if (!fitProxyComponent(proxyPath, referenceBaseMeshPath, &fittedPositions, error)) return false;
    if (!candidate->applyFittedPositions(fittedPositions, error)) return false;
    if (!proxy.vertexBoneWeightsFile().empty()) {
        const std::string weightsPath = makeskin::MhProxyDocument::resolveReferencePath(
            proxyPath.toStdString(), proxy.vertexBoneWeightsFile(), ".mhw");
        if (weightsPath.empty() || !QFileInfo::exists(QString::fromStdString(weightsPath))) {
            if (error) *error = QString("Proxy custom bone-weight file cannot be resolved: %1")
                                    .arg(QString::fromStdString(proxy.vertexBoneWeightsFile()));
            return false;
        }
        makeskin::VertexBoneWeights customWeights;
        if (!customWeights.loadFromFile(QString::fromStdString(weightsPath),
                                        candidate->sourcePositions().size(), error))
            return false;
        candidate->setBoneWeights(customWeights);
    } else if (!m_baseBoneWeights.isEmpty()) {
        QVector<makeskin::ProxyVertexMapping> mappings;
        mappings.reserve(int(proxy.vertexMappings().size()));
        for (const auto &source : proxy.vertexMappings()) {
            makeskin::ProxyVertexMapping mapping;
            for (int i = 0; i < 3; ++i) {
                mapping.baseVertex[std::size_t(i)] = source.baseVertex[std::size_t(i)];
                mapping.weight[std::size_t(i)] = source.weight[std::size_t(i)];
                mapping.offset[std::size_t(i)] = source.offset[std::size_t(i)];
            }
            mapping.exact = source.exact;
            mappings.append(mapping);
        }
        makeskin::VertexBoneWeights inheritedWeights;
        if (!inheritedWeights.remapFromBase(m_baseBoneWeights, mappings, error, m_baseMeshVertexCount))
            return false;
        candidate->setBoneWeights(inheritedWeights);
    }
    *component = std::move(candidate);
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
    if (m_meshBaseMesh.isEmpty()) {
        if (error) *error = "The loaded OBJ does not declare a MakeHuman basemesh identity; refusing to apply topology-bound targets.";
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
        QString::fromStdString(low.baseMesh()).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Both targets must declare the loaded basemesh '%1'.").arg(m_meshBaseMesh);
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
    m_morphDeltas.clear();
    m_morphTargetName = "MakeHuman muscle preset";
    applyMorphWeight();
    return true;
}

bool Preview3D::loadMorphTargetOneSided(const QString &channelId, const QString &path,
                                              const QString &label, QString *error)
{
    if (m_sourcePositions.isEmpty() || m_baseVertices.isEmpty()) {
        if (error) *error = "Load the matching MakeHuman base OBJ mesh first.";
        return false;
    }
    makeskin::MorphTargetDocument target;
    std::string parseError;
    if (!target.loadFromFile(path.toStdString(), &parseError)) {
        if (error) *error = QString::fromStdString(parseError);
        return false;
    }
    if (target.baseMesh().empty() ||
        QString::fromStdString(target.baseMesh()).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0) {
        if (error) *error = QString("Target must declare the loaded basemesh '%1'.").arg(m_meshBaseMesh);
        return false;
    }
    if (target.maximumVertexIndex() >= m_sourcePositions.size()) {
        if (error) *error = "Morph target vertex indices exceed the loaded OBJ position count.";
        return false;
    }
    makeskin::MorphTargetChannel channel;
    channel.oneSided = true;
    channel.weight = 0.0f;
    for (const auto &delta : target.deltas())
        channel.increaseDeltas.insert(delta.vertexIndex, delta.offset);
    m_morphChannels.insert(channelId, channel);
    m_morphDeltas.clear();
    m_morphTargetName = label;
    applyMorphWeight();
    return true;
}

bool Preview3D::setMacroTargetStack(const QVector<QPair<QString, float>> &targets,
                                           QString *error)
{
    if (m_sourcePositions.isEmpty() || m_meshBaseMesh.isEmpty()) {
        if (error) *error = "Load a MakeHuman base mesh with a basemesh marker before applying macro targets.";
        return false;
    }

    QHash<int, QVector3D> combined;
    for (const auto &entry : targets) {
        if (entry.second <= 0.0001f) continue;
        const QString cacheKey = QFileInfo(entry.first).absoluteFilePath();
        if (!m_targetDeltaCache.contains(cacheKey)) {
            makeskin::MorphTargetDocument target;
            std::string parseError;
            if (!target.loadFromFile(entry.first.toStdString(), &parseError)) {
                if (error) *error = QString("Cannot load macro target %1: %2")
                                        .arg(entry.first, QString::fromStdString(parseError));
                return false;
            }
            QHash<int, QVector3D> deltas;
            for (const auto &delta : target.deltas())
                deltas.insert(delta.vertexIndex, delta.offset);
            m_targetDeltaCache.insert(cacheKey, deltas);
            m_targetBaseMeshCache.insert(cacheKey, QString::fromStdString(target.baseMesh()));
            m_targetMaxVertexCache.insert(cacheKey, target.maximumVertexIndex());
        }

        if (m_targetBaseMeshCache.value(cacheKey).compare(m_meshBaseMesh, Qt::CaseInsensitive) != 0 ||
            m_targetMaxVertexCache.value(cacheKey, -1) >= m_sourcePositions.size()) {
            if (error) *error = QString("Macro target topology does not match loaded basemesh '%1': %2")
                                    .arg(m_meshBaseMesh, entry.first);
            return false;
        }
        const auto deltas = m_targetDeltaCache.value(cacheKey);
        for (auto it = deltas.cbegin(); it != deltas.cend(); ++it)
            combined[it.key()] += it.value() * entry.second;
    }

    m_macroMorphDeltas = combined;
    m_morphTargetName = QString("MPFB2 phenotype (%1 targets)").arg(targets.size());
    applyMorphWeight();
    return true;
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

    const QVector<QVector3D> morphedPositions = currentDeformedSourcePositions();
    m_vertices = m_baseVertices;
    bool hasActiveMorph = !m_macroMorphDeltas.isEmpty() ||
                          (!m_morphDeltas.isEmpty() && m_morphWeight > 0.0001f);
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
    refreshGarmentFits();
    update();
}

void Preview3D::frameFace()
{
    if (m_sourcePositions.isEmpty()) return;
    QVector3D minimum(std::numeric_limits<float>::max(),
                      std::numeric_limits<float>::max(),
                      std::numeric_limits<float>::max());
    QVector3D maximum(-std::numeric_limits<float>::max(),
                      -std::numeric_limits<float>::max(),
                      -std::numeric_limits<float>::max());
    for (const QVector3D &p : m_sourcePositions) {
        minimum.setX(qMin(minimum.x(), p.x()));
        minimum.setY(qMin(minimum.y(), p.y()));
        minimum.setZ(qMin(minimum.z(), p.z()));
        maximum.setX(qMax(maximum.x(), p.x()));
        maximum.setY(qMax(maximum.y(), p.y()));
        maximum.setZ(qMax(maximum.z(), p.z()));
    }
    const float height = maximum.y() - minimum.y();
    const QVector3D faceCenter((minimum.x() + maximum.x()) * 0.5f,
                               maximum.y() - height * 0.13f,
                               (minimum.z() + maximum.z()) * 0.5f);
    m_cameraPan = (faceCenter - m_center) * m_modelScale;
    m_distance = 0.72f;
    m_yaw = 0.0f;
    m_pitch = 0.0f;
    update();
}

void Preview3D::frameFullBody()
{
    m_cameraPan = QVector3D();
    m_distance = 3.0f;
    m_yaw = 0.0f;
    m_pitch = 0.0f;
    update();
}

void Preview3D::setFrontView()
{
    m_yaw = 0.0f;
    m_pitch = 0.0f;
    update();
}

void Preview3D::setSideView()
{
    m_yaw = 90.0f;
    m_pitch = 0.0f;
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
    m_glReady = true;
    if (!m_vertices.isEmpty()) uploadMesh();
    for (auto &garment : m_garments) uploadGarmentResource(garment.get(), true);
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

bool Preview3D::addFittedGarmentProxy(const QString &proxyPath,
                                           const QString &referenceBaseMeshPath,
                                           QString *error)
{
    auto candidate = std::make_unique<GarmentGpuResource>();
    if (!createFittedGarmentComponent(proxyPath, referenceBaseMeshPath,
                                      &candidate->component, error))
        return false;
    candidate->proxyPath = QFileInfo(proxyPath).absoluteFilePath();
    candidate->referenceBaseMeshPath = QFileInfo(referenceBaseMeshPath).absoluteFilePath();
    if (m_glReady) {
        makeCurrent();
        const bool uploaded = uploadGarmentResource(candidate.get(), true);
        if (!uploaded) {
            releaseGarmentResource(candidate.get());
            doneCurrent();
            if (error) *error = "Garment OpenGL upload failed.";
            return false;
        }
        doneCurrent();
    }
    m_garments.push_back(std::move(candidate));
    if (error) error->clear();
    update();
    return true;
}


bool Preview3D::buildSkeletonSkinningMatrices(
    makeskin::SkeletonDocument *skeleton,
    const QHash<QString,QMatrix4x4> &localPose,
    QHash<QString,QMatrix4x4> *boneMatrices, QString *error, float rigScaleFactor) const
{
    if (!skeleton || !boneMatrices) {
        if (error) *error=QStringLiteral("Skeleton or skinning matrix output is null.");
        return false;
    }
    if (m_sourcePositions.isEmpty() || m_jointVertexGroups.isEmpty()) {
        if (error) *error=QStringLiteral("Load a MakeHuman hm08 OBJ with joint-* groups first.");
        return false;
    }
    const QVector<QVector3D> shapedPositions=currentDeformedSourcePositions();
    if (shapedPositions.size()!=m_sourcePositions.size()) {
        if (error) *error=QStringLiteral("Shaped source vertex count changed unexpectedly.");
        return false;
    }
    if (!skeleton->resolveAgainstMesh(shapedPositions,m_jointVertexGroups,rigScaleFactor,error))
        return false;
    return skeleton->buildSkinningMatrices(localPose,boneMatrices,error);
}

bool Preview3D::applyGarmentBonePose(const QHash<QString, QMatrix4x4> &boneMatrices,
                                        QString *error)
{
    if (m_garments.empty()) {
        if (error) *error = "No fitted garment components are attached.";
        return false;
    }
    if (m_glReady) makeCurrent();
    for (auto &garment : m_garments) {
        if (!garment || !garment->component) continue;
        if (!garment->component->applyBonePose(boneMatrices, error)) {
            if (m_glReady) doneCurrent();
            return false;
        }
        if (m_glReady && !uploadGarmentResource(garment.get(), false)) {
            if (m_glReady) doneCurrent();
            if (error) *error = "Failed to upload skinned garment vertex positions.";
            return false;
        }
    }
    if (m_glReady) doneCurrent();
    update();
    if (error) error->clear();
    return true;
}

bool Preview3D::uploadGarmentResource(GarmentGpuResource *resource, bool uploadIndices)
{
    if (!m_glReady || !resource || !resource->component || !resource->component->isValid())
        return false;
    const auto &vertices = resource->component->vertices();
    const auto &indices = resource->component->indices();
    if (vertices.isEmpty() || indices.isEmpty()) return false;
    struct GpuVertex { float px, py, pz, nx, ny, nz, u, v; };
    QVector<GpuVertex> packed;
    packed.reserve(vertices.size());
    for (const auto &v : vertices)
        packed.append({v.position.x(), v.position.y(), v.position.z(),
                       v.normal.x(), v.normal.y(), v.normal.z(), v.uv.x(), v.uv.y()});

    if (!resource->vao) glGenVertexArrays(1, &resource->vao);
    if (!resource->vertexBuffer) glGenBuffers(1, &resource->vertexBuffer);
    if (uploadIndices && !resource->indexBuffer) glGenBuffers(1, &resource->indexBuffer);
    if (!resource->vao || !resource->vertexBuffer || (uploadIndices && !resource->indexBuffer))
        return false;

    glBindVertexArray(resource->vao);
    glBindBuffer(GL_ARRAY_BUFFER, resource->vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, packed.size() * int(sizeof(GpuVertex)),
                 packed.constData(), GL_DYNAMIC_DRAW);
    if (uploadIndices) {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, resource->indexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * int(sizeof(quint32)),
                     indices.constData(), GL_STATIC_DRAW);
    }
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GpuVertex),
                          reinterpret_cast<const void *>(offsetof(GpuVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(GpuVertex),
                          reinterpret_cast<const void *>(offsetof(GpuVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(GpuVertex),
                          reinterpret_cast<const void *>(offsetof(GpuVertex, u)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (uploadIndices) {
        for (auto it = resource->textures.begin(); it != resource->textures.end(); ++it)
            if (it.value()) glDeleteTextures(1, &it.value());
        resource->textures.clear();
        for (auto it = resource->component->materialTextures().cbegin();
             it != resource->component->materialTextures().cend(); ++it) {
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
            resource->textures.insert(it.key(), texture);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    return true;
}

void Preview3D::releaseGarmentResource(GarmentGpuResource *resource)
{
    if (!resource) return;
    for (auto it = resource->textures.begin(); it != resource->textures.end(); ++it)
        if (it.value()) glDeleteTextures(1, &it.value());
    resource->textures.clear();
    if (resource->indexBuffer) glDeleteBuffers(1, &resource->indexBuffer);
    if (resource->vertexBuffer) glDeleteBuffers(1, &resource->vertexBuffer);
    if (resource->vao) glDeleteVertexArrays(1, &resource->vao);
    resource->indexBuffer = resource->vertexBuffer = resource->vao = 0;
}

void Preview3D::refreshGarmentFits()
{
    if (m_garments.empty()) return;
    if (m_glReady) makeCurrent();
    for (auto &garment : m_garments) {
        if (!garment || !garment->component) continue;
        QVector<QVector3D> fitted;
        QString error;
        if (!fitProxyComponent(garment->proxyPath, garment->referenceBaseMeshPath,
                               &fitted, &error)) {
            qWarning() << "Garment refit skipped:" << error;
            continue;
        }
        if (!garment->component->applyFittedPositions(fitted, &error)) {
            qWarning() << "Garment update skipped:" << error;
            continue;
        }
        if (m_glReady && !uploadGarmentResource(garment.get(), false))
            qWarning() << "Garment vertex-buffer refresh failed.";
    }
    if (m_glReady) doneCurrent();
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
                         tr("Load a MakeHuman OBJ model to begin. The preview will display the current UV composite on the mesh."));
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

    // Each garment has independent GPU buffers and material textures.
    for (const auto &garment : m_garments) {
        if (!garment || !garment->component || !garment->vao) continue;
        glBindVertexArray(garment->vao);
        for (const auto &range : garment->component->materialRanges()) {
            const GLuint texture = garment->textures.value(range.name, 0);
            m_program.setUniformValue("uHasTexture", texture != 0);
            glBindTexture(GL_TEXTURE_2D, texture);
            const quintptr offset = quintptr(range.firstIndex) * sizeof(quint32);
            glDrawElements(GL_TRIANGLES, range.indexCount, GL_UNSIGNED_INT,
                           reinterpret_cast<const void *>(offset));
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glBindVertexArray(0);
    m_program.release();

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
    event->accept();
}

void Preview3D::mouseMoveEvent(QMouseEvent *event)
{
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
    for (auto &garment : m_garments)
        releaseGarmentResource(garment.get());
    if (m_texture) glDeleteTextures(1, &m_texture);
    m_texture = 0;
    for (auto it = m_materialTextures.begin(); it != m_materialTextures.end(); ++it) {
        if (it.value()) glDeleteTextures(1, &it.value());
    }
    m_materialTextures.clear();
    m_indexBuffer.destroy();
    m_vertexBuffer.destroy();
    m_vao.destroy();
    m_glReady = false;
}
