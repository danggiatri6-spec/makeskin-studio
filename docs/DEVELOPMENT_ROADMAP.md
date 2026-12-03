# Development Roadmap

## Current product decisions

- V1 skin texture is one combined **Head + Body atlas**. Head/Body remain logical regions/masks only; separate maps are deferred.
- Reuse/adapt MPFB2 code where useful under GPL-3.0, with attribution and full compliance. No MPFB2-derived source has been copied yet; the first native parser is independently implemented.
- Standalone Windows 10/11 application; no Blender or MakeHuman runtime dependency.
- Default texture target 1024 x 1024; optional 2048 x 2048. 4096 is not the default.
- Initial MakeHuman content bundle uses only verified CC0 asset packs: system assets, natural female skins and natural male skins. Third-party CC-BY packs are excluded from this first bundle.

## Milestone 0 — Foundation

- [x] Public repository and CMake project
- [x] Qt 6 application shell
- [x] Side-by-side 2D and preview panels
- [x] Load base UV image
- [x] Add and move photo overlay
- [x] Composite preview signal
- [x] Fusion API boundary and masked blend baseline
- [x] Architecture and algorithm documentation
- [x] MPFB2 / legacy MakeSkin source-level material audit
- [x] Proposed canonical skin asset format
- [x] Head/Body UV and region policy
- [x] MPFB2 code reuse and native porting plan
- [x] MakeHuman CC0 asset catalog and local asset staging script
- [x] MakeHuman skin texture loading action
- [x] Preserve original MakeHuman asset archive directory trees to keep relative OBJ/MHMAT references valid
- [x] Record archive SHA-256 hashes and extracted asset counts in a local download manifest
- [x] Generate local skin and proxy catalogs with explicit unverified compatibility status
- [x] MakeHuman OBJ base-mesh inspection action
- [x] MakeHuman asset integration audit, including CC0 scope and legacy OBJ compatibility warning
- [ ] Download all three asset archives on Windows and inspect generated manifests/catalogs
- [x] Windows application build and tests passed at the earlier OBJ-renderer baseline (commit 164a627de211fd2610857f26b9ddc91389b681fe); latest proxy-parser integration CI is being repaired

## Language support

- [x] Add a Language menu with English, Simplified Chinese, Japanese, Korean, German and French options
- [x] Persist the selected locale and load Qt translation catalogs at startup
- [x] Compile and embed translation catalogs into the application
- [ ] Complete translation coverage for every dialog, error message and dynamically generated label

## Milestone 1 — Usable 2D editor

- [x] Photo layer list, visibility, opacity, ordering and lock
- [x] Per-layer None/Ellipse alpha mask with adjustable soft-edge feathering
- [x] Move, scale, rotate and adjust opacity for selected photo layers (non-destructive transforms)
- [ ] Undo/redo
- [x] Standalone skin PNG export with selectable output width and preserved UV aspect ratio
- [ ] UV guide overlay and image export
- [ ] Combined Head + Body UV profile loader
- [x] Native MHMAT document parser/writer baseline (comments, ordered entries, repeated keys, unknown keys)
- [x] Parser unit test source and CTest integration
- [x] File > Open MHMAT Material: parse common fields and load referenced diffuse/Base Color texture when present
- [x] File > Export Combined Skin + MHMAT: export current composite PNG and relative diffuseTexture sidecar
- [ ] Confirm CI build and parser test results for the proxy parser milestone (latest failure traced to malformed test-fixture stream construction; corrected in commit 4f599672554a30b3a2de918480d560d23bbe4db5)
- [ ] Full-atlas non-destructive layer compositor

Acceptance: load a complete combined Head + Body UV texture, place and transform multiple photo/paint layers, preserve source files, save a project and export the composite. Selected photo layers now expose scale, rotation, opacity and reset controls; the same transform is used by the UV composite and live 3D preview.

## Milestone 2 — Real 3D avatar preview

- [ ] Select and document a glTF 2.0 / GLB loading dependency
- [x] Native OBJ renderer with generated normals and live composite texture binding
- [x] Parse MakeHuman .proxy/.mhclo metadata for obj_file, material, basemesh and descriptive fields
- [x] Resolve proxy-relative OBJ and MHMAT paths; load referenced static OBJ and diffuse skin texture
- [x] Add unit tests and CTest target for proxy metadata parsing and reference resolution
- [ ] Inspect generated proxy catalog and downloaded system proxy candidates; select verified female/male presets
- [x] Build an in-app MakeHuman skin browser that scans MHMAT files, filters missing diffuse references and labels UV compatibility unverified
- [ ] Add proxy catalog tab and catalog-driven compatibility filters
- [ ] Apply MakeHuman proxy vertex-fitting weights and rigging (not part of static preview yet)
- [x] Parse sparse MakeHuman `.target` morph files (X/Z/-Y coordinate convention, basemesh header, duplicate/range validation)
- [x] Apply one loaded morph target to the OBJ preview with a 0–100% slider using CPU vertex deformation and regenerated smooth normals
- [x] Bundle official CC0 MakeHuman male/female minimum- and maximum-muscle targets for young, average-weight hm08
- [x] Add a male/female muscularity slider that interpolates minimum -> neutral average -> maximum using CPU deformation
- [x] Add independent chest/pectoral and back/latissimus decrease/neutral/increase sliders
- [x] Add simultaneous morph-channel accumulation from the original base mesh with shared normal regeneration
- [x] Extract pure sparse morph blending into a reusable CPU component and add unit tests for additive channels, interpolation and neutral midpoints
- [x] Bundle and parser-test official CC0 hm08 chest and back regional target pairs
- [ ] Visually validate the combined global/chest/back morph channels on the official hm08 base OBJ, including extreme slider combinations; current runtime gate checks hm08 header and 19,158 vertex count but cannot prove vertex-order identity
- [ ] Add abdomen, shoulders, arms and legs controls only after auditing compatible target pairs and validating combinations; do not invent regional deformation from texture shading
- [ ] Validate UV orientation, seams and head/body continuity using real downloaded proxy + skin pairs
- [x] Add horizontal/vertical camera pan to the 3D preview (right/middle drag)
- [ ] Add material-map support
- [ ] Build categorized right-side resource browser with startup scan/auto-load of compatible skin, body/head model and morph assets
- [ ] Diagnose and fix eye/eyelid/eyeball and mouth/lip/teeth interpenetration using a verified head mesh and facial-part fit data

Acceptance: choose a verified system proxy, see its referenced OBJ and MHMAT skin rendered, and see 2D composite edits update the mesh. The current OBJ preview is still a static single-mesh renderer; facial-part intersections cannot be safely corrected by arbitrary offsets until the matching head/eye/mouth meshes and their topology/transform relationships are identified. The OBJ renderer and main application target compile on Windows CI. The proxy-parser fixture issue was corrected and later Windows CI passed. The native morph-target parser, CPU deformation path, and bundled male/female muscularity slider are newly committed; their Windows CI and CTest results are pending. Visual validation against downloaded asset pairs remains outstanding.

## Milestone 3 — Production skin fusion

- [x] Initial per-layer ellipse alpha mask and edge-feather control
- [ ] User-painted alpha mask and reference sampling ring
- [ ] Lab-based robust color matching
- [ ] Separate luminance adaptation
- [ ] Edge-aware color-aware feathering beyond the initial radial soft mask
- [ ] Multiscale blending with detail preservation
- [ ] Before/after comparison and regression images

Acceptance: reduce visible color discontinuity without visibly smearing facial features; inspect result on the 3D mesh.

## Milestone 4 — Avatar/material interoperability

- [ ] Canonical .mskin reader/writer
- [ ] MHMAT parser/writer adapter
- [ ] Combined-atlas profile and optional logical Head/Body masks
- [ ] Base Color, Normal, Roughness and AO workflows
- [ ] glTF material adapter
- [ ] UVW avatar profile and export
- [ ] Windows portable package with selected CC0 assets

## GPL integration gate

Before committing the first MPFB2-derived implementation file:
- Replace the top-level MIT-only licensing with GPL-3.0-compatible licensing for the combined covered work.
- Include GPL text, upstream notices, file-level origin/modification notices and a third-party notice inventory.
- Verify Qt and all linked dependency licenses.
- Keep model, texture, font and other asset licenses separate from code licenses.
- When distributing binaries, provide Corresponding Source and required build/install scripts.

## Non-goals

No Blender runtime dependency, no MakeHuman runtime dependency and no cloud processing. Do not claim full 3D preview or production fusion until acceptance tests pass.

## Research documents

- docs/research/MPFB2_MATERIAL_AUDIT.md
- docs/research/MPFB2_PORTING_PLAN.md
- docs/research/MAKEHUMAN_ASSET_INTEGRATION_AUDIT.md
- docs/SKIN_ASSET_FORMAT.md
- docs/HEAD_BODY_UV_SPEC.md
- assets/makehuman/README.md


## Morph target / body shape editing (initial implementation)

The native MakeHuman `.target` reader follows the sparse format: zero-based source position index plus X, Z and sign-inverted Y offsets. It converts the stored values to application XYZ coordinates and rejects malformed rows, duplicate indices, non-finite values and indices outside the loaded OBJ position array. `.target.gz` is not supported yet. The project now bundles the official CC0 male/female minimum- and maximum-muscle targets for young, average-weight hm08, plus CC0 hm08 chest/pectoral and back/latissimus decrease/increase pairs.

The 3D preview keeps an undeformed vertex buffer and applies the selected target on the CPU. The slider interpolates from 0% (base mesh) to 100% (full target); render vertices duplicated at UV seams receive the same source-position delta. Smooth normals are rebuilt across those duplicates after deformation. The curated controls are: overall Muscularity (0% minimum, 50% neutral average, 100% maximum; male/female target sets, age young and weight average), Chest/Pectoral (0% decrease, 50% neutral, 100% increase), and Back/Latissimus (same bidirectional scale). Regional channels are independent and additive.

**Important compatibility gate:** MakeHuman targets are tied to an exact base-mesh topology and vertex order. The current application verifies index bounds only and asks the user to confirm compatibility; it cannot prove topology identity. Do not apply a target to an arbitrary OBJ, and do not publish muscle presets until a known matching base mesh/target pair has been downloaded and visually validated.

## Milestone 2A — Automatic MakeHuman resource library (initial)

- [x] Add a dockable right-side resource library to the main editor window
- [x] Scan the packaged `assets/makehuman` directory automatically at startup
- [x] Categorize skin materials, skin textures, body/head OBJ models, proxy/clothing definitions, muscle targets, other morph targets, other materials/textures, and pose/catalog metadata
- [x] Show category counts, resource file names, relative-path tooltips, search, and manual rescan
- [x] Double-click a skin MHMAT to resolve and load its diffuse texture into the UV editor (UV compatibility remains unverified)
- [x] Double-click a skin texture to load it into the UV editor
- [x] Double-click an OBJ to load it into the 3D preview
- [x] Double-click a morph target only after explicit user confirmation that its exact base mesh is loaded
- [x] Translate the resource-library interface in Simplified Chinese, Japanese, Korean, German and French
- [ ] Verify Windows CI build and inspect the resource browser against the actual downloaded CC0 packs
- [ ] Add native proxy assembly/fitting, clothing preview, and automatic resource compatibility validation
- [ ] Extend the asset catalog with thumbnail previews and filters by gender, asset type, base mesh and license

**Scope note:** the first resource browser is an index and launch surface, not a claim that every MakeHuman asset type is already editable. Proxy/clothing definitions and non-skin texture maps are listed but not applied automatically. Morph targets remain topology/order-sensitive; the application cannot infer compatibility from a filename alone.



## Face editor milestone — native MakeHuman TARGET integration

- Added the pinned MakeHuman Community CC0 face/head TARGET acquisition pipeline for cheek, chin, ears, eyebrows, eyes, forehead, head, mouth, nose and asymmetry categories.
- Added a curated `face-morph-mappings.json` with 30 user-facing controls grouped into eight categories.
- Added the FaceMorphDock UI and grouped TARGET blending in Preview3D. Multiple sparse target groups are composed from the immutable base positions; 50% is neutral.
- Face controls are enabled only for the official hm08 base-mesh declaration and 19,158 source positions, and each target must declare hm08 with all referenced vertex indices in range.
- Remaining validation: Windows CI build/tests for this milestone, visual verification against the official hm08 base OBJ, and a test matrix for each slider at 0/50/100.
- Follow-up work: face preset save/load, face-parameter undo/redo, optional left/right asymmetry, and independent custom TARGET authoring. These are not part of the current milestone.


### Face editor usability follow-up

- Added a one-click **Reset All Face Controls** action. It returns all loaded face channels to the neutral midpoint (50), including when a slider was already visually at 50.
- The reset action remains disabled until at least one face TARGET group passes compatibility loading, and is disabled again when no compatible mesh is loaded.
- Reset control label, tooltip and confirmation status are translated in Simplified Chinese, Japanese, Korean, German and French.
