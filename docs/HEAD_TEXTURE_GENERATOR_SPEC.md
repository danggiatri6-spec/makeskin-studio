# Head Texture Generator: central face patch

## Current milestone

The first implementation extracts a user-selected central face rectangle from a frontal photo, places it into a user-selected normalized rectangle on a MakeHuman head texture template, and blends only the patch boundary. The original template remains the base image; pixels outside the patch are not replaced.

## Implemented editor workflow (current branch)

The UV editor now exposes two interactive selection modes:

- **Draw Photo Crop**: drag over the selected photo layer. The editor converts the selection from scene coordinates back into the selected layer's local image coordinates, then emits a normalized source rectangle. This remains correct when the layer has been moved, scaled, or rotated in the 2D editor.
- **Draw UV Region**: drag over the active base texture to create a normalized destination rectangle.
- The four normalized source and destination values are copied into the mapping controls and can be refined numerically.
- The feature panel exposes independent X/Y scale, X/Y offset, feather fraction, symmetry policy, and boundary color-match strength.
- **Apply Feature to 3D Preview** composes the selected source crop over the current feature-composite/base texture, displays the destination outline in the UV editor, and sends the updated composite through the existing preview update path.
- **Restore Base Template** clears the composed patch and restores the original base texture without deleting editable photo layers.
- **Undo Last Patch** restores the texture state immediately before the most recent Apply operation. This is intentionally a single-step undo, not a multi-level history.
- Mapping profiles are bound to the loaded mesh identity, obj-default UV set, and current texture target; profiles from a different binding are rejected.
- The feature-panel buttons occupy separate grid rows; the previous overlapping placement of the Apply/Clear and Save/Draw controls has been corrected.

The editor currently offers a 2D UV view alongside the existing 3D preview. The crop and destination are user-selected rectangles, not a semantic MakeHuman face mask. A dedicated Photo roll correction control now rotates the selected source crop around its center before scaling and placement. It is limited to -30 to +30 degrees to target small camera roll, not perspective/yaw/pitch reconstruction. Rotated pixels are resampled; the crop remains non-destructive and the original photo layer is unchanged.

## Validation status

The FacePatchComposer unit test covers hard placement, feather transition, Lab boundary adaptation, preservation of the patch interior, bounded source roll correction, and rejection of invalid normalized rectangles. Windows CI for the latest branch head is running; do not treat earlier successful runs as proof that the current Lab/UI changes have passed. Record the exact workflow run and conclusion after completion.

## Coordinate model

- Source crop: normalized rectangle in the source photograph, coordinates in [0,1].
- Destination patch: normalized rectangle in the target head texture, coordinates in [0,1].
- Both rectangles are validated before any output is produced.
- Aspect ratio is preserved by default and the crop is centered inside the destination rectangle. Optional non-preserving scaling is available for later guided fitting.

## Edge blending

A smoothstep alpha ramp is calculated from each patch pixel's distance to the nearest patch edge. The ramp is multiplied by user opacity and the source pixel alpha. The original template is retained underneath. Feather width is a fraction of the patch's shorter dimension.

The current composer also estimates a restrained sRGB-to-CIE-Lab mean color offset from the patch edge ring and corresponding template pixels. That correction is strongest at the boundary and fades toward the center, with bounded L/a/b offsets to avoid aggressive recoloring. It is optional and can be disabled with colorMatchStrength = 0. This is not illumination reconstruction, Poisson blending, or Gaussian/Laplacian multiband blending; those remain separate future stages and must be evaluated on real skin textures.

## Safety and quality constraints

- Never stretch the entire photograph across the full UV atlas.
- Never overwrite template pixels outside the selected destination patch.
- Do not blur eyes, eyebrows, nostrils, lips, or other facial details as part of edge feathering.
- Keep the source photo and template unchanged; return a new image.
- Reject invalid or out-of-bounds normalized rectangles.
- The crop and placement are explicit inputs in this milestone; automatic face landmark detection and automatic UV alignment are not implemented yet.
- Unseen sides, ears, and back of head remain sourced from the original template.

## Next milestones

1. Add a persistent before/crop/composite comparison view and expand single-step undo into a multi-level, testable history.
2. Add template-specific landmark presets for eye line, nose center, mouth line, and chin, using measured MakeHuman UV data rather than guessed coordinates.
3. Evaluate Gaussian/Laplacian multiscale blending on representative MakeHuman textures.
4. Replace generic rectangular placement with optional verified template-specific face masks; keep the generic rectangle workflow as fallback.
