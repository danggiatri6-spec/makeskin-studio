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


## Menu and face morph resource update

- The main menu is organized into File, Edit, View, Avatar, Skin, Resources, Settings and Help.
- Quick Access exposes existing base-texture, photo-layer, reset-layer and skin-export actions.
- The Resource Library classifies filename-matched face/head/eye/nose/mouth/jaw/chin/cheek TARGET files under Face Morph Targets.
- Selecting a face morph target uses the existing TARGET parser and 3D preview path. The app still requires the exact compatible base mesh and currently previews one direct target at a time.
- FaceMorphDock provides 8 concise categories and 30 semantic controls sourced from the pinned MakeHuman CC0 TARGET collection. Each control loads a verified negative/positive target group and blends it around 50% neutral.
- Preview3D combines multiple sparse TARGET groups from the immutable base vertex positions and rebuilds smooth normals after deformation. The face panel only enables controls for a mesh declaring hm08 with exactly 19,158 source positions; every TARGET must also declare hm08 and remain within the loaded vertex range.
- The 30-control mapping is stored in `assets/makehuman/face-morph-mappings.json`. The current panel does not yet provide custom slider authoring, per-side asymmetry editing, undo/redo for face values or persistent face presets.
- Filename-based resource grouping remains a discovery aid; it does not independently certify target semantics or topology compatibility.


## Official MakeHuman face morph assets

- The asset installer downloads the official face/head TARGET data from the MakeHuman Community repository at pinned revision `a8bc2d54ff0ac92e78ff71431b1023eda42bf482`.
- Included categories: cheek, chin, ears, eyebrows, eyes, forehead, head, mouth, nose and asymmetry.
- MakeHuman's `LICENSE.md` explicitly separates AGPL program code from CC0 graphical assets and lists targets/modifiers as CC0 assets. The installer preserves the upstream `LICENSE.ASSETS.md` text and writes `face-target-manifest.json` with revision, categories and counts.
- The downloaded TARGET files are indexed as face morph resources. They are not automatically assigned to named sliders until their semantics, increase/decrease pairs, basemesh declaration and exact vertex topology are validated.
- Current MakeSkin Studio preview supports the existing hm08-target checks for paired muscle channels; the new face-target collection is an asset acquisition milestone, not a claim that all face sliders are already functional.
