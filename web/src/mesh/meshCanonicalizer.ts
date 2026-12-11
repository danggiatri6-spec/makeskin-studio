export type ObjCorner = {
  position: number;
  uv: number | null;
  normal: number | null;
};

export type ObjFace = {
  sourceLine: number;
  corners: ObjCorner[];
  objectName: string;
  groups: string[];
  materialName: string | null;
  smoothingGroup: string | null;
};

export type ObjDocument = {
  positions: Array<[number, number, number]>;
  texcoords: Array<[number, number, number]>;
  normals: Array<[number, number, number]>;
  faces: ObjFace[];
  warnings: string[];
};

export type MeshComponentReport = {
  id: number;
  faceCount: number;
  uniquePositionCount: number;
  boundsMin: [number, number, number];
  boundsMax: [number, number, number];
  objectNames: string[];
  groupNames: string[];
  materialNames: string[];
  metadataHint: boolean;
};

export type NearSurfaceComponentPair = {
  componentA: number;
  componentB: number;
  matchingTrianglePairs: number;
  minimumCentroidDistance: number;
  reviewCandidate: boolean;
  reviewScore: number;
  reviewPriority: boolean;
  reviewSignals: string[];
};

export type MeshAnalysisReport = {
  positionCount: number;
  texcoordCount: number;
  normalCount: number;
  polygonCount: number;
  triangleCount: number;
  components: MeshComponentReport[];
  duplicateTriangleCount: number;
  nearSurfaceComponentPairs: NearSurfaceComponentPair[];
  degenerateTriangleCount: number;
  missingUvCornerCount: number;
  metadataHints: string[];
  warnings: string[];
  destructiveCleanupAllowed: false;
};

const finite = (value: number) => Number.isFinite(value);
const shellHint = /(^|[._ -])(outer|shell|helper|proxy|collision|cage|hidden|aux)([._ -]|$)/i;

function resolveIndex(raw: string, count: number): number | null {
  if (!raw) return null;
  const value = Number.parseInt(raw, 10);
  if (!Number.isInteger(value) || value === 0) return null;
  const index = value > 0 ? value - 1 : count + value;
  return index >= 0 && index < count ? index : null;
}

/** Parses OBJ records without welding, reordering, or rewriting source indices. */
export function parseObjDocument(source: string): ObjDocument {
  const document: ObjDocument = {
    positions: [], texcoords: [], normals: [], faces: [], warnings: [],
  };
  let objectName = "default";
  let groups: string[] = [];
  let materialName: string | null = null;
  let smoothingGroup: string | null = null;

  source.split(/\r?\n/).forEach((rawLine, index) => {
    const line = rawLine.trim();
    if (!line || line.startsWith("#")) return;
    const commentAt = line.indexOf("#");
    const clean = (commentAt >= 0 ? line.slice(0, commentAt) : line).trim();
    if (!clean) return;
    const splitAt = clean.search(/\s/);
    const keyword = splitAt < 0 ? clean : clean.slice(0, splitAt);
    const payload = splitAt < 0 ? "" : clean.slice(splitAt).trim();
    const values = payload.split(/\s+/).filter(Boolean);

    if (keyword === "v" || keyword === "vn") {
      const coords = values.slice(0, 3).map(Number);
      if (coords.length < 3 || !coords.every(finite)) {
        document.warnings.push(`Line ${index + 1}: invalid ${keyword} record.`);
        return;
      }
      (keyword === "v" ? document.positions : document.normals).push([coords[0], coords[1], coords[2]]);
      return;
    }
    if (keyword === "vt") {
      const coords = values.slice(0, 3).map(Number);
      if (coords.length < 2 || !coords.every(finite)) {
        document.warnings.push(`Line ${index + 1}: invalid vt record.`);
        return;
      }
      document.texcoords.push([coords[0], coords[1], coords[2] ?? 0]);
      return;
    }
    if (keyword === "o") { objectName = payload || "unnamed"; return; }
    if (keyword === "g") { groups = values; return; }
    if (keyword === "usemtl") { materialName = payload || null; return; }
    if (keyword === "s") { smoothingGroup = payload && payload !== "off" && payload !== "0" ? payload : null; return; }
    if (keyword !== "f") return;

    if (values.length < 3) {
      document.warnings.push(`Line ${index + 1}: face has fewer than three corners.`);
      return;
    }
    const corners: ObjCorner[] = [];
    let invalid = false;
    for (const token of values) {
      const parts = token.split("/");
      const position = resolveIndex(parts[0] ?? "", document.positions.length);
      const uv = parts.length > 1 && parts[1] !== "" ? resolveIndex(parts[1], document.texcoords.length) : null;
      const normal = parts.length > 2 && parts[2] !== "" ? resolveIndex(parts[2], document.normals.length) : null;
      if (position === null || (parts.length > 1 && parts[1] !== "" && uv === null) ||
          (parts.length > 2 && parts[2] !== "" && normal === null)) {
        invalid = true;
        break;
      }
      corners.push({ position, uv, normal });
    }
    if (invalid) {
      document.warnings.push(`Line ${index + 1}: face contains an invalid or forward OBJ index.`);
      return;
    }
    document.faces.push({
      sourceLine: index + 1, corners, objectName, groups: [...groups],
      materialName, smoothingGroup,
    });
  });

  if (document.positions.length === 0) document.warnings.push("No valid vertex positions were found.");
  if (document.faces.length === 0) document.warnings.push("No valid polygon faces were found.");
  return document;
}

type Triangle = {
  face: ObjFace;
  faceIndex: number;
  positions: [number, number, number];
  points: [[number, number, number], [number, number, number], [number, number, number]];
};

function trianglesOf(document: ObjDocument): Triangle[] {
  const triangles: Triangle[] = [];
  document.faces.forEach((face, faceIndex) => {
    for (let i = 1; i < face.corners.length - 1; i++) {
      const corners = [face.corners[0], face.corners[i], face.corners[i + 1]];
      const points = corners.map((corner) => document.positions[corner.position]) as Triangle["points"];
      triangles.push({ face, faceIndex, positions: corners.map((corner) => corner.position) as Triangle["positions"], points });
    }
  });
  return triangles;
}

function triangleAreaSquared(points: Triangle["points"]): number {
  const [a, b, c] = points;
  const ab = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
  const ac = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
  const cross = [
    ab[1] * ac[2] - ab[2] * ac[1],
    ab[2] * ac[0] - ab[0] * ac[2],
    ab[0] * ac[1] - ab[1] * ac[0],
  ];
  return cross[0] ** 2 + cross[1] ** 2 + cross[2] ** 2;
}

function quantizedPoint(point: number[], epsilon: number): string {
  return point.map((value) => Math.round(value / epsilon)).join(",");
}

function triangleGeometryKey(points: Triangle["points"], epsilon: number): string {
  return points.map((point) => quantizedPoint(point, epsilon)).sort().join("|");
}

class DisjointSet {
  private parent: number[];
  private rank: number[];
  constructor(size: number) {
    this.parent = Array.from({ length: size }, (_, i) => i);
    this.rank = Array.from({ length: size }, () => 0);
  }
  find(value: number): number {
    if (this.parent[value] !== value) this.parent[value] = this.find(this.parent[value]);
    return this.parent[value];
  }
  union(a: number, b: number): void {
    let ra = this.find(a), rb = this.find(b);
    if (ra === rb) return;
    if (this.rank[ra] < this.rank[rb]) [ra, rb] = [rb, ra];
    this.parent[rb] = ra;
    if (this.rank[ra] === this.rank[rb]) this.rank[ra]++;
  }
}

export function analyzeObjDocument(document: ObjDocument, epsilon = 1e-6): MeshAnalysisReport {
  const triangles = trianglesOf(document);
  let duplicateTriangleCount = 0;
  let degenerateTriangleCount = 0;
  let missingUvCornerCount = 0;
  const faceComponent = new DisjointSet(document.faces.length);
  const firstFaceByPosition = new Map<number, number>();
  const componentPositions = new Map<number, Set<number>>();
  const componentFaces = new Map<number, Set<number>>();

  document.faces.forEach((face, faceIndex) => {
    for (const corner of face.corners) {
      const previous = firstFaceByPosition.get(corner.position);
      if (previous !== undefined) faceComponent.union(faceIndex, previous);
      else firstFaceByPosition.set(corner.position, faceIndex);
      if (corner.uv === null) missingUvCornerCount++;
    }
  });

  document.faces.forEach((face, faceIndex) => {
    const root = faceComponent.find(faceIndex);
    if (!componentPositions.has(root)) componentPositions.set(root, new Set());
    if (!componentFaces.has(root)) componentFaces.set(root, new Set());
    componentFaces.get(root)!.add(faceIndex);
    face.corners.forEach((corner) => componentPositions.get(root)!.add(corner.position));
  });

  const bounds = new Map<number, { min: [number, number, number]; max: [number, number, number]; objects: Set<string>; groups: Set<string>; materials: Set<string> }>();
  for (const [root, positionSet] of componentPositions) {
    const min: [number, number, number] = [Infinity, Infinity, Infinity];
    const max: [number, number, number] = [-Infinity, -Infinity, -Infinity];
    for (const positionIndex of positionSet) {
      const p = document.positions[positionIndex];
      for (let axis = 0; axis < 3; axis++) {
        min[axis] = Math.min(min[axis], p[axis]);
        max[axis] = Math.max(max[axis], p[axis]);
      }
    }
    const faceSet = componentFaces.get(root)!;
    const objects = new Set<string>(), groups = new Set<string>(), materials = new Set<string>();
    for (const faceIndex of faceSet) {
      const face = document.faces[faceIndex];
      objects.add(face.objectName);
      face.groups.forEach((group) => groups.add(group));
      if (face.materialName) materials.add(face.materialName);
    }
    bounds.set(root, { min, max, objects, groups, materials });
  }

  const scale = document.positions.reduce((sum, p) => sum + p[0] ** 2 + p[1] ** 2 + p[2] ** 2, 0);
  const areaTolerance = Math.max(scale / Math.max(document.positions.length, 1), 1) * 1e-20;
  const duplicateMap = new Map<string, number>();
  for (const triangle of triangles) {
    if (triangleAreaSquared(triangle.points) <= areaTolerance) degenerateTriangleCount++;
    const key = triangleGeometryKey(triangle.points, epsilon);
    const count = duplicateMap.get(key) ?? 0;
    if (count > 0) duplicateTriangleCount++;
    duplicateMap.set(key, count + 1);
  }

  const componentRoots = [...componentFaces.keys()];
  const componentEntries = componentRoots.map((root, id) => {
    const item = bounds.get(root)!;
    const objectNames = [...item.objects].sort();
    const groupNames = [...item.groups].sort();
    const materialNames = [...item.materials].sort();
    return {
      root,
      report: {
        id: id + 1,
        faceCount: componentFaces.get(root)!.size,
        uniquePositionCount: componentPositions.get(root)!.size,
        boundsMin: item.min,
        boundsMax: item.max,
        objectNames,
        groupNames,
        materialNames,
        metadataHint: [...objectNames, ...groupNames, ...materialNames].some((name) => shellHint.test(name)),
      },
    };
  }).sort((a, b) => b.report.faceCount - a.report.faceCount);
  const components = componentEntries.map((entry) => entry.report);
  const componentIdByRoot = new Map(componentEntries.map((entry) => [entry.root, entry.report.id]));

  const min = [Infinity, Infinity, Infinity];
  const max = [-Infinity, -Infinity, -Infinity];
  for (const point of document.positions) for (let axis = 0; axis < 3; axis++) {
    min[axis] = Math.min(min[axis], point[axis]);
    max[axis] = Math.max(max[axis], point[axis]);
  }
  const diagonal = Math.hypot(max[0] - min[0], max[1] - min[1], max[2] - min[2]);
  const surfaceTolerance = Math.max(diagonal * 0.002, epsilon * 10);
  const bins = new Map<string, Array<{ triangle: Triangle; componentRoot: number; centroid: [number, number, number]; normal: [number, number, number]; area: number }>>();
  const pairStats = new Map<string, { componentA: number; componentB: number; count: number; minDistance: number }>();
  const cell = (value: number) => Math.floor(value / surfaceTolerance);
  const binKey = (x: number, y: number, z: number) => `${x},${y},${z}`;
  for (const triangle of triangles) {
    const root = faceComponent.find(triangle.faceIndex);
    const [a, b, cPoint] = triangle.points;
    const ab = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
    const ac = [cPoint[0] - a[0], cPoint[1] - a[1], cPoint[2] - a[2]];
    const cross = [
      ab[1] * ac[2] - ab[2] * ac[1],
      ab[2] * ac[0] - ab[0] * ac[2],
      ab[0] * ac[1] - ab[1] * ac[0],
    ];
    const length = Math.hypot(cross[0], cross[1], cross[2]);
    const area = length * 0.5;
    if (length === 0) continue;
    const current = {
      triangle,
      componentRoot: root,
      centroid: [(a[0] + b[0] + cPoint[0]) / 3, (a[1] + b[1] + cPoint[1]) / 3, (a[2] + b[2] + cPoint[2]) / 3] as [number, number, number],
      normal: [cross[0] / length, cross[1] / length, cross[2] / length] as [number, number, number],
      area,
    };
    const bx = cell(current.centroid[0]), by = cell(current.centroid[1]), bz = cell(current.centroid[2]);
    for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) for (let dz = -1; dz <= 1; dz++) {
      const nearby = bins.get(binKey(bx + dx, by + dy, bz + dz)) ?? [];
      for (const previous of nearby) {
        if (previous.componentRoot === root) continue;
        const distance = Math.hypot(
          current.centroid[0] - previous.centroid[0],
          current.centroid[1] - previous.centroid[1],
          current.centroid[2] - previous.centroid[2],
        );
        if (distance > surfaceTolerance) continue;
        const normalAgreement = Math.abs(
          current.normal[0] * previous.normal[0] +
          current.normal[1] * previous.normal[1] +
          current.normal[2] * previous.normal[2],
        );
        const areaRatio = current.area / previous.area;
        if (normalAgreement < 0.96 || areaRatio < 0.5 || areaRatio > 2) continue;
        const aId = componentIdByRoot.get(root) ?? 0;
        const bId = componentIdByRoot.get(previous.componentRoot) ?? 0;
        const componentA = Math.min(aId, bId), componentB = Math.max(aId, bId);
        const key = `${componentA}:${componentB}`;
        const stat = pairStats.get(key) ?? { componentA, componentB, count: 0, minDistance: Infinity };
        stat.count++;
        stat.minDistance = Math.min(stat.minDistance, distance);
        pairStats.set(key, stat);
      }
    }
    const key = binKey(bx, by, bz);
    if (!bins.has(key)) bins.set(key, []);
    bins.get(key)!.push(current);
  }
  const componentById = new Map(components.map((component) => [component.id, component]));
  const nearSurfaceComponentPairs = [...pairStats.values()]
    .sort((a, b) => b.count - a.count)
    .map((pair) => {
      const a = componentById.get(pair.componentA)!;
      const b = componentById.get(pair.componentB)!;
      const signals: string[] = [];
      let reviewScore = 0;
      if (pair.count >= 10) { reviewScore += 50; signals.push("10+ nearby similarly oriented triangle pairs"); }
      else if (pair.count >= 3) { reviewScore += 35; signals.push("3+ nearby similarly oriented triangle pairs"); }
      if (a.metadataHint || b.metadataHint) { reviewScore += 20; signals.push("OBJ metadata contains an auxiliary-geometry naming hint"); }
      const smaller = Math.min(a.faceCount, b.faceCount);
      const larger = Math.max(a.faceCount, b.faceCount);
      if (larger > 0 && smaller / larger >= 0.05 && smaller / larger <= 0.8) {
        reviewScore += 15;
        signals.push("component face counts have a plausible secondary-surface ratio");
      }
      if (diagonal > 0 && pair.minDistance / diagonal <= 0.0005) {
        reviewScore += 15;
        signals.push("minimum centroid gap is very small relative to mesh bounds");
      }
      return {
        componentA: pair.componentA,
        componentB: pair.componentB,
        matchingTrianglePairs: pair.count,
        minimumCentroidDistance: pair.minDistance,
        reviewCandidate: pair.count >= 3,
        reviewScore: Math.min(reviewScore, 100),
        reviewPriority: reviewScore >= 50,
        reviewSignals: signals,
      };
    });

  const metadataHints = components.filter((component) => component.metadataHint)
    .map((component) => `Component ${component.id} has an OBJ name suggesting auxiliary geometry; this is a review hint, not proof.`);
  const warnings = [...document.warnings];
  if (duplicateTriangleCount > 0) warnings.push(`${duplicateTriangleCount} duplicate/coincident triangles detected; inspect before removal.`);
  if (nearSurfaceComponentPairs.length > 0) warnings.push(`${nearSurfaceComponentPairs.length} component pair(s) contain nearby, similarly oriented surface triangles; these are review candidates, not proof of an outer shell.`);
  if (degenerateTriangleCount > 0) warnings.push(`${degenerateTriangleCount} zero-area or near-zero-area triangles detected.`);
  if (components.length > 1) warnings.push(`${components.length} connected components detected. Disconnected anatomy may be intentional.`);
  if (missingUvCornerCount > 0) warnings.push(`${missingUvCornerCount} face corners have no UV coordinate.`);

  return {
    positionCount: document.positions.length,
    texcoordCount: document.texcoords.length,
    normalCount: document.normals.length,
    polygonCount: document.faces.length,
    triangleCount: triangles.length,
    components,
    duplicateTriangleCount,
    nearSurfaceComponentPairs,
    degenerateTriangleCount,
    missingUvCornerCount,
    metadataHints,
    warnings,
    destructiveCleanupAllowed: false,
  };
}
