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

A standalone MTL reader now parses `newmtl` blocks and retains material properties as key/value pairs. It provides case-insensitive material/property lookup and resolves relative texture references against the MTL file directory. Diffuse (`map_Kd`), normal/bump (`map_Bump`, `bump`, `norm`), specular and vendor-specific properties remain available as raw values; map options are intentionally not stripped or reinterpreted by the parser.

This parser is a data-import foundation, not yet automatic renderer binding. OBJ `mtllib` references are not yet followed by Preview3D, and texture-map option parsing, multiple MTL libraries, and automatic semantic Head/Body identification remain pending. A raw map value may include options such as `-bm`; callers must not treat the entire value as a filesystem path.


## Wavefront MTL parser status

The standalone `MtlDocument` reader is part of the application build and is covered by `MtlDocumentTests`. It recognizes material blocks introduced by `newmtl`, preserves property keys and complete raw values (including unknown vendor properties and map options), performs case-insensitive lookups, and resolves relative texture references against the MTL file directory.

Important boundary: values such as `map_Kd -clamp on -o 1 0 0 textures/skin.png` are currently retained as raw strings. The parser does not yet extract the filename from optional Wavefront map arguments. The OBJ preview also does not yet load `mtllib` files or automatically bind MTL maps. Do not treat this parser as completed automatic material import.
