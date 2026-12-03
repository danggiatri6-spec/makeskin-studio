# Material System

## Canonical model

MakeSkin Studio uses its own renderer-independent material and skin-asset model. MHMAT is an import/export adapter, not the canonical internal format. See:

- [MPFB2 and MakeSkin source audit](research/MPFB2_MATERIAL_AUDIT.md)
- [MPFB2 code reuse and native porting plan](research/MPFB2_PORTING_PLAN.md)
- [Canonical skin asset format](SKIN_ASSET_FORMAT.md)
- [Head / Body UV policy](HEAD_BODY_UV_SPEC.md)

## V1 texture layout

- One combined Head + Body Base Color atlas.
- Logical Head/Body regions and masks may constrain editing but do not create separate texture files.
- Default resolution: 1024 x 1024.
- Optional high-detail resolution: 2048 x 2048.
- 4096+ is not a default target.

## Initial material maps

- Base Color / Albedo
- Normal
- Roughness
- Ambient Occlusion (optional)
- Metallic (normally zero for skin; retained for generic interoperability)
- Opacity (optional, explicit alpha semantics)
- Subsurface color/strength (optional, renderer-dependent)

Subsurface scattering should initially be represented as material parameters where the target renderer supports it. A texture map should only be added when the renderer and asset format define its meaning.

## Requirements

- Logical regions do not require separate meshes, images or material slots.
- Explicit texture dimensions and color-space metadata.
- Base Color uses sRGB; Normal and scalar/data maps use linear interpretation.
- PNG is the first lossless export target; TGA may be supported for interoperability.
- Do not assume all avatars share UV layouts, UV orientation or material names.
- Preserve unknown MHMAT keys where practical; warn when an imported feature cannot be represented.
- Keep unsupported material channels in the project asset even if the v1 preview shader cannot display them.

## Upstream compatibility and code reuse

The legacy MakeSkin repository is MIT-licensed and may be considered for selective code reuse with attribution and dependency review. MPFB2 implementation code is GPL-3.0. The project owner has approved GPL-3.0 reuse and intends to comply with its obligations.

MPFB2's Blender-bound material and node APIs cannot run unchanged in this standalone Qt/C++ application. Port portable material parsing/data logic and reimplement Blender node evaluation in the native renderer. Before the first MPFB2-derived source file is committed, update the repository's top-level license and third-party notices for the combined covered work. Review assets separately from code licenses.

## Export targets

- MHMAT: compatibility adapter for MakeHuman/MPFB workflows.
- glTF 2.0: Base Color, Normal, Metallic-Roughness and AO where supported.
- Avatar-specific profiles: record UV sets, material slots, coordinate conventions and renderer capabilities.


## Wavefront OBJ/MTL import

A standalone MTL reader now parses `newmtl` blocks and retains material properties as key/value pairs. It provides case-insensitive material/property lookup and resolves relative texture references against the MTL file directory. Diffuse (`map_Kd`), normal/bump (`map_Bump`, `bump`, `norm`), specular and vendor-specific properties remain available as raw values. A separate filename-extraction helper interprets common map options without altering the stored source value.

Preview3D now follows one OBJ `mtllib` reference, parses its MTL materials, extracts the diffuse `map_Kd` filename (including common map options and quoted paths), resolves it relative to the MTL file, and loads the image for the matching `usemtl` group. Imported MTL textures provide the initial per-material preview; explicit Head/Body editor composites override them. Multiple MTL libraries, non-diffuse map rendering, and automatic semantic Head/Body identification remain pending.


## Wavefront MTL parser status

The standalone `MtlDocument` reader is part of the application build and is covered by `MtlDocumentTests`. It recognizes `newmtl` blocks, preserves original property keys and raw values, supports case-insensitive lookup, extracts filenames from common map options (`-bm`, `-clamp`, `-o`, `-s`, `-t`, `-mm`, and related options), handles quoted paths and paths containing spaces, and resolves relative references against the MTL directory.

Preview3D currently follows a single `mtllib` declaration, loads each material's diffuse `map_Kd` image, and binds it to the corresponding OBJ `usemtl` range. Explicit Head/Body editor composites override the imported diffuse images. Multiple MTL libraries and automatic semantic Head/Body identification are not yet implemented. Normal, bump, specular, roughness, and AO properties are parsed and retained but are not yet rendered.
