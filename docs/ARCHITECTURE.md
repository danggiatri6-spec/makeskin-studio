# Architecture

## Components

- MainWindow: menus, application shell and split layout.
- UVEditor: 2D UV image canvas and movable photo overlay layers.
- Preview3D: OpenGL widget integration point. At this milestone it displays the composite image and clearly labels the missing mesh renderer.
- FusionPanel: user-facing fusion parameter controls.
- SkinFusion: isolated image-processing API independent of UI widgets.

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

- Preview3D is an integration scaffold, not yet a 3D mesh renderer.
- Photo layers currently support drag positioning and opacity; transform handles and rotation are pending.
- SkinFusion currently contains only a masked alpha-blend baseline. Lab color transfer, luminance adaptation and multiscale detail preservation are pending.
