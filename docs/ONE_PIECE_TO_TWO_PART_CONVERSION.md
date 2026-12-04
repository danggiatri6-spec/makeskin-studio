# One-Piece to Head + Body Conversion Design

## Current source-mesh finding

The bundled MakeHuman hm08 base OBJ is a single full-body mesh. Its primary surface is grouped as `body`, with additional helper groups and joint marker geometry; it does not provide ready-made semantic `head` and `body` surface groups. Therefore, splitting by OBJ group name is not a valid head/body conversion.

## Required conversion pipeline

1. Parse the source OBJ while preserving position, UV, normal, face winding, and source indices.
2. Build an explicit anatomical split boundary on the source mesh. The boundary must be represented as a reviewed mesh-space seam, not an arbitrary texture-space horizontal crop.
3. Partition triangles into Head and Body. Triangles intersecting the seam must be clipped and their position/UV/normal attributes interpolated so both parts share a watertight, matching seam loop.
4. Generate two output mesh parts with stable material identifiers `HeadSkin` and `BodySkin`. Preserve a reversible source-index map so later morph/rig/animation conversion can refer back to the source.
5. For every output triangle, create a remap record from its original atlas UVs to the destination part UVs. Feed these records to `TwoPartSkinRemapper`; do not infer the split by cropping the image.
6. Preview both mesh parts together in the 3D viewport while the Head and Body texture editors remain independently editable. Their material bindings must be distinct and the one-piece source remains available for rollback.
7. Export the two meshes, two textures, material definitions, source mapping, seam metadata, and a conversion manifest with source hash and profile version.

## Acceptance criteria

- The two parts share the same seam positions within a defined numeric tolerance and have no missing or overlapping seam faces.
- Head and Body triangle UV maps cover their respective surface regions without unintended holes; texture dilation is confined to each part's UV islands.
- A round-trip test can reconstruct the original face ownership and source indices.
- The 3D preview shows both parts in their correct relative positions and applies the correct independent skin texture to each.
- Conversion never overwrites the source one-piece mesh or atlas.

## Implementation status (2026-12-03)

The desktop UI currently exposes a Head + Body mode, two independent UV editor widgets, and material-slot selectors. These are editor surfaces only; selecting the mode does **not** partition the hm08 atlas, generate head/body UV sets, populate either target image, or create two material regions on the bundled mesh.

The current bundled hm08 preview is intentionally body-only and has one visible OBJ material range. Therefore, it cannot yet demonstrate two different skin textures on the stock hm08 mesh. The material-slot selectors only bind images to material names already present in the loaded OBJ; they do not create a semantic anatomical split.

The current texture export command exports the active target only. It must not be described as an automatic combined conversion or as a completed two-part export.

### Required implementation order

1. **Anatomical ownership map:** add a versioned, reviewed hm08 face-ownership/seam profile. Each source triangle must be explicitly assigned to Head or Body. Do not infer ownership from a guessed Y coordinate, UV rectangle, helper groups, or the single `body` OBJ group.
2. **UV partition builder:** read OBJ position/UV/normal indices and the ownership profile; preserve source-face identity and UV seams; generate independent normalized Head and Body UV sets. Define seam-crossing behavior and tests before generating output.
3. **Atlas remap:** generate `RemapTriangle` records from the original atlas UVs to each target UV set and use `TwoPartSkinRemapper` for rasterization and per-island dilation.
4. **Preview binding:** create two real material ranges on the same source mesh (without requiring mesh splitting), then bind Head and Body target images to those ranges. Validate that both slots exist and differ.
5. **Two-target workflow:** initialize target editors from the generated remap, retain independent edits, and export both PNGs plus material/manifest metadata in one operation.
6. **Optional later mesh split:** only after the two-texture path works, add separate head/body mesh export with seam clipping and reversible source-index maps.

### Acceptance tests

- Every visible source triangle has exactly one owner; no triangle is silently dropped or assigned twice.
- Head and Body UV islands are non-overlapping within each output atlas and remain inside [0,1].
- Rasterized output covers the expected UV triangles; dilation does not bleed between islands or targets.
- A synthetic OBJ with known face ownership produces deterministic head/body maps and round-trips source-face IDs.
- A single full-body mesh displays both independent textures in the 3D preview using two material ranges.
- Existing single-atlas editing/export remains unchanged.
- When no reviewed ownership profile is available, the UI clearly reports that split mode is not yet an automatic conversion.

### Implemented core primitive: explicit face-owned UV partition (2026-12-03)

`makeskin::uv::HeadBodyUvPartitioner` now accepts source triangle UVs plus an explicit `FaceRegionAssignment` for every source face. It validates missing/duplicate assignments, finite coordinates, non-degenerate region bounds, and padding, then maps each region into its own normalized 0..1 UV domain while preserving aspect ratio. The output is `RemapTriangle` data consumable by `TwoPartSkinRemapper`.

This is a tested geometry-independent core primitive, not an end-to-end hm08 conversion. It intentionally does not guess which faces are anatomical Head or Body, parse OBJ files, clip seam-crossing triangles, generate material ranges, populate the UI editors, or bind two textures in Preview3D. A reviewed hm08 ownership/seam profile and OBJ-to-source-face adapter are still required.

Test coverage includes deterministic two-region output, normalized bounds, missing and duplicate ownership, and invalid padding.

### OBJ UV source adapter (2026-12-03)

`ObjUvTriangleReader` now parses OBJ vertex/UV declarations and textured polygon faces into stable emitted triangle records. It supports positive and negative relative OBJ position/UV indices, fan-triangulates polygons while preserving their UV corner values, and can restrict input to an explicitly named group (for hm08, the visible `body` group rather than helper/joint groups).

The reader deliberately emits source triangle IDs in its output stream; these IDs are not original OBJ line numbers. A reviewed ownership profile must target this emitted ordering or a future adapter must preserve persistent source-face IDs. The reader does not infer head/body ownership or validate that the supplied OBJ is the expected hm08 version.

Tests cover group filtering, quad triangulation, negative relative indices, UV preservation, and out-of-range references.

### End-to-end atlas conversion core (2026-12-03)

`HeadBodyAtlasConverter` now connects the OBJ UV reader, explicit ownership partitioner, and existing barycentric `TwoPartSkinRemapper` in one deterministic call. Given an OBJ text source, source atlas pixels, and a complete per-emitted-triangle Head/Body ownership map, it produces two independent RGBA target images plus the UV remap metadata used to create them.

This is the first complete **algorithmic atlas-conversion path**, but it still requires an externally supplied, reviewed ownership map. It is not yet wired into the desktop UI, does not discover anatomical ownership, does not produce material ranges or bind textures to Preview3D, and does not export files by itself. The stock hm08 ownership profile and material/preview integration remain outstanding.

An integration test exercises OBJ parsing -> ownership partition -> two texture rasterizations and verifies that incomplete ownership fails rather than silently generating partial output.

### Candidate seam topology diagnostics (2026-12-03)

`HeadBodySeamAnalyzer` adds a diagnostic for testing a candidate axis-aligned plane against an OBJ group. It intersects original polygon boundary edges with the plane, welds intersection points within a caller-supplied tolerance, and reports segment count, connected components, degree-one/non-manifold vertices, ambiguous coplanar faces, and contour bounds. It reports `isSingleClosedLoop` only when the intersection is one connected, unambiguous degree-2 loop.

This is a diagnostic tool, not a production seam definition. It does not choose the plane coordinate, label Head versus Body faces, clip crossing triangles, or generate a persistent ownership profile. A visually acceptable neck seam still requires inspection and testing against both gender morphs and the intended avatar deformation range. Candidate results must be tied to the exact source mesh hash and profile version before they can be used for conversion.

The synthetic cube test verifies that a valid plane produces one closed contour, and that invalid tolerance or a missing group fails.


### Official hm08 candidate sweep test (2026-12-03)

`Hm08SeamCandidateScanTests` reads the exact bundled `assets/makehuman/models/makehuman_base_reference.obj` during CTest and scans a diagnostic Y-coordinate range from 5.50 to 6.50. It reports how many planes form a single closed contour and prints the last candidate's contour bounds. The test is tied to the checked hm08 header and uses the same seam analyzer as the synthetic test.

This CI scan is deliberately diagnostic: finding a closed contour does not establish that it is anatomically correct, visually acceptable, stable under male/female morphs, or suitable as a final Head/Body seam. The result must be reviewed before creating a versioned ownership profile.


### Seam-crossing triangle clipping core (2026-12-03)

`HeadBodySeamClipper` accepts geometric triangles carrying XYZ positions and source-atlas UVs. It clips each triangle against the positive and negative half-spaces of a caller-specified axis-aligned plane, interpolating both position and UV at each crossing, then fan-triangulates each resulting polygon. Output triangles retain the original source-face ID and explicit Head/Body region.

The core rejects non-finite inputs, invalid tolerances, and triangles lying entirely on the seam plane because their ownership is ambiguous. Degenerate output triangles are omitted. A synthetic test verifies a crossing triangle becomes a clipped quad plus a clipped triangle, that the seam UV is linearly interpolated, and that ambiguous/invalid inputs fail.

This is geometry-level clipping only. It is not yet wired to OBJ vertex/UV parsing, a reviewed hm08 seam profile, the atlas converter, mesh material ranges, the 3D preview, or file export. The caller must supply positions and the anatomically reviewed seam plane; no automatic seam approval is implied.

## Explicit non-goals for the first conversion milestone

- Do not split by a guessed Y coordinate or by OBJ group labels alone.
- Do not claim SL, DAZ, VRM, morph, rig, or animation compatibility merely because the mesh and textures were split. Those require their own topology and skeleton mapping validation.


### Geometric OBJ reader adapter (2026-12-03)

`ObjUvTriangleReader::parseGeometric` now reads OBJ vertex positions (`v`) and texture coordinates (`vt`) together, resolving positive and negative relative indices and preserving each triangulated corner's XYZ and source-atlas UV. It accepts textured `v/vt` and `v/vt/vn` face-corner forms, fan-triangulates polygons, honors the explicit group filter, and emits IDs in the same deterministic emitted-triangle ordering used by the UV-only reader. Faces without UV coordinates (including `v//vn`) fail explicitly rather than fabricating texture coordinates.

The emitted `GeometricUvTriangle` records can be passed directly to `HeadBodySeamClipper::clip`; a new integration test covers group filtering, negative indices, quad triangulation, XYZ/UV preservation, and successful seam clipping, plus missing-UV and invalid-index failures.

This adapter completes the OBJ XYZ+UV input connection to the clipping primitive for textured polygons. It does not yet parse normals into the clipping record, preserve original OBJ polygon IDs, establish the anatomically reviewed seam coordinate/direction, or connect clipped geometry to the atlas converter, material ranges, Preview3D, or export. The hm08 seam remains a diagnostic candidate pending visual and morph validation.


### Versioned seam profile contract (2026-12-03)

A new `HeadBodySeamProfile` data contract records schema version, SHA-256 of the exact source OBJ bytes, source vertex/face counts, seam axis and coordinate, tolerance, which side is Head, an ordered source-space contour loop, and review status (`Candidate` or `Approved`). The loop's closing edge is implicit; repeating the first point as the last point is rejected. The profile validator checks the source digest shape, non-zero source counts, finite plane/tolerance values, contour point finiteness and plane membership, adjacent-point duplication, and approval audit fields.

An `Approved` profile must include both `reviewedBy` and a non-empty `reviewRecord`; structural validation alone does not make a profile approved. The validator intentionally does not certify anatomical correctness, visual acceptability, manifold topology, or stability under gender morphs. A caller must still compare the recorded SHA-256 and source counts against the exact loaded OBJ before applying a profile. Candidate profiles remain non-production metadata until a human review process explicitly approves them.

The current implementation is an in-memory typed contract and validator. JSON persistence, source-file hashing/count extraction, contour extraction-to-profile construction, per-face ownership generation, and automatic rejection of profile/source mismatches at the conversion entry point remain future integration work. The hm08 diagnostic scan does not create or approve a profile.


The profile contract now also exposes `SeamSourceIdentity` and a production application gate, `HeadBodySeamProfileApplier::clipApprovedProfile`. The gate refuses `Candidate` profiles, requires reviewer/audit fields for `Approved`, and compares the profile's SHA-256, vertex count, and face count against the identity supplied by the loaded-mesh layer before forwarding the plane parameters to the geometric clipper. Tests verify candidate rejection, successful approved-profile clipping, and rejection when either the source digest or face count differs.

The caller remains responsible for computing the SHA-256 from the exact source bytes and supplying accurate counts; this change does not yet implement hashing, OBJ count extraction, JSON persistence, or connect the gate to the UI/export path. The profile's contour is structurally validated as ordered points on the configured plane, but anatomical correctness and morph robustness still require human validation.


### Exact OBJ source identity extraction (2026-12-03)

`ObjSourceIdentityReader` now computes SHA-256 over the exact supplied OBJ byte string and extracts source counts without requiring UV coordinates. The vertex count includes all valid OBJ `v` records; the face count is the number of raw polygon `f` records before fan triangulation, optionally restricted to an exact active group name such as `body`. The digest always covers the entire source byte string, even when counts are group-filtered, so a change anywhere in the file invalidates the identity.

The implementation is dependency-free C++17 and includes a SHA-256 known-vector test (`abc`), group-filtered count tests, and a byte-change/digest invalidation test. This removes manual digest/count calculation from callers that pass the exact loaded OBJ bytes to this reader.

Important limitation: this is a source-identity primitive, not yet wired into the file-loading/conversion entry point. Existing profiles still carry schema version 1; their `sourceFaceCount` must be populated using the documented raw-polygon count semantics for reliable matching. The reader validates vertex coordinate syntax and face corner count, but it does not yet resolve face indices or certify mesh topology. The seam remains Candidate until anatomical and morph review is completed.


### OBJ-bound seam application entry point (2026-12-03)

`HeadBodySeamProfileApplier::clipApprovedProfileFromObj` now provides a fail-closed integration boundary for callers that have the exact loaded OBJ bytes. It computes the source digest and vertex/raw-face counts internally (with an optional exact group filter), then delegates to the existing Approved-profile gate. Callers no longer need to construct or hand-copy a `SeamSourceIdentity` when applying a seam profile to a known OBJ byte buffer.

A synthetic integration test parses a textured OBJ triangle, applies a matching Approved profile through this entry point, and verifies that changing even a trailing comment in the source bytes invalidates the profile. This proves exact-byte binding at the API boundary.

This remains a reusable core API, not yet connected to the desktop model loader, persistent profile files, material ranges, or export UI. The test's Approved profile is synthetic test data only; it does not approve the hm08 neck seam or imply anatomical validation.


### Persistent, versioned seam profile JSON (schema v2)

`HeadBodySeamProfile` now uses schema version 2 and records the exact OBJ group used to count source polygon faces (for the current hm08 candidate this is `body`). The group is checked against the requested group at the OBJ-bound application entry point, preventing a profile counted against one group from being applied using another group's face-count semantics.

The desktop application layer adds `HeadBodySeamProfileJsonStore`, implemented with QtCore JSON support while keeping the geometry/core library free of Qt dependencies. It serializes the source hash, vertex and raw-polygon counts, source group, seam plane, ordered contour, and review audit fields. Counts are stored as decimal strings to avoid JSON floating-point precision loss for large integer values.

Profile writes use `QSaveFile` atomic commit. Reads parse into a temporary object and only replace the caller's profile after all required fields and structural validation pass. Unsupported schema versions, malformed values, missing source identity, invalid contour geometry, and incomplete Approved audit data fail closed. Candidate status is preserved; serialization and loading never promote a Candidate profile to Approved.

This is a persistence component and automated test coverage, not yet a profile editor/review UI or automatic hm08 seam approval. The currently discovered hm08 neck contour remains a Candidate pending visual inspection and morph-stability review.


### Automatic contour extraction and Candidate profile factory

The seam analyzer now returns an ordered contour point list when (and only when) the intersection graph is one unambiguous connected closed loop. The loop is traversed deterministically from the analyzer's welded-node order; its closing edge remains implicit.

`HeadBodySeamProfileFactory::createCandidateFromObj` binds the contour to the exact OBJ SHA-256, global valid vertex count, selected group's raw polygon face count, axis/plane/tolerance, and side convention. It refuses open, disconnected, branched, ambiguous, or degenerate contour results. The factory always creates `Candidate`, clears reviewer/audit fields, validates the result, and never grants approval.

The hm08 CI asset scan now uses the factory at the selected diagnostic coordinate and reports the generated profile's source hash, counts, and ordered contour size. This verifies extraction against the bundled hm08 source asset, but it does not persist a profile file, inspect the seam visually, test gender/body morph stability, or approve the anatomy. The current hm08 result remains a machine-generated Candidate only.


### 3D Candidate contour overlay

The seam Candidate generation dialog draws the generated ordered contour in the existing 3D preview only when the currently loaded preview OBJ path matches the selected profile source path; it does not silently replace the user's current mesh. The contour is rendered as an OpenGL line loop in model space with the avatar depth buffer enabled, so body surfaces occlude contour fragments behind them. A red contour and explicit `UNAPPROVED SEAM CANDIDATE` label are shown.

The depth-tested line pass is a visual diagnostic, not a seam approval or a clipping operation. It uses the current preview mesh depth buffer and does not yet provide editable control points, review annotations, a formal reviewer audit record, or morph-variant validation. Inspect the candidate from multiple angles and treat the profile as Candidate until anatomical and morph-stability review is implemented and completed.


### Depth-tested Candidate contour rendering (2026-12-03)

The 3D preview now uploads the Candidate contour to a dedicated OpenGL vertex buffer and renders it with a minimal unlit shader. The line loop is drawn after the avatar while depth testing remains enabled and depth writes are disabled for the line pass. This replaces the earlier QPainter screen-space projection, eliminating the deliberate always-on-top behavior that allowed far-side contour segments to show through the body.

If the dedicated overlay shader or its GL resources cannot initialize, the preview reports that the overlay is unavailable rather than claiming it was displayed. The seam remains an unapproved Candidate; this rendering change does not alter profile status or enable mesh clipping.


### Interactive Candidate contour editing (2026-12-03)

The 3D preview now has an explicit **Edit Seam Candidate Control Points** mode. In this mode, depth-tested red contour points can be dragged in the preview. The mouse ray is intersected with the original seam plane, so edited points remain constrained to the profile's selected X/Y/Z coordinate rather than drifting off the cut plane. The ordered loop is preserved, including its implicit closing edge. Right/middle drag still pans, left drag outside a handle still rotates, and the wheel still zooms.

Each completed drag creates one undo checkpoint (up to 100 checkpoints); the MakeHuman Assets menu exposes Undo/Redo actions with the platform-standard shortcuts. Undo, redo, and completed point drags emit a committed-point signal. The active Candidate JSON profile is atomically rewritten through the existing profile JSON store after each committed edit, retaining the source OBJ hash/counts/group and Candidate review status. If persistence fails, the UI reports that the edit remains in memory but was not saved.

This is a manual contour-adjustment aid, not anatomical validation. The user should rotate the mesh to bring the desired contour side into view before selecting overlapping front/back points. Point handles use the same depth test as the contour. No point is added or removed, the loop's point order is not changed, and edits never promote the profile to Approved or enable mesh clipping.


### Shared Head / Body seam boundary verification (2026-12-03)

The geometric seam clipper now has a separate `HeadBodySeamBoundaryMatcher` diagnostic. It examines the clipped Head and Body triangle sets, counts region-local boundary edges that lie on the configured seam plane, canonicalizes their 3D endpoints within the supplied tolerance, and compares the two edge sets. The report includes Head/Body boundary edge counts, matched edges, unmatched edges on each side, and maximum paired endpoint gap.

A synthetic clipping test verifies that a triangle split by the plane produces one matching boundary edge on each side. A negative test deliberately moves one Body-side seam endpoint and verifies that the mismatch is rejected.

This is the first explicit automated check that the two clipped regions expose coincident seam boundaries. It is **not yet a complete watertightness or no-visible-gap guarantee**: it does not weld output vertex indices, generate seam caps, validate normals, test the full hm08 mesh, use a reviewed anatomical contour to define a non-planar cut, or validate morph extremes. The existing clipper still partitions by a plane; the ordered Candidate seam loop is not yet used to constrain the cut surface. The matcher must pass on real source assets before any no-gap claim is made.


### Ordered profile contour versus clipped boundary verification (2026-12-03)

The seam boundary matcher now has an additional diagnostic that compares the clipped Head and Body boundary geometry against the profile's ordered, implicitly closed seam contour. It rejects contours with fewer than three points, non-finite or off-plane points, and zero-length edges. Each profile segment must be continuously covered by clipped boundary segments; one profile segment may therefore correspond to several shorter collinear edges created by polygon triangulation. Boundary segments that do not lie on the profile contour are rejected. The Head and Body boundary edge sets must still match each other under the existing paired-edge check.

A synthetic tetrahedron sliced by a plane provides a closed three-edge contour fixture. The test subdivides one seam edge into two collinear boundary edges on both output parts and verifies that the unsplit profile segment is still fully covered. Moving one contour point within the seam plane must fail the comparison.

This closes an important verification gap: a pair of mutually matching Head/Body boundaries is not sufficient if they do not match the saved Candidate contour. The operation remains diagnostic only. The current clipper still creates a planar half-space cut; this check verifies that the resulting planar boundary equals the saved contour, but it does not yet create arbitrary non-planar cuts, weld shared indexed vertices, cap the open seam, validate normals, or prove a watertight assembled mesh.


### Canonical shared seam vertex registry (2026-12-03)

`HeadBodySeamVertexRegistry` converts the triangle-soup clip result into separately indexed Head and Body meshes. Within each part, vertices are deduplicated by quantized position plus UV, so texture seams remain represented by separate render vertices where necessary. Vertices belonging to actual seam-plane boundary edges are additionally assigned a canonical geometric seam ID shared across the Head and Body outputs. The registry returns the per-part index lists for each shared seam ID, allowing later assembly code to identify corresponding geometry without assuming that UV vertex indices are identical.

The registry fails closed if either part has no seam boundary, if the quantized seam-position sets differ, or if source positions/UVs are invalid. Synthetic tests cover shared IDs, UV discontinuities that require multiple render vertices at one geometric point, and a displaced Body seam vertex.

This is an indexed-topology foundation, not yet a full weld/reassembly implementation. It does not merge Head and Body into one mesh, generate caps, reconcile different seam edge subdivisions, validate manifoldness, or prove watertightness. The current clipper still uses an axis-aligned planar half-space cut.


### Head/Body mesh assembly and seam topology audit (2026-12-03)

`HeadBodySeamAssembler` combines the separately indexed Head and Body parts into one indexed triangle mesh. It reuses output vertices when quantized position and UV agree, while retaining distinct render vertices where UV discontinuities require them. Topology checks use geometric position keys rather than render indices, so UV-split vertices do not create false open-seam reports.

The assembly report counts seam edges used by only one triangle, seam edges used by more than two triangles, duplicate geometric faces, and degenerate triangles. Assembly can produce a mesh while marking its audit invalid; callers must inspect `SeamAssemblyReport::valid` and must not treat a produced mesh as proof of a clean seam.

Synthetic tests verify a simple plane cut recombines with no open seam edges, duplicate faces, or degenerate triangles; a deliberately degenerate triangle is detected; and invalid indices are rejected.

This is the first recombination implementation for the current planar clipper. It does not yet guarantee whole-model watertightness, repair source mesh defects, generate caps, preserve normals/tangents/material groups, or perform a real MakeHuman asset round-trip. UV seams intentionally remain split render vertices.

### Official hm08 split / reassembly integration test (2026-12-03)

The existing official hm08 asset test now continues beyond contour discovery. It reads the exact bundled `body` group's XYZ+UV triangles, applies the diagnostic planar cut selected by the closed-loop scan, builds the Head/Body indexed meshes and shared seam vertex registry, recombines the parts, and requires a clean seam topology audit. It also verifies that both regions contain triangles, at least one source triangle is split, and the assembled triangle count matches the clipped output.

The Windows Release workflow completed this test successfully against the downloaded official hm08 asset. The same workflow reports all 24 CTest tests passing and produces the Windows x64 portable ZIP. This is a real-asset geometry split/reassembly validation, but not approval of the anatomical seam: the test deliberately uses the current planar clipper and diagnostic candidate. It does not validate arbitrary contour-driven cutting, atlas raster export, normals/tangents/material preservation, morph extremes, or the desktop conversion UI.
