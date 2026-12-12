# MakeSkin Anime Human Standard v1

## Purpose

Define a MakeSkin-owned character family for anime and semi-realistic stylized avatars. It is independent of the MPFB2 hm08 topology. The standard is a target for a future mesh implementation, not a claim that the mesh already exists.

## Identity

- Family ID: `makeskin-anime-human`
- Version: `1.0-draft`
- Mesh ID: `makeskin-anime-human-v1`
- Coordinate system: right-handed, meters, Y-up in authoring; explicit conversion at GLB/VRM export boundaries.
- Deformation: one documented skeleton hierarchy and a stable morph naming registry.
- UV: one documented full-body UV set; head/body split textures may be packed as separate images while preserving one canonical UV coordinate space.

## Required mesh properties

1. Stable vertex order and topology across all shape variants.
2. Neutral reference mesh with documented dimensions and anatomical landmarks.
3. Separate eye geometry: eyeballs, iris, pupil, cornea/highlight layers and eyelid geometry.
4. Mouth cavity and jaw deformation support.
5. Hand and foot topology suitable for common humanoid animation.
6. Explicit hidden-body policy for clothing coverage; do not destructively delete body regions in the source mesh.
7. UV seams and texture resolution documented with the reference asset.

## Morph registry

Morphs use semantic names, never vertex indices in public presets. Initial groups:

- body: height, shoulder width, torso length, waist, hip, limb proportions;
- head: head scale, width, height, jaw width, chin depth;
- face: eye spacing, eye size, eye tilt, nose bridge, nose width, mouth width, lip volume;
- stylization: eye-to-face ratio, cheek stylization, forehead ratio.

Each morph must include min/max/default, supported mesh version, deformation test and whether it is safe to combine with other morphs.

## Skeleton and animation

The standard must publish a canonical humanoid bone map and rest pose. VRM humanoid mapping and GLB export are adapters over this canonical rig, not separate skeleton definitions. Facial expression clips must map to a stable expression registry.

## Validation gates

- topology fingerprint and vertex count are deterministic;
- all morphs preserve manifoldness and avoid inverted faces in their supported ranges;
- skin weights are normalized and have a documented maximum influence count;
- reference pose deforms without visible joint collapse in shoulders, elbows, hips and knees;
- exported GLB reimports with the same mesh, skeleton, morph names and UVs.

## Non-goals for v1

No promise of automatic conversion from arbitrary VRoid meshes, no claim of direct MPFB2 target compatibility, and no reuse of hm08 vertex-indexed targets on this mesh family.
