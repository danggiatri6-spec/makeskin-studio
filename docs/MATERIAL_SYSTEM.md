# Material System

## Initial target maps

- Base Color / Albedo
- Normal
- Roughness
- Ambient Occlusion (optional)
- Metallic (normally zero for skin; retained only for generic interoperability)

Subsurface scattering should initially be represented as material parameters where the target renderer supports it. A texture map should only be added when the renderer and asset format define its meaning.

## Requirements

- Separate head and body material slots where supported by the avatar asset.
- Explicit texture dimensions and color-space metadata.
- Base Color uses a color-managed workflow; Normal and scalar maps are treated as data textures.
- PNG is the first lossless export target.
- Prefer 1024 and 2048 workflows; higher resolutions remain optional.
- Do not assume all avatars share UV layouts or material names.

## Compatibility

Maintain an internal material representation and add import/export adapters for target formats. MakeHuman MHMAT support is an adapter candidate, not the canonical internal format.
