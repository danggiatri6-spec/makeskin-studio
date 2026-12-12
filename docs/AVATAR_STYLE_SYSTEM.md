# MakeSkin Avatar Style System: Semi-Realistic and Anime

## Product goal

MakeSkin Studio must create both semi-realistic and anime/stylized avatars from one authoring workflow. Style is not a texture filter or a handful of generic MPFB2 sliders.

The system has two composable layers:

1. **Anatomical Shape** — actual body and facial geometry: skull, eyes, nose, mouth, jaw, torso, limbs, proportions and asymmetry.
2. **Visual Style** — a coherent profile controlling stylized proportion targets, eye construction, facial feature treatment, skin/hair materials, shading and optional style-specific assets.

The user chooses a style profile, then edits shared semantic controls. The profile changes ranges, defaults, target bindings and material response; it does not replace the user's edits.

## Critical topology rule

MPFB2 hm08 targets are valid only for the exact hm08 vertex topology/order validated by the importer and Preview3D. Never apply hm08 target files to VRM, VRoid, MakeSkin Anime Human Standard or any other mesh.

Use three explicit target namespaces:

- mpfb2/hm08: upstream MPFB2 targets, only for the validated hm08 base mesh.
- makeskin/human: MakeSkin-authored targets for a future MakeSkin human base mesh.
- makeskin/anime: MakeSkin-authored stylization targets for the MakeSkin Anime Human Standard base mesh.

A style profile declares its compatible base-mesh ID and topology fingerprint. Incompatible targets are hidden or disabled with an explanation, never silently approximated.

## Initial style profiles

### Semi-realistic

- Preserve plausible human skull, jaw, nose and body anatomy.
- Allow moderate stylization: slightly larger eyes, cleaner facial planes, softer nose/lip transitions and controlled head/body proportions.
- Use PBR skin with subtle roughness variation, restrained subsurface approximation, realistic eye wetness/cornea and layered hair.
- Preserve fine facial asymmetry and natural body proportions.

### Anime

- Use a deliberately stylized face: larger eye opening and eyeball, simplified nose bridge/tip, smaller nose projection, controlled mouth size, smoother cheek/jaw transitions and a larger head-to-body ratio.
- Support sub-profiles: soft anime, semi-real anime and graphic/toon.
- Use authored eye meshes/materials (iris, pupil, sclera, highlights and optional eyelid geometry), not merely enlarged eye texture pixels.
- Use clean skin albedo, low-frequency gradients and toon/ramp shading options; do not bake all style into the base-color texture.
- Hair requires stylized clumps/cards or compatible mesh assets and a dedicated highlight/shading response.

## Shared semantic controls

The UI exposes stable concepts independent of target filenames:

- Head: head scale, cranial height/width, forehead, cheek volume, jaw width/angle, chin height/projection.
- Eyes: eye scale, spacing, vertical position, depth, tilt, opening, upper/lower lid, iris scale, left/right asymmetry.
- Nose: bridge height/width, root depth, tip size/rotation/projection, nostril width.
- Mouth: width, vertical position, upper/lower lip volume, cupid's bow, mouth corner angle.
- Body: height, head/body ratio, shoulder width, chest, waist, hip, limb length, hand/foot scale, muscle and weight.
- Symmetry: mirrored, independent left/right and reset-to-symmetric.

Each semantic control maps through a profile-specific binding table to one or more real morph channels. Controls with no compatible target are marked unavailable; do not create fake sliders.

## Morph composition

Use a deterministic composition order:

1. Immutable base mesh positions.
2. Base-mesh-compatible macro phenotype targets.
3. Base-mesh-compatible anatomical targets.
4. Base-mesh-compatible style proportion targets.
5. Left/right asymmetry adjustments.
6. Recompute normals/tangents and update bounds.

Accumulate all active sparse deltas against immutable base positions. Never apply a new delta to already-deformed positions. Cache parsed target deltas and batch GPU updates during slider drags.

Style morphs must be authored and tested on their own topology. Start with a small, reviewable set of high-impact targets rather than pretending every MPFB2 target has an anime equivalent.

## Materials and rendering

Introduce a separate material-style profile, not a texture-only filter:

- Semi-realistic: PBR base color, roughness, normal detail, eye cornea/specular and restrained skin subsurface approximation.
- Anime: controlled albedo gradients, optional toon ramp, lower-frequency roughness, stylized eye materials, hair clump highlights and configurable outline.
- Both: preserve physically sensible lighting controls and an unstyled neutral preview mode.

Material profiles are non-destructive. Store source maps and style parameters separately; do not overwrite source textures when switching style.

## Asset categories and dependencies

The six asset-library categories remain Shape, Skin, Cloth, Hair, Shoes and Accessories. Style profiles filter each category by compatibility and style tags:

- Shape: topology-bound morphs and presets.
- Skin: full-body UV-compatible skin sets and material definitions.
- Cloth: garments with compatible skeleton/body fit metadata.
- Hair: geometry plus material/style metadata.
- Shoes and Accessories: geometry, rig/attachment points and style tags.

A skin or clothing asset must declare its UV layout/body profile. A thumbnail is not evidence of compatibility.

## UI proposal

At the top of Shape Editor:

- Style: Semi-realistic | Anime
- Sub-style preset: profile-dependent options
- Base body: current compatible body/profile
- Compatibility indicator

Then show shared semantic groups (Face, Eyes, Nose, Mouth, Body, Hands/Feet, Asymmetry). Keep an Advanced tab for raw MPFB2 target controls. This preserves upstream controls without forcing users to understand target filenames.

Changing style must keep compatible anatomical values where mappings exist, preserve user values and report unmappable controls, switch material profile and compatible style targets, and never silently change base topology or discard an incompatible mesh.

## Current implementation status (2026-12-12)

- Added a versioned C++ `AvatarStyleProfile` loader with schema/family validation, compatible base-mesh identity checks and optional topology-fingerprint enforcement.
- Added initial Semi-realistic and Anime JSON profile files. Their semantic target binding maps are intentionally empty; unavailable controls are explicitly listed rather than exposing fake morph sliders.
- Added a Style Profile selector to Shape Editor. It reports that Semi-realistic currently uses the validated hm08 anatomical controls, while Anime requires the not-yet-created MakeSkin Anime Human base mesh and its own morph/eye assets.
- Added real semantic face bindings for the Semi-realistic profile (head, eyes, eyebrows, nose, mouth, chin/jaw and cheeks) using MPFB2 category identifiers; the Shape Editor now lists face sections first and reports how many mapped controls exist in the imported metadata.
- Windows CI now validates every semantic binding against the imported MPFB2 target metadata, installs zlib through vcpkg, preserves in-flight CI runs, and packages both style preset JSON files.
- Added profile source files and JSON assets to the desktop build/package, plus unit tests for valid/invalid profiles and topology/base-mesh mismatch.
- **Not implemented yet:** style-specific geometry morphs, eye geometry, shader/material switching, semantic bindings, profile value migration and actual visual conversion. Selecting a profile currently selects configuration and displays compatibility status; it does not yet transform the avatar's appearance.

## Implementation phases

### Phase 1 — profile/data model

- Add a versioned style-profile JSON schema.
- Add base-mesh IDs and topology fingerprints.
- Add compatibility filtering for target, skin, hair and clothing assets.
- Add unit tests for profile parsing and topology mismatch rejection.

### Phase 2 — visual prototype

- Add two profile presets on one explicitly selected compatible MakeSkin test mesh.
- Implement real style morphs: head scale, eye scale/opening/spacing, nose projection, mouth scale, jaw taper and head/body ratio.
- Add eye material/geometry prototype and semi-realistic/anime material response.
- Validate front, side and three-quarter views.

### Phase 3 — authoring and presets

- Add semantic control-to-target bindings.
- Add profile switching with value migration and warnings.
- Add save/load, undo/redo and reset for anatomical and style values.
- Add screenshot-based visual regression fixtures.

### Phase 4 — production asset pipeline

- Establish MakeSkin-owned base meshes and topology-bound target packs.
- Expand facial/body morph coverage.
- Add UV-compatible full-body skin, hair, clothing and accessory variants.
- Add garment refit and rig compatibility validation.

## Acceptance criteria

- A user can produce visibly distinct semi-realistic and anime avatars without changing application or manually editing textures.
- Eye shape/size, nose, mouth, jaw, head ratio and body proportions visibly change in geometry, not only in the shader.
- Switching style does not corrupt topology, lose source maps or silently discard user edits.
- Every morph and asset is checked against its declared base mesh, UV and rig compatibility.
- Presets round-trip through save/load with no loss of profile, macro, anatomical or style values.
- The current MPFB2 hm08 target set remains isolated from MakeSkin-owned future topologies.
