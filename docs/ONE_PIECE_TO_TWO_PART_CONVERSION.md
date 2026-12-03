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

## Explicit non-goals for the first conversion milestone

- Do not split by a guessed Y coordinate or by OBJ group labels alone.
- Do not claim SL, DAZ, VRM, morph, rig, or animation compatibility merely because the mesh and textures were split. Those require their own topology and skeleton mapping validation.
