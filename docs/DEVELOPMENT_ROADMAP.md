# Development Roadmap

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
- [ ] Verified Windows build in CI

## Milestone 1 — Usable 2D editor

- [ ] Layer list, visibility, opacity and lock
- [ ] Move, scale and rotate photo layers
- [ ] Undo/redo
- [ ] UV guide overlay and image export
- [ ] Avatar UV profile loader
- [ ] Automated image-processing tests

Acceptance: load a UV texture, place and transform a photo, preserve source files and export a composite.

## Milestone 2 — Real 3D avatar preview

- [ ] Load documented glTF 2.0 avatar mesh
- [ ] Load UVs, material slots and Base Color texture
- [ ] Orbit, pan and zoom camera
- [ ] Update material texture when the 2D composite changes
- [ ] Validate UV orientation and texture seams

Acceptance: moving a photo layer updates the texture on an actual 3D avatar in the same application session.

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
- [ ] Head/body region and shared-atlas support
- [ ] Base Color, Normal, Roughness and AO workflows
- [ ] glTF material adapter
- [ ] UVW avatar profile and export
- [ ] Windows portable package

## Non-goals for the prototype

No Blender runtime dependency, no MakeHuman runtime dependency and no cloud processing. Do not claim full 3D preview or production fusion until the relevant acceptance tests pass.

## Research documents

- docs/research/MPFB2_MATERIAL_AUDIT.md
- docs/SKIN_ASSET_FORMAT.md
- docs/HEAD_BODY_UV_SPEC.md
