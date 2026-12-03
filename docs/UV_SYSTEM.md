# UV Editing System

## Initial behavior

- Load a base UV texture.
- Keep the base image immutable in memory.
- Add photo layers as independent movable graphics items.
- Composite layers for preview without overwriting source files.
- Use image pixel coordinates as the initial editing coordinate space.

## Required next steps

1. Add UV template overlay and optional region labels.
2. Add transform handles for translation, uniform/non-uniform scale and rotation.
3. Add layer list, visibility, opacity, lock and ordering.
4. Add undo/redo commands.
5. Support head/body material profiles and multiple UV sets.
6. Add image export with explicit resolution and color-space metadata.

## Coordinate convention

Image origin is top-left. The mesh adapter must define and test conversion between image coordinates and normalized UV coordinates, including vertical orientation.


## Transparent UV guide generation (incremental)

The editor can generate a transparent RGBA UV wireframe from a Wavefront OBJ mesh. The generator reads `vt` records and the texture-coordinate component of `f` records, deduplicates UV edges, and writes them into an image with transparent untouched pixels. OBJ V coordinates are flipped to top-left image coordinates by default; the generator API exposes this choice.

This first pass does not infer semantic body regions. It must not claim automatic head/body/hand/foot classification until an actual MakeHuman mesh/profile has been inspected and its groups/material assignments are validated. The current UI produces a 1024 × 1024 guide and aligns it to the active atlas in the 2D editor.
