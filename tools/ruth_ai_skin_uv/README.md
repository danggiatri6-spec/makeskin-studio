# Ruth AI Skin UV Inspector

A non-destructive Blender utility for inspecting Ruth2 UVs before designing an AI-first skin workflow.

## Requirements
- Blender 3.6+ (tested target; should also run on newer Blender 4.x)
- Ruth2 v4 development blend file downloaded from the upstream Ruth2 project
- One or more Ruth body mesh objects selected

## Run
```sh
blender --background /path/to/Ruth2v4Dev.blend --python export_ruth_uv.py -- --out ./ruth_uv_export --resolution 2048
```

The script exports one PNG and SVG UV wireframe per mesh-object/material-slot pair, plus a JSON report and semantic region template. Material slots are kept separate because different texture images may reuse overlapping 0–1 UV coordinates. It does not alter the source mesh or its SL-compatible UVs.

**Important:** the initial export is an inspection tool, not an automatic semantic classifier. UV island indices do not reliably identify body parts. Fill the semantic region polygons only after visually checking the generated atlas against the Ruth model in Blender.
