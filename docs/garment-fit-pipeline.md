# Garment Fit Pipeline

## Goal

Make clothing reusable across supported MakeSkin body shapes without relying on destructive body deletion or assuming that every third-party garment shares the same topology.

## Asset intake

For every garment, retain:

- source file and original hierarchy;
- source author, license and attribution;
- source body/rig identity if known;
- mesh parts, material slots and texture references;
- bind pose, armature and skin weights when present;
- units, axis convention and transform;
- provenance and conversion report.

Unknown or missing metadata must remain explicitly unknown.

## Compatibility classes

- `same_topology`: exact vertex/topology compatibility; morph transfer may use verified vertex correspondence.
- `same_skeleton`: different mesh but compatible canonical rig; use skin weights and fitting.
- `retargetable`: skeleton differs but has a validated bone map.
- `static_or_accessory`: rigid or socket-attached item.
- `unsupported`: insufficient data or failed validation.

## Fitting stages

1. Normalize units, axis and transforms.
2. Identify the source body and compatibility class.
3. Validate skeleton and bind pose.
4. Fit garment base shape to the neutral body.
5. Transfer or regenerate weights only with a validated method.
6. Evaluate garment against a test matrix of body morphs.
7. Detect penetration, floating gaps and collapsed regions.
8. Generate LODs only after the fitted source is accepted.
9. Export with a compatibility manifest.

## Runtime contract

The garment manifest declares supported body family/version, skeleton ID, required morph channels, material dependencies and LODs. Unsupported body families must not display a false compatibility state.

## Automated quality gates

- no NaN/Inf vertices or weights;
- all transforms finite and normalized;
- valid triangle indices;
- normalized skin weights within tolerance;
- no missing material references;
- penetration and gap metrics reported for each test pose;
- export/reimport preserves mesh and rig references.

## Current boundary

The existing catalog can index MHCLO/PROXY/OBJ assets, but catalog presence is not proof of fitting compatibility. Garment refit and cross-family fitting remain separate implementation tasks.
