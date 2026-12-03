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
5. Support both Single Atlas and Split Head + Body texture layout profiles, each with independent UV sets, guides, layers and exports.
6. Add image export with explicit resolution and color-space metadata.

## Coordinate convention

Image origin is top-left. The mesh adapter must define and test conversion between image coordinates and normalized UV coordinates, including vertical orientation.


## Transparent UV guide generation (incremental)

The editor can generate a transparent RGBA UV wireframe from a Wavefront OBJ mesh. The generator reads `vt` records and the texture-coordinate component of `f` records, deduplicates UV edges, and writes them into an image with transparent untouched pixels. OBJ V coordinates are flipped to top-left image coordinates by default; the generator API exposes this choice.

This first pass does not infer semantic body regions. It must not claim automatic head/body/hand/foot classification until an actual MakeHuman mesh/profile has been inspected and its groups/material assignments are validated. The current UI produces a 1024 × 1024 guide and aligns it to the active atlas in the 2D editor.


## Single Atlas and Split Head + Body

The application must support two interchangeable texture layouts. Single Atlas keeps the complete skin surface in one image. Split Head + Body uses independent head and body images/UV sets, with separate resolution, guide visibility, editing layers and export per target. The active mesh profile must explicitly map each target to its UV set and material slot. See [Texture Layout Profiles](TEXTURE_LAYOUT_PROFILES.md). Existing one-texture projects migrate to Single Atlas by default. Split layout is a planned architecture feature; the current editor still edits one image at a time and does not yet bind multiple material slots.
