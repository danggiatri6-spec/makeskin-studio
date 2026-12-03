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


## Native face morph editor

The main window hosts the resource library on the left, the UV/3D editing workspace in the center, and the Face Editor dock on the right. The Face Editor reads the curated `assets/makehuman/face-morph-mappings.json` mapping and loads paired MakeHuman CC0 TARGET groups into independent additive morph channels.

The current mapping exposes 30 controls in eight groups: head shape, forehead/brow, eyes, nose, cheeks/cheekbones, mouth/philtrum, jaw/chin, and facial details. Slider value 50 is neutral; values below and above 50 blend the paired negative/positive target sets. A one-click reset returns all loaded channels to 50.

Face channels are enabled only when the loaded OBJ declares `hm08`, contains exactly 19,158 source position vertices, and every referenced TARGET declares the same base mesh with in-range vertex indices. This metadata and range validation is a compatibility gate, not proof of original vertex ordering. Use the official MakeHuman hm08 base mesh with its original vertex order.

The controls and status text are translated into Simplified Chinese, Japanese, Korean, German, and French. Face preset persistence, undo/redo, custom target authoring, and independent left/right editing remain follow-up work.


## Offline Avatar Auto-Fit: body TARGET asset coverage

The pinned MakeHuman Community revision `a8bc2d54ff0ac92e78ff71431b1023eda42bf482` contains official CC0 body morph resources beyond the small muscle/chest/back subset previously staged. The asset installer now stages a focused body TARGET subset from `armslegs`, `bodyshapes`, `buttocks`, `stomach`, `torso`, and generic `breast` controls. The large combinatorial `female-*` breast demographic preset matrix is deliberately excluded from this focused subset.

- `body-target-manifest.json` records the source revision, CC0 license, and per-category counts.
- `assets/makehuman/body-morph-mappings.json` records candidate measurement-to-TARGET bindings, including bilateral left/right arm and leg pairs.
- The installer verifies that every TARGET path referenced by the mapping catalog exists after download.
- Body-shape silhouette presets are exposed as explicit user-selectable presets; they are not automatically selected from weight or BMI.
- Height, weight, and BMI are not sufficient to infer body composition. Weight is never mapped directly to a single morph target.
- All mappings remain candidates until each target pair is loaded against the official hm08 base mesh and visually calibrated. A matching vertex count alone does not prove identical vertex ordering.

The first offline auto-fit release continues to use manual photo landmark placement. It calculates normalized measurements from calibrated front/side references, then proposes slider values for user review. It must not silently apply proposals or overwrite manual edits.


At the pinned upstream revision, the selected body subset contains 202 official TARGET files: armslegs 140, bodyshapes 22, buttocks 2, stomach 8, torso 18, and generic breast controls 12. This is a resource inventory count, not a claim that all 202 files are exposed as sliders. The measurement mapping catalog initially references a smaller, explicitly listed subset.
