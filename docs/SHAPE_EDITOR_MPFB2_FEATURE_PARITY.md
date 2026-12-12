# Shape Editor: MakeHuman / MPFB2 Feature Parity

## Product requirement

The Shape category is a full parametric human editor, not a file browser. It must provide the MakeHuman/MPFB2 modeling controls in the standalone Qt application, without requiring Blender or a running MakeHuman process.

Upstream references:
- MPFB2 model UI: https://github.com/makehumancommunity/mpfb2/blob/master/docs/ui/model/model.md
- MPFB2 target service: https://github.com/makehumancommunity/mpfb2/blob/master/docs/services/targetservice.md
- MPFB2 target metadata: https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/data/targets/target.json
- MPFB2 macro metadata: https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/data/targets/macrodetails/macro.json

## Required Shape workspace

The workspace has a live 3D viewport and a searchable, collapsible parameter panel. Every parameter is a real morph applied to the active compatible base mesh. Changing a control updates the preview immediately; it must not be a cosmetic slider.

### A. Macro / phenotype controls
- Gender
- Age (baby, child, young, old continuum)
- Muscle / muscularity
- Weight
- Height
- Body proportions
- Race/phenotype blend using the source's supported macro system
- Breast cup size and firmness

Macro controls must use the source macro interpolation/combinations. Do not approximate them by scaling unrelated local targets.

### B. Anatomical body modeling
- Head and skull silhouette
- Forehead and temples
- Neck
- Torso, chest, back, waist and stomach
- Pelvis, hips and buttocks
- Breast shape
- Shoulders and arms, upper/lower arms
- Hands, fingers and finger spacing
- Thighs, calves, lower legs and leg alignment
- Feet and toes
- Body measurements where target metadata provides measurement targets

### C. Facial modeling (required, not optional)
- Overall head shape: oval, round, square, rectangular, triangular, diamond, inverted triangle
- Forehead and temples
- Eyebrow height, angle, spacing and position
- Left and right eye independently: size, height, depth, position, corners, eyelid fold, epicanthus, eye bags and related targets
- Nose: bridge, root, tip, projection, width at multiple regions, nostrils, septum, curve, hump and volume
- Cheeks: cheekbone, inner cheek, cheek volume and position, left/right controls
- Chin and jaw: width, height, prominence, cleft, prognathism and jaw drop
- Mouth and lips: width, depth, position, angle, upper/lower lip volume, height, extension, cupid's bow, philtrum, dimples and laugh lines
- Ears: size, depth, height, lobe, flap, wing, rotation and shape, left/right independently
- Facial asymmetry controls for brow, cheek, ear, eye, jaw, mouth, nose, temple and top/head where supplied

Face editing must include a face-focused camera preset, close-up framing, front/side/three-quarter views, and per-control example thumbnails when upstream examples exist.

### D. Symmetry and bilateral editing
- Symmetric mode applies a paired target to left and right.
- Independent mode exposes left and right values separately.
- Asymmetry mode permits deliberately different left/right target weights.
- Switching modes must preserve current values and not silently reset the face.

### E. Shape target browser
- Read MPFB2 target category metadata and macro metadata.
- Discover .target and .target.gz files recursively.
- Support paired decrease/increase targets, categorical shape targets, and side-specific targets.
- Display the upstream _images illustration for each parameter when available.
- Fall back to a generated labeled thumbnail only when no illustration exists.
- Show target source, basemesh marker, compatibility, and missing-file status.
- Search/filter by category and target name.

### F. Presets and persistence
- Save/load a complete Shape preset including macro values, all target weights, symmetry mode, and base-mesh identity.
- Undo/redo, reset one parameter, reset category, reset all.
- Export/import the MPFB-compatible phenotype + target representation where supported.
- Never serialize a preset as compatible with a different vertex topology.

## Engineering requirements

1. The base mesh is the authority for topology. Verify the base-mesh marker and vertex count, and use a stronger topology fingerprint before enabling a target set. A matching vertex count alone is not proof of vertex-order identity.
2. .target.gz must be parsed natively. This PR adds gzip decompression through zlib as the first compatibility prerequisite.
3. Preserve sparse vertex deltas and blend all active channels from the immutable base positions, not from already-morphed positions.
4. Normalize MakeHuman coordinate convention exactly once.
5. Apply updates efficiently; avoid rebuilding the entire mesh for each individual slider drag if a batched update can be scheduled.
6. Recalculate normals after morph application.
7. Refit clothes after body-shape changes, or clearly mark them stale and provide a refit action. Do not claim automatic garment fit if it is not implemented.
8. Keep MakeSkin's own Anime Human Standard as a separate future topology/profile. MPFB2 targets must be topology-bound and must never be applied blindly to another body.

## Implementation stages and acceptance

### Stage 1 — target format compatibility
- Read plain .target and gzip .target.gz.
- Reject corrupt/truncated gzip, duplicate vertex indices, invalid floats and incompatible topology.
- Unit tests cover both plain and compressed targets.

### Stage 2 — full target catalog
- Bundle the MPFB2 target tree, category metadata and example images with source/license notices.
- Generate an index containing every discovered target and illustration.
- Report all missing/unmapped files.

### Stage 3 — complete parameter UI
- Build all macro and detailed target controls from metadata.
- Ensure all face categories and left/right controls are present.
- Every slider must change the live mesh.

### Stage 4 — character workflow
- Shape presets, undo/redo, reset, camera presets, measurements and garment refit.
- Round-trip save/load tests and regression tests across supported base meshes.

## Current implementation status

- Existing MakeSkin code has a sparse-target parser and additive blend engine.
- Existing face dock is a partial hm08 mapping and is not full MPFB2 parity.
- Existing muscle preset is a limited proof of concept.
- This change adds .target.gz decompression and its unit test.
- Full macro interpolation, complete target metadata ingestion, complete facial/body controls, symmetry workflow, presets and garment refitting remain explicit work items; they must not be marked complete until implemented and tested.