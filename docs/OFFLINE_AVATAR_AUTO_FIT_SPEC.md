# Offline Avatar Auto-Fit Specification

## Goal

Add a fully local, non-AI workflow that estimates a MakeHuman avatar's proportions from user-supplied reference photos and body measurements, then proposes values for compatible morph sliders. The user can review and edit every value before applying it.

This is a measurement-and-fitting tool, not biometric identification. Photos are processed locally and are not uploaded.

## Product principles

1. No cloud service, generative AI, face-recognition service, or network dependency at runtime.
2. Never silently overwrite manual slider edits. Auto-fit creates a preview proposal; the user explicitly applies it.
3. Separate measured observations, inferred measurements, and user-entered measurements.
4. Only drive morph targets proven compatible with the active base mesh.
5. Be honest about uncertainty: clothing, pose, lens perspective, occlusion, and missing calibration reduce confidence.
6. Preserve the existing MakeHuman skeleton, topology, UV layout, and material profile. Auto-fit changes shape only through compatible morph targets.

## Inputs

Required:
- Front full-body reference photo.
- Height in centimetres.
- Weight in kilograms.

Recommended:
- Side full-body photo.
- Front face photo.
- Side face photo.

Optional:
- Chest, waist, and hip circumferences in centimetres.
- Shoulder width and inseam, if known.

The first version uses manual landmark placement and deterministic geometry. It does not claim automatic semantic landmark detection. The user marks visible landmarks in each photo; the program calculates normalized ratios and measurements.

## Photo measurement workflow

### Calibration

- Use entered height as the full-body vertical scale only when the subject is standing upright, fully visible, and not strongly foreshortened.
- The user marks crown and floor/sole points. Scale is centimetres per image pixel.
- For face images, use a user-selected reference distance or derive face measurements as ratios of face height. Do not invent absolute millimetres from an uncalibrated close-up.
- Warn when the full-body photo is cropped, tilted, or has a large perspective mismatch. A single image cannot reliably correct perspective distortion.

### Front full-body landmarks

Capture:
- crown, chin, neck base
- left/right shoulder
- left/right armpit or upper torso edge
- left/right waist
- left/right hip
- left/right knee
- left/right ankle and floor

Derived values:
- head-to-body ratio
- shoulder, chest, waist, and hip widths normalized by height
- torso, upper-leg, and lower-leg length ratios
- left/right asymmetry diagnostics

### Side full-body landmarks

Capture:
- forehead/nose/chin profile points when face is visible
- shoulder line, chest front/back, abdomen front/back
- hip/glute front/back boundaries
- knee and ankle profile

Derived values:
- chest depth, abdomen depth, and hip depth normalized by height
- head profile and chin/nose projection ratios
- posture warning indicators

### Face landmarks

For front face:
- top of forehead, chin, left/right cheek boundary
- inner and outer eye corners
- nose wings and nose tip
- mouth corners and upper/lower lip boundary
- jaw corners

For side face:
- forehead, nose bridge/tip, lips, chin, and ear reference point

Derived values are normalized to face height or interocular distance. The existing face slider mapping is the initial target set; each mapping must be checked against the active hm08 topology before use.

## Deterministic parameter solver

The solver maps measured ratios to morph values using per-target calibration profiles:
- neutral value: 50
- low/high calibration anchors: measured model ratio at morph 0 and 100
- clamp all output values to the slider's supported range
- use weighted least squares when multiple measurements constrain one region
- prefer direct circumference input over photo-derived width when both exist
- use side-view depth only for depth-capable targets
- do not map weight directly to one body slider

Height controls overall avatar scale or height-capable morphs, not facial proportions. Weight is a weak global plausibility constraint only. Chest/waist/hip circumferences constrain their corresponding regions. If a compatible target is unavailable, show the measurement but do not fabricate a slider mapping.

The solver must report:
- proposed value per slider
- source measurements used
- confidence (high/medium/low)
- missing target or insufficient evidence warnings

## Morph-target coverage

Existing face mappings can be used as the first fitting target after compatibility validation.

Official CC0 body TARGET resources are staged from the pinned MakeHuman revision in the armslegs, bodyshapes, buttocks, stomach, torso, and generic breast categories. The selected subset contains 202 files; the candidate mapping catalog references a smaller set of measurement-driven pairs. Before enabling any mapping, every target must declare the expected base mesh and pass topology/index validation. A vertex-count match alone is not proof of vertex-order identity. These mappings remain unverified until loaded and visually calibrated on the official hm08 mesh.

## UI

Add an Avatar Auto-Fit workspace with four steps:
1. Photos & measurements
2. Mark landmarks
3. Review proposed slider values
4. Apply to 3D preview

The review screen must support:
- enable/disable each proposed slider
- confidence and source display
- reset proposal
- apply selected values
- preserve the previous manual slider state for undo

## Privacy and persistence

- All processing is local.
- Photos are referenced from their original paths by default; do not copy them into project files unless the user opts in.
- Saved fit profiles store measurements and slider values. Photo paths are optional and may become unavailable.
- Provide a clear remove-photo action.

## Validation and acceptance criteria

1. Unit tests for pixel-to-centimetre calibration and normalized ratios.
2. Unit tests for invalid/missing landmarks, zero-height references, and out-of-range values.
3. Solver tests proving neutral measurements map to 50 and monotonic changes move sliders in the expected direction.
4. Tests proving optional circumference values override lower-confidence photo estimates.
5. Tests proving unavailable or incompatible TARGET files are never applied.
6. UI test/manual verification that proposed values do not change the avatar until Apply is pressed.
7. Regression test that manual edits remain unchanged when the user cancels auto-fit.
8. Validate front and side silhouettes against a known reference model before describing results as accurate.

## Delivery phases

### Phase A — measurement foundation
- Data structures for photo landmarks and measurement sets.
- Calibration and normalized-ratio calculation.
- Unit tests and JSON measurement profile format.
- No new AI/ML dependencies.

### Phase B — face fitting
- Front/side face landmark editor.
- Map supported measurements to the existing face morph controls.
- Review/apply workflow.

### Phase C — body fitting
- Front/side body landmark editor.
- Audit and add compatible shoulder, torso, waist, hip, and limb TARGET pairs.
- Add circumference constraints and body solver.

### Phase D — polish
- Saved presets, undo/redo, confidence explanations, and exportable avatar-fit profile.

## Known limitations

Manual landmark placement is required in the first version. Clothing can hide anatomy; body shape cannot be uniquely reconstructed from height and weight; weight does not specify fat/muscle distribution; and front/side photos do not fully determine the back or 3D anatomy. The first release should be described as proportion matching, not exact body scanning.


## Front-face proportion extraction

The offline fitting dialog now calculates a first set of dimensionless measurements from manually placed front-face landmarks: face width/height, forehead height/face height, inner-eye spacing/face width, average eye width/face height, average eye-corner tilt, nose width/face height, mouth width/face height, lip thickness/face height, philtrum length/face height, and jaw width/face width. The nose base is a separate landmark so philtrum length is not guessed from the nose tip.

These are measurement readouts only. They are not automatically converted into slider values: each morph needs calibration against the active hm08 mesh at known slider values before a proposal can be considered reliable. Missing landmarks suppress only the metrics that depend on them.

## Implementation status

Phase A currently includes:
- Pixel-to-centimetre calibration using a user-marked crown-to-floor span and entered height.
- Dimensionless ratios for uncalibrated face close-ups.
- Direct-measurement precedence over photo estimates.
- Piecewise TARGET slider proposal calculation with a neutral value of 50.
- A Qt photo landmark editor with manual point placement and normalized [0,1] coordinates.
- An Offline Avatar Auto-Fit dialog with front/side body and front/side face photo tabs, height/weight inputs, optional chest/waist/hip circumferences, and JSON profile export.
- Optional photo path persistence is off by default; the profile can contain normalized landmark coordinates without storing photo files.

Not yet implemented:
- Automatic image segmentation or automatic landmark detection.
- Conversion of a saved profile into calibrated per-target measurements.
- Applying proposals to the live 3D avatar with undo/redo.
- Visual verification of every body TARGET against hm08.


### Current landmark profile format

Landmark IDs are stable semantic keys independent of the translated labels shown in the UI. Saved coordinates are normalized to the source image and accompanied by the source pixel width and height, so the aspect ratio can be reconstructed without embedding the photo. The profile currently derives:
- Front body: shoulder width, torso/armpit width, waist width, hip width, shoulder-to-waist ratio, and head-to-body height ratio.
- Side body: chest depth, abdomen depth, and hip depth relative to body height.
- Front face: face width, interocular width, nose width, and mouth width relative to face height.
- Side face: nose and chin profile distances relative to face height.

Only ratios whose required landmarks are present are emitted. Missing or occluded points are omitted rather than guessed. Absolute body dimensions use the entered height as calibration only when crown and floor points are both marked.


### Live body measurement summary

The dialog now calculates and displays front-view shoulder, torso, waist and hip widths relative to body height, the shoulder-to-waist ratio, and side-view chest, abdomen and hip depth ratios as the user places landmarks. Height and weight also produce a BMI context value. BMI is explicitly informational and is never used as a direct morph input. The body mapping JSON now uses the exact derived-ratio keys emitted by the profile; dimensions without reliable landmarks remain manual-only. This remains measurement preview, not slider application.


## Morph calibration profile

The calibration profile is a versioned JSON data model keyed by stable slider IDs and stable measurement IDs. Each entry stores the measured value at slider minimum, neutral, and maximum. It validates strictly ordered measurement anchors and a 0–100 slider range, supports round-trip JSON serialization, and produces piecewise-linear slider proposals only for explicitly calibrated sliders. It does not apply proposals to the live avatar automatically. Real calibration values must be measured from the active hm08 model at each anchor; placeholder or guessed values must not be shipped as defaults.


### Calibration profile file persistence

The versioned morph calibration profile can now be saved to and loaded from a standalone JSON file. Saves use Qt's atomic file replacement so an interrupted write does not leave a partially written profile. Loading validates JSON syntax, the root object, schema version, profile type, unique slider IDs, finite measurement anchors, and slider ranges before replacing the caller's profile. Failed loads leave the caller's existing profile unchanged. This is a data persistence API; the UI does not yet expose calibration authoring or automatic calibration capture.


## Geometry-based morph calibration sampling

The calibration core now includes a deterministic sampler that evaluates parsed MakeHuman TARGET pairs against the active source vertex positions at slider values 0, 50, and 100. A measurement is a ratio of two distances between explicit landmark vertex groups; each landmark position is the mean of its listed source vertices. Both TARGET files must declare the exact expected base-mesh ID, and every vertex index is range-checked against the source mesh. The sampler rejects missing landmarks, degenerate reference distances, and landmark choices that do not produce a strictly increasing measurement across the three anchors.

No facial vertex indices are guessed or shipped as defaults. A landmark authoring workflow that lets a developer select vertex groups on the hm08 mesh is still required before production face sliders can be calibrated automatically. Unit tests use a synthetic hm08 mesh and real TARGET file parsing; the sampler has not yet been run against the complete official hm08 model and face TARGET assets.


## Per-feature UV adaptation

A model-specific UV feature mapping profile stores independent photo crops, UV anchor rectangles, X/Y scales, offsets, feather values, and symmetry policy for each feature. Eye, nose, and mouth regions can therefore use different proportions. This texture mapping profile is separate from geometric morph calibration: one controls texture placement, the other controls 3D shape sliders.
