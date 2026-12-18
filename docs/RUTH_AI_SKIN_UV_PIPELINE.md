# Ruth-based AI Skin UV pipeline (v1)

## Decision

Use **Ruth2 v4** as the first reference body, not as an assumed final production mesh. Keep its existing SL-compatible UV map unchanged in the first milestone. Ruth2 v4's project documentation states that its mesh parts are weighted for the SL/OpenSim 2016 Bento armature and mapped to legacy 2005 SL UV island edges. The project is AGPL for avatar mesh parts; the UV map is attributed CC-BY Linden Lab. Any distributed derivative of the mesh must follow the applicable AGPL terms and retain credits. Review the upstream license before packaging any Ruth mesh or blend file.

Upstream:
- https://github.com/RuthAndRoth/Ruth2
- https://github.com/RuthAndRoth/Ruth2/tree/master/Mesh/Ruth2_v4
- https://github.com/RuthAndRoth/Ruth2/blob/master/LICENSE.md

## Why Ruth first

- It is an openly inspectable SL/OpenSim body project.
- Its v4 documentation explicitly describes Bento-compatible vertex weighting.
- It uses established SL UV island boundaries, allowing the first test to isolate the AI workflow from skeleton/UV conversion risk.
- It has Blender source files and part exports that can be inspected and tested.

This does **not** prove that its UV is optimal for AI repainting. That is the experiment this pipeline is intended to measure.

## AI-oriented texture workflow

Do not ask an image model to interpret a raw, unlabeled UV atlas. Produce three coordinated artifacts:

1. **UV wireframe atlas** — exact UV geometry from the selected Ruth mesh.
2. **Semantic guide masks** — explicit, human-reviewed polygons mapped to UV coordinates for face, neck, torso-front, torso-back, left/right arm, hand, left/right leg and foot. No semantic assignment is guessed from UV island order.
3. **Texture output** — Base Color generated from approved reference photographs / AI inpainting, then baked to the original UV layout. Keep the original Ruth UV coordinates and armature weights in the baseline.

The first release exports UV geometry, island statistics, a wireframe PNG, and a semantic-region template. Later work adds region masks, projection baking, seam-aware inpainting and PBR maps.

## Blender tool

Run Blender in background or GUI with the target Ruth mesh selected:

```sh
blender --background Ruth2v4Dev.blend --python tools/ruth_ai_skin_uv/export_ruth_uv.py -- --out ./ruth_uv_export --resolution 2048
```

Alternatively open the Ruth blend file, select one or more body mesh objects, then run the script from Blender's Text Editor.

Outputs:
- One `<object>_<material>_uv.png` and `.svg` per material slot, so overlapping UVs that sample different material images are never incorrectly combined.
- `uv_report.json`: mesh/UV statistics, per-material UV island counts and bounds, and out-of-bounds UV loop counts.
- `semantic_regions.template.json`: editable semantic region polygon template.

The supplied `Ruth2v4_skin_textured.dae` was inspected as an initial test asset: 10,708 position vertices, 21,306 triangles, seven material groups, and 25 UV-connected islands across those material groups. Several material groups occupy overlapping UV coordinates. Therefore the exporter now creates a separate guide per material slot; a single combined atlas would be misleading.

The tool never changes mesh UVs, vertex positions, materials, armature modifiers or weights.

## Evaluation criteria

Compare Ruth's native UV against any future custom UV using:
- semantic clarity from the guide image;
- area distribution and texel density for face/hands/feet versus torso;
- UV island count and fragmentation;
- out-of-bounds UVs and overlaps;
- visible seam placement on the posed body;
- time required to place one photographic skin reference and repair transitions;
- appearance under SL walk/sit/turn animations.

A custom AI-first UV is only justified if measured repaint time and seam quality are materially better. Keep a separate compatibility bake to Ruth/SL UV if a new internal UV is later adopted.

## License and asset handling

The Ruth2 repository states that the avatar mesh parts are AGPL and the UV map is CC-BY Linden Lab. This repository initially contains only original tooling and documentation; it does not vendor Ruth geometry, textures, blend files or other upstream assets. Users must obtain Ruth2 from its upstream repository and comply with its current license and attribution requirements.
