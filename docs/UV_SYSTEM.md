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
