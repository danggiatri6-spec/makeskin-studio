import { describe, expect, it } from "vitest";
import { analyzeObjDocument, parseObjDocument } from "../src/mesh/meshCanonicalizer";

describe("OBJ canonical mesh diagnostics", () => {
  it("parses positions, UVs, normals, groups and negative indices", () => {
    const obj = `o Body
v 0 0 0
v 1 0 0
v 0 1 0
vt 0 0
vt 1 0
vt 0 1
vn 0 0 1
g torso
usemtl skin
f -3/1/1 -2/2/1 -1/3/1
`;
    const document = parseObjDocument(obj);
    expect(document.positions).toHaveLength(3);
    expect(document.texcoords).toHaveLength(3);
    expect(document.faces[0].corners.map((corner) => corner.position)).toEqual([0, 1, 2]);
    expect(document.faces[0].groups).toEqual(["torso"]);
    expect(document.faces[0].materialName).toBe("skin");
    expect(analyzeObjDocument(document).triangleCount).toBe(1);
  });

  it("reports disconnected components without assuming they are disposable", () => {
    const obj = `v 0 0 0
v 1 0 0
v 0 1 0
v 4 0 0
v 5 0 0
v 4 1 0
f 1 2 3
f 4 5 6
`;
    const report = analyzeObjDocument(parseObjDocument(obj));
    expect(report.components).toHaveLength(2);
    expect(report.warnings.some((warning) => warning.includes("Disconnected anatomy may be intentional"))).toBe(true);
    expect(report.destructiveCleanupAllowed).toBe(false);
  });

  it("detects duplicate coincident triangles and degenerate triangles", () => {
    const obj = `v 0 0 0
v 1 0 0
v 0 1 0
v 0 0 0
v 1 0 0
v 0 1 0
v 2 2 2
f 1 2 3
f 4 5 6
f 1 1 7
`;
    const report = analyzeObjDocument(parseObjDocument(obj));
    expect(report.duplicateTriangleCount).toBe(1);
    expect(report.degenerateTriangleCount).toBe(1);
    expect(report.destructiveCleanupAllowed).toBe(false);
  });

  it("flags nearby similarly oriented faces in separate components for review", () => {
    const obj = `v 0 0 0
v 1 0 0
v 0 1 0
v 0 0 0.001
v 1 0 0.001
v 0 1 0.001
f 1 2 3
f 4 5 6
`;
    const report = analyzeObjDocument(parseObjDocument(obj));
    expect(report.nearSurfaceComponentPairs).toHaveLength(1);
    expect(report.nearSurfaceComponentPairs[0].matchingTrianglePairs).toBe(1);
    expect(report.nearSurfaceComponentPairs[0].reviewCandidate).toBe(false);
    expect(report.destructiveCleanupAllowed).toBe(false);
  });

  it("scores shell-review evidence transparently without declaring a shell or enabling deletion", () => {
    const obj = `v 0 0 0
v 1 0 0
v 0 1 0
v 0 0 0.0001
v 1 0 0.0001
v 0 1 0.0001
g outer_shell
f 1 2 3
f 1 2 3
f 1 2 3
g body
f 4 5 6
f 4 5 6
f 4 5 6
`;
    const report = analyzeObjDocument(parseObjDocument(obj));
    expect(report.nearSurfaceComponentPairs).toHaveLength(1);
    const pair = report.nearSurfaceComponentPairs[0];
    expect(pair.reviewPriority).toBe(true);
    expect(pair.reviewScore).toBeGreaterThanOrEqual(50);
    expect(pair.reviewSignals.some((signal) => signal.includes("naming hint"))).toBe(true);
    expect(report.destructiveCleanupAllowed).toBe(false);
  });

  it("does not silently accept invalid or forward indices", () => {
    const document = parseObjDocument("v 0 0 0\nf 1 2 3");
    expect(document.faces).toHaveLength(0);
    expect(document.warnings.some((warning) => warning.includes("invalid or forward OBJ index"))).toBe(true);
  });
});
