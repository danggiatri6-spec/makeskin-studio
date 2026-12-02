# Material System

## Canonical model

MakeSkin Studio uses its own renderer-independent material and skin-asset model. MHMAT is an import/export adapter, not the canonical internal format. See:

- [MPFB2 and MakeSkin source audit](research/MPFB2_MATERIAL_AUDIT.md)
- [Canonical skin asset format](SKIN_ASSET_FORMAT.md)
- [Head / Body UV policy](HEAD_BODY_UV_SPEC.md)

## Initial target maps

- Base Color / Albedo
- Normal
- Roughness
- Ambient Occlusion (optional)
- Metallic (normally zero for skin; retained only for generic interoperability)
- Opacity (optional, explicit alpha semantics)
- Subsurface color/strength (optional, renderer-dependent)

Subsurface scattering should initially be represented as material parameters where the target renderer supports it. A texture map should only be added when the renderer and asset format define its meaning.

## Requirements

- Logical Head and Body regions are supported, but they do not require separate meshes, images or material slots.
- Support both one shared atlas and separate Head/Body texture sets.
- Explicit texture dimensions and color-space metadata.
- Base Color uses sRGB; Normal and scalar/data maps use linear interpretation.
- PNG is the first lossless export target; TGA may be supported for interoperability.
- Prefer 1024 and 2048 workflows; larger maps are opt-in.
- Do not assume all avatars share UV layouts, UV orientation or material names.
- Preserve unknown MHMAT keys where practical; warn when an imported feature cannot be represented.

## Upstream compatibility

The legacy MakeSkin repository is MIT-licensed and may be considered for selective code reuse with attribution and dependency review. MPFB2 implementation code is GPL-3.0; do not copy it into this MIT project without an explicit licensing decision and review. Implement the documented MHMAT text format independently. Review upstream art assets separately from code licenses.

## Export targets

- MHMAT: compatibility adapter for MakeHuman/MPFB workflows.
- glTF 2.0: Base Color, Normal, Metallic-Roughness and AO where supported.
- Avatar-specific profiles: record UV sets, material slots, coordinate conventions and renderer capabilities.
