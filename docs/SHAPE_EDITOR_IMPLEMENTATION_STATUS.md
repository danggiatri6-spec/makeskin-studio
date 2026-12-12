# Shape Editor Implementation Notes

The Shape Editor dock now reads MPFB2's shipped `target.json` metadata and creates controls from its sections and categories.

## Implemented in this pass

- Dynamic section/category discovery from `assets/makehuman/mpfb2/targets/target.json`.
- Paired negative/positive targets become signed sliders with 0 as neutral.
- Left/right categories create independent left and right controls.
- Categories without an opposites map can use their first listed target as a one-sided 0–100 control.
- Each target is resolved recursively as either `.target.gz` or `.target`.
- Morph pairs are validated against the basemesh marker declared by the loaded OBJ and both target files. The old hardcoded hm08/19,158-vertex check was removed; vertex-index bounds are still checked.
- The Shape dock is integrated beside the Asset Library and activates after a mesh is loaded.
- One-sided target blending has a unit test.

## Not yet implemented

- Macro phenotype interpolation from `macro.json` (gender, age, muscle, weight, proportions, height, cupsize, firmness, and race combinations).
- A multi-target weighted stack for macro segments; do not approximate this by pairing unrelated targets.
- Topology fingerprinting stronger than the basemesh marker plus vertex-index bounds.
- Face-specific camera framing and front/side/three-quarter camera buttons.
- Target illustration thumbnails inside each Shape control.
- Undo/redo, saved human presets, reset-category/reset-all, and garment refit.
- One-sided custom targets from MPFB custom/user roots.

The macro controls require a separate weighted-target-stack implementation because MPFB's macro.json describes piecewise interpolation between different target pairs, not a single ordinary signed slider. This is intentionally left as a distinct next engineering stage.
