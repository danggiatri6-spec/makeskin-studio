# UV Guide Layer Specification

Status: initial UI/runtime implementation committed; automated Windows CI and manual desktop validation are pending.

## Goal

Add an independent, optional UV reference overlay to the 2D UV editor. The overlay helps users understand the atlas layout while editing skin textures. It must never become part of the skin texture or photo-layer composite.

## User experience

- Add a dedicated `UV Guide` entry to the layer manager.
- Show a visibility checkbox. Checked means visible; unchecked means hidden immediately.
- The guide is a system/reference layer, not a user photo layer: it cannot be moved, transformed, deleted, or accidentally selected for photo editing.
- Keep it above the base texture and photo layers in the 2D canvas display stack.
- Default visibility: on for a newly opened project unless a saved project setting overrides it.
- Persist visibility in project/application settings as appropriate; loading older projects with no setting defaults to visible.
- If the editor has no valid UV profile/template loaded, show the layer entry disabled or hidden with a clear “UV template unavailable” state rather than drawing a fabricated guide.

## Rendering and compositing

- Render the guide from a transparent RGBA image or vector paths generated from the active UV profile.
- Transparent pixels must remain fully transparent; only guide strokes, seams, region boundaries and optional labels are drawn.
- Use a dedicated overlay render pass after the editable texture composite. Do not paint guide pixels into the base texture, photo source images, mask data, or cached export composite.
- The guide visibility toggle must update the 2D canvas immediately.
- If the 3D preview is intended to show only the skin appearance, do not apply the guide to the 3D material. If a diagnostic 3D overlay mode is later added, it must be a separate opt-in debug display and must not alter the material/export texture.
- Keep guide drawing at the active atlas resolution / UV coordinate transform so zooming and panning remain aligned with the texture.
- Use the active avatar UV profile. Never assume that all MakeHuman or imported meshes share one UV layout.

## Appearance controls

For the first implementation:
- Visibility checkbox.
- Guide line opacity (default 70%).
- Optional line color setting (default high-contrast neutral/cyan).
- No need for per-region editing or guide authoring UI.

The guide asset itself should have an alpha channel. A checkerboard is only the editor's transparency visualization; do not bake a checkerboard into the guide image.

## Export contract

- Export Skin Texture Only: exclude UV guide.
- Export Combined Skin + MHMAT: exclude UV guide.
- Any future flattened/composite export must explicitly choose whether it is a visual screenshot or a skin texture; skin texture exports always exclude the guide.
- Provide a separate “Export UV Preview” action only if needed; it may include the guide and checkerboard, and must be clearly named as a preview rather than a skin texture.

## Architecture guidance

- Introduce a dedicated UV guide model/state (for example, `UVGuideLayer`) rather than representing the guide as a normal editable photo layer.
- Keep visibility and style state separate from the photo layer collection.
- The canvas paint path should conceptually be: background/transparency checkerboard -> base skin -> visible photo layers -> UV guide overlay.
- The skin composite/export path should remain: base skin -> visible photo layers. It must not read UV guide state.
- Avoid duplicating the UV profile geometry. Prefer using the same UV profile/template data that defines the active avatar layout.
- If an RGBA guide bitmap is cached, invalidate/rebuild it when the UV profile, atlas dimensions, guide style or scale changes. Visibility alone should not require regenerating the bitmap.

## Acceptance tests

1. Opening a project with a valid UV profile shows the UV guide by default.
2. Unchecking the guide hides it immediately without changing any texture pixels.
3. Rechecking restores it in the same position and scale.
4. Hiding/showing the guide does not change the 2D skin composite bytes.
5. Both skin export commands produce identical output whether the guide is checked or unchecked.
6. Photo layer movement, scaling, rotation, opacity and masking continue to work with the guide visible.
7. Zoom and pan keep the guide aligned with the atlas.
8. A project saved with the guide hidden reopens with it hidden; older projects default to visible.
9. No UV guide pixels appear in the live 3D skin material.
10. A missing UV profile does not cause a crash or display a misleading generic atlas.

## Required verification and documentation

- Add/update unit tests for visibility state, composite isolation and export isolation.
- Run Windows Debug and Release builds plus CTest.
- Manually verify checkbox behavior, alignment at multiple zoom levels, and both export paths on Windows 10/11.
- Record test results, screenshots, limitations and changed files in the milestone documentation. Do not report the feature as implemented until these checks pass.


## Implementation progress (2026-12-03)

### OBJ UV generation increment

- Added a separate UV guide pixmap item in the QGraphicsScene, above photo layers and the base texture.
- Added transparent image loading through the layer panel. The loaded guide is scaled to the base atlas dimensions while preserving its alpha channel.
- Added a dedicated visibility checkbox. Its state is stored under the QSettings key `uvGuide/visible`.
- The guide item is not selectable or movable and is not included in `compositeImage()`; both existing skin export paths consume that composite, so the guide is excluded.
- Added `UVGuideLayerTests` to verify that loading, hiding and showing the guide do not change the skin composite, and that replacing the base texture after loading a guide is safe.
- Added Chinese, Japanese, Korean, German and French translations for the new controls and messages.
- Pending: confirm Windows CI and manual UI inspection at multiple zoom levels. This implementation loads a user-supplied transparent UV PNG; it does not yet generate avatar-specific UV linework automatically.


- Added `UVGuideGenerator`, which reads Wavefront OBJ `vt` records and texture-coordinate indices on `f` records, including positive and negative OBJ indices.
- It draws unique UV edges into a transparent RGBA image, supports V-axis inversion and configurable line color/width, and reports malformed/missing UV references.
- Added a “Generate UV from OBJ...” action. It generates a 1024 × 1024 transparent guide and loads it into the independent display layer.
- Added `UVGuideGeneratorTests` for a triangle UV mesh, alpha transparency and negative OBJ texture-coordinate indices.

### Known limitations

- This is an OBJ UV-line renderer, not a full MakeHuman asset/profile adapter. It does not yet parse MakeHuman MHMAT/MHCLO/TARGET metadata or infer semantic labels such as head, hands and feet.
- OBJ groups/material names are not yet used to classify UV regions. Region-specific visibility controls require a verified avatar profile and material/group mapping.
- The current UI uses a 1024 × 1024 generated guide and scales it to the active atlas. A later improvement should let the user choose the guide resolution or use the exact base texture dimensions.
- The generator expects OBJ face texture-coordinate indices to reference previously declared `vt` records, as standard OBJ files do.
