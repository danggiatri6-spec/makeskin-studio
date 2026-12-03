# MakeHuman Proxy Vertex Fitting Core

Date: 2026-12-03

## Goal

Implement the geometry mapping stage that turns a MakeHuman \`.proxy\` or \`.mhclo\`
component definition into positions fitted to a deformed MakeHuman basemesh.

This is the first real fitting-engine milestone. It is deliberately separated from
the OpenGL preview so that parser and coordinate behavior can be tested without a
GPU or Qt window.

## Format behavior implemented

The parser reads the official text format:

- \`obj_file\`, optional \`material\`, \`name\`, \`uuid\`, \`basemesh\`, author,
  license and description metadata.
- \`x_scale\`, \`y_scale\`, and \`z_scale\` reference pairs and their rest distances.
- \`verts 0\` mapping blocks.
- Exact mappings with one basemesh vertex index.
- Weighted mappings with three basemesh indices, three interpolation weights,
  and three offset values.
- \`delete_verts\` singleton indices and inclusive ranges.

A mapping row count must equal the proxy OBJ's source position vertex count. Every
referenced basemesh index is bounds-checked before any fitted output is returned.
Malformed rows, zero-sum weights, invalid scale references, unsupported shear
directives, and mismatched vertex counts fail with explicit errors.

## Fitting equation

For an exact mapping:

\`P = B[v0]\`

For a weighted mapping:

\`P = w0 B[v0] + w1 B[v1] + w2 B[v2] + S d\`

where \`B\` is the currently deformed basemesh, \`d\` is the stored proxy offset,
and \`S\` is the diagonal scale matrix. For each declared axis scale:

\`S[a,a] = abs(B[i][a] - B[j][a]) / referenceDistance\`

Unspecified axes use a scale factor of 1. This matches MakeHuman's scale-based
offset transform. Exact one-vertex mappings do not add offsets.

## Important compatibility rules

- The caller must first establish that the proxy's declared basemesh identifier and
  topology match the active base mesh. A matching vertex count alone is not proof
  of identical topology or vertex order.
- The caller must supply the proxy OBJ's *source position count*, not its expanded
  render-vertex count. OBJ render vertices may be duplicated at UV/normal seams.
- The current implementation parses and returns fitted positions; it does not yet
  rewrite the proxy OBJ, recompute render normals, or attach the component to the
  OpenGL scene.
- MakeHuman shear directives are detected and rejected rather than silently ignored.
  Full shear matrix support is a later milestone.
- \`delete_verts\` is parsed as basemesh masking metadata. Body-face masking and
  overlap removal are not yet applied by the preview renderer.
- Bone weights/rigging are not the same as proxy-to-basemesh fitting weights and
  remain outside this milestone.

## Tests

\`MhProxyDocumentTests\` covers:
- metadata and relative OBJ/MHMAT path resolution;
- exact and three-point weighted mappings;
- axis-scaled offsets;
- inclusive \`delete_verts\` ranges;
- mapping-count mismatch and malformed mapping rejection.

The test target already exists in CMake and is built as part of the normal test suite.

## Next integration milestone

1. Load base OBJ source positions and preserve source-index to render-vertex mapping.
2. Load a component proxy definition and its referenced OBJ.
3. Verify basemesh ID/topology and mapping count before fitting.
4. Fit proxy source positions against the active gender/body morph result.
5. Update the proxy render mesh positions and recalculate normals.
6. Extend Preview3D from one mesh to multiple independently materialed parts.
7. Apply body masking from \`delete_verts\` only after face-index compatibility is proven.

Until those steps are complete, the engine is a tested geometry core, not yet a complete
assembled-avatar feature.


## Upstream format compatibility correction (2026-12-03)

A source-level comparison with MakeHuman Community's `makehuman/shared/proxy.py`
identified two important ASCII parser rules, now reflected in this branch:

- Blank lines do **not** terminate the active `verts`, `weights`, or
  `delete_verts` data section.
- A three-reference mapping row may contain six numeric fields
  (three indices + three weights) with an implicit zero offset, or nine fields
  when an explicit XYZ offset is supplied.

The tests now include blank lines inside the data block and both mapping row forms.
This avoids rejecting valid proxy files or losing rows after a blank line.
The upstream implementation also uses a full affine transformation matrix for
shear-based proxies; this branch continues to reject those directives until the
matrix construction is implemented and tested.


## Preview3D CPU fitting bridge (2026-12-03)

`Preview3D::fitProxyComponent` now connects the proxy document reader to the
currently loaded avatar state. It:

1. Requires a loaded basemesh and matching `basemesh` identifier.
2. Resolves the proxy's referenced OBJ and counts its source `v` positions.
3. Evaluates the active direct and channel morphs using the same blend pipeline
   used by the body preview.
4. Runs the proxy mapping against those deformed body coordinates.
5. Returns fitted component source positions to the caller.

The Preview3D test fixture exercises this bridge using a small hm08-labelled base
mesh and a three-vertex component. The method is CPU-only and intentionally does
not yet add the component's UVs, triangles, materials, normals, or draw calls to
the OpenGL scene. Multi-part rendering remains a separate next milestone.


The Preview3D integration test now includes a temporary component OBJ and matching
proxy definition. It verifies that source vertex counting, basemesh identity checking,
relative OBJ resolution, and the CPU fitting bridge work together without replacing
the active body preview. The test target links `MhProxyDocument.cpp` explicitly.
