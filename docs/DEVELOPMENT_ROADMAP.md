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
- [x] MakeHuman OBJ base-mesh inspection action
- [x] MakeHuman asset integration audit, including CC0 scope and legacy OBJ compatibility warning
- [ ] Download and verify all asset archives on Windows
- [x] Verified Windows build and tests in CI, including the explicit Qt6::OpenGL dependency update (commit 164a627de211fd2610857f26b9ddc91389b681fe)

## Milestone 1 — Usable 2D editor

- [ ] Layer list, visibility, opacity, ordering and lock
- [ ] Move, scale and rotate photo layers
- [ ] Undo/redo
- [ ] UV guide overlay and image export
- [ ] Combined Head + Body UV profile loader
- [x] Native MHMAT document parser/writer baseline (comments, ordered entries, repeated keys, unknown keys)
- [x] Parser unit test source and CTest integration
- [x] File > Open MHMAT Material: parse common fields and load referenced diffuse/Base Color texture when present
- [x] File > Export Combined Skin + MHMAT: export current composite PNG and relative diffuseTexture sidecar
- [ ] Confirm CI build and parser test results; latest workflow attempt failed during runner setup before build steps
- [ ] Full-atlas non-destructive layer compositor

Acceptance: load a complete combined Head + Body UV texture, place and transform multiple photo/paint layers, preserve source files, save a project and export the composite.

## Milestone 2 — Real 3D avatar preview

- [ ] Select and document a glTF 2.0 / GLB loading dependency
- [ ] Load the staged MakeHuman base OBJ and verify geometry/UVs
- [ ] Generate or load mesh normals and tangents as needed
- [ ] Render MakeHuman base mesh in the right preview panel
- [ ] Bind selected MakeHuman skin texture to the mesh
- [ ] Orbit, pan and zoom camera
- [ ] Update the material texture when the 2D composite changes
- [ ] Validate UV orientation, seams and head/body continuity

Acceptance: select a MakeHuman skin from the bundled library and see it mapped onto the actual MakeHuman base mesh; editing the 2D composite updates that same mesh. The initial renderer implementation is committed but not yet compiled or visually validated on Windows.

## Milestone 3 — Production skin fusion

- [ ] User-defined alpha mask and reference sampling ring
- [ ] Lab-based robust color matching
- [ ] Separate luminance adaptation
- [ ] Edge-aware feather controls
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
