# Head Texture Generator: central face patch

## Current milestone

The first implementation extracts a user-selected central face rectangle from a frontal photo, places it into a user-selected normalized rectangle on a MakeHuman head texture template, and blends only the patch boundary. The original template remains the base image; pixels outside the patch are not replaced.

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

1. Add a UI with source crop and destination placement handles, plus before/crop/composite previews.
2. Add template-specific landmark presets for eye line, nose center, mouth line, and chin.
3. Add robust local color matching near the patch boundary (Lab space), excluding facial features.
4. Evaluate multiscale blending on representative MakeHuman textures.
5. Connect the generated image to the existing 3D preview and export pipeline.
