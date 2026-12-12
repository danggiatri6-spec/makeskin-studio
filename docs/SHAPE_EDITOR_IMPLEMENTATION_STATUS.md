# Shape Editor Implementation Notes

The Shape Editor dock reads MPFB2's shipped `target.json` and `macrodetails/macro.json`. It separates macro phenotype controls from local anatomy target controls and applies both through the native sparse morph pipeline.

## Implemented

- Dynamic section/category discovery from `assets/makehuman/mpfb2/targets/target.json`.
- Paired negative/positive targets become signed sliders with 0 as neutral.
- Left/right categories create independent controls.
- A category without an opposite pair is exposed as a one-sided slider only when metadata lists exactly one target.
- Target files are indexed by their relative path and basename; `.target` and `.target.gz` are supported.
- Local anatomy targets are loaded lazily when a slider is first adjusted, avoiding a large up-front decompression pass.
- The Shape controls display MPFB2 `_images` illustrations where category names match; the current upstream metadata has direct illustration matches for 147 of 234 categories.
- Added Face, Front, Side and Full Body camera presets for the 3D preview.
- MPFB2 macro phenotype controls are generated from `macro.json`: gender, age, muscle, weight, proportions, height, cupsize, firmness, and the three race weights.
- `MacroTargetStack` reproduces MPFB2's interpolation and hard-coded target-family combinations: race/gender/age, universal/gender/age/muscle/weight, height, female-only breast, and proportions.
- Weighted macro target deltas are accumulated into one sparse vertex-delta map and applied in the Preview3D morph pipeline.
- Parsed macro target data is cached for interactive slider changes.
- Missing macro target files cause the new phenotype to be rejected rather than applying a partial stack.
- MPFB2 controls require the bundled hm08 target family and a loaded OBJ that declares the hm08 basemesh marker.
- Morph targets are checked against the loaded basemesh marker and vertex-index bounds.
- Before enabling MPFB2 Shape controls, the loaded OBJ's complete position array is compared in order against the bundled MPFB2 hm08 reference mesh, with a 0.00015-unit tolerance. This checks vertex count, order and base coordinates rather than trusting the marker alone.
- One-sided blend and macro target stack unit tests have been added.

## Remaining work

- Added a regression test proving the exact hm08 reference validator accepts matching vertex order and rejects a reordered vertex array; still test with several real MakeHuman OBJ exports.
- Face-specific camera framing and front/side/three-quarter camera buttons.
- The remaining categories without source illustrations now display a clearly labeled category placeholder; replace these with dedicated artwork as the library grows.
- Undo/redo, saved human presets, reset-category/reset-all, and garment refit.
- One-sided custom targets from MPFB custom/user roots.
- Verify every official macro target family exists in the imported asset payload and validate representative body/face results visually on a real hm08 mesh.
- Windows/Qt build and test execution for the newest commit.

The macro algorithm intentionally follows MPFB2's current implementation. Its `combinations` array is descriptive metadata; MPFB2's own TargetService hard-codes the five actual target families and their exceptions, so MakeSkin does the same rather than assuming that the JSON array drives generation.
