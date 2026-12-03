# Architecture

## Components

- MainWindow: menus, application shell and split layout.
- UVEditor: 2D UV image canvas and movable photo overlay layers; planned refactor makes its editing state target-specific for Single Atlas or Head/Body maps.
- Preview3D: OpenGL widget integration point. At this milestone it displays the composite image and clearly labels the missing mesh renderer.
- FusionPanel: user-facing fusion parameter controls.
- SkinFusion: isolated image-processing API independent of UI widgets.

## Texture layout profiles

OBJ preview preserves named material groups (`usemtl`) as separate draw ranges so future profile bindings can target explicit slot names rather than relying on order. The current preview supports per-group textures; semantic region identification remains user-configured. The texture pipeline is profile-driven. A profile declares either one SingleAtlas target or two SplitHeadBody targets (head and body). Each target owns its own source image, UV set, guide overlay, photo layers, composite and export resolution. The 3D renderer binds targets to explicit material slots from validated profile metadata; it must not guess from filenames or material ordering. Legacy one-image projects default to SingleAtlas. See docs/TEXTURE_LAYOUT_PROFILES.md.

## Data flow

1. Load a base UV image.
2. Add photo layers as independent editable items.
3. Composite the current layer arrangement.
4. Send the composite to the preview panel.
5. In the 3D milestone, bind the same composite to the avatar material texture.

## Separation rules

The UV editor must not assume a particular avatar topology. Mesh, UV coordinates, material slots and texture resolution belong to asset profiles.

The fusion engine accepts images and explicit masks, returns a new image and never modifies source files in place.

## Current limitations

- Preview3D renders OBJ meshes with named `usemtl` draw ranges. In Split Head + Body mode, users can explicitly map each texture target to a distinct OBJ material group; each group then receives its own texture. This does not discover semantic head/body regions automatically. The OBJ format's face UV references are used as supplied; named independent UV channels are not yet supported.
- Photo layers currently support drag positioning and opacity; transform handles and rotation are pending.
- SkinFusion currently contains only a masked alpha-blend baseline. Lab color transfer, luminance adaptation and multiscale detail preservation are pending.


## UV guide display layer

UVEditor owns a dedicated transparent UV guide pixmap item. It is rendered above the editable photo layers, but is deliberately excluded from `compositeImage()`. The MainWindow checkbox persists visibility in QSettings. A guide PNG is user-supplied and aligned to the loaded base atlas dimensions; automatic extraction/generation from a selected avatar UV profile remains future work.


## Wavefront material import

`MtlDocument` is a renderer-independent Wavefront MTL reader. It retains `newmtl` blocks and raw properties (including unknown vendor keys and map options), supports case-insensitive material/property lookup, and resolves relative texture references against the MTL directory. It is now registered in the application build and has a dedicated CTest target. This is parser readiness only: `Preview3D` does not yet follow OBJ `mtllib` references, load MTL textures automatically, or infer semantic Head/Body roles. A later integration step must parse texture-map options before resolving filenames; the complete raw map value must not be mistaken for a path.
