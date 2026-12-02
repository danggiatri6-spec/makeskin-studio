# MakeSkin Studio Canonical Skin Asset Format

Status: proposed v1 specification

## 1. Goals

The native format must be independent of Blender, MakeHuman, Overte and any one avatar mesh. It must describe texture images, material parameters, UV sets, regions, layer stacks and optional source-model metadata.

MHMAT, glTF and future UVW formats are import/export targets. None is the canonical internal representation.

## 2. Package layout

A v1 skin asset is a directory with the `.mskin` suffix. The directory contains:

```text
ExampleSkin.mskin/
  manifest.json
  textures/
    head/
      basecolor.png
      normal.png
      roughness.png
      ao.png
    body/
      basecolor.png
      normal.png
      roughness.png
      ao.png
  layers/
    head/
      photo_face.png
      photo_face.mask.png
    body/
      tattoo_01.png
      tattoo_01.mask.png
  previews/
    thumbnail.png
```

A future packaging milestone may zip this directory without changing the manifest schema. The initial implementation should read/write the directory form first.

## 3. Manifest

The manifest is UTF-8 JSON. Unknown fields must be preserved where feasible to support forward compatibility.

Example:

```json
{
  "format": "makeskin-studio",
  "format_version": 1,
  "asset_id": "replace-with-uuid",
  "name": "Example Skin",
  "author": "",
  "license": "CC0",
  "description": "",
  "units": "normalized",
  "regions": {
    "head": {
      "uv_set": "UVMap",
      "material_slot": "Head",
      "textures": {
        "base_color": {
          "path": "textures/head/basecolor.png",
          "width": 2048,
          "height": 2048,
          "color_space": "sRGB"
        },
        "normal": {
          "path": "textures/head/normal.png",
          "width": 2048,
          "height": 2048,
          "color_space": "linear"
        },
        "roughness": {
          "path": "textures/head/roughness.png",
          "width": 2048,
          "height": 2048,
          "color_space": "linear"
        },
        "ao": {
          "path": "textures/head/ao.png",
          "width": 2048,
          "height": 2048,
          "color_space": "linear"
        }
      },
      "material": {
        "base_color_factor": [1.0, 1.0, 1.0, 1.0],
        "metallic_factor": 0.0,
        "roughness_factor": 0.5,
        "normal_scale": 1.0,
        "occlusion_strength": 1.0,
        "sss_enabled": false,
        "sss_color": [1.0, 0.45, 0.35],
        "sss_radius": [1.0, 0.35, 0.15]
      },
      "layers": []
    }
  },
  "source_model": {
    "name": "",
    "mesh_file": "",
    "mesh_sha256": ""
  }
}
```

The example is illustrative. The implementation must validate required fields and must not assume that a model has a Head material slot or a UV set named `UVMap`.

## 4. Texture semantics

| Semantic | Color space | Typical format | Notes |
|---|---|---|---|
| Base Color | sRGB | PNG | Visible skin color/albedo |
| Normal | Linear/data | PNG or TGA | Tangent-space convention must be declared |
| Roughness | Linear/data | PNG | Scalar map |
| AO | Linear/data | PNG | Optional and renderer-dependent |
| Metallic | Linear/data | PNG | Usually zero for skin; optional |
| Opacity | Linear/data | PNG | Optional; alpha semantics must be explicit |
| SSS Color | sRGB or renderer-defined | PNG | Optional, target-dependent |
| SSS Strength | Linear/data | PNG | Optional, target-dependent |

Do not gamma-correct data maps. Record dimensions and color-space intent in the manifest.

## 5. Resolution policy

- Default creation target: 1024 x 1024.
- Recommended high-detail target: 2048 x 2048.
- Larger textures are optional and must be user-selected.
- Do not automatically upscale a low-resolution source and imply that real detail has been recovered.
- Head and Body may use different dimensions when the target avatar supports separate material regions.

## 6. UV and region model

A region references a UV set and, optionally, a material slot. Regions are logical asset partitions; they do not force a mesh to have separate objects or separate materials.

The format must support:
- one atlas shared by multiple regions;
- separate Head and Body texture sets;
- multiple UV sets on one mesh;
- named UV focus masks for local layers;
- per-layer transform and opacity metadata.

The actual mapping is supplied by an avatar profile, not inferred from the region name.

## 7. Non-destructive layer record

A layer record should contain:

- stable layer ID and display name;
- image path and optional mask path;
- region and optional UV focus name;
- enabled/visible and locked flags;
- opacity and blend mode;
- 2D transform in UV pixel coordinates (translation, scale, rotation);
- optional source-image provenance;
- optional processing settings and application version.

The base texture must remain unchanged while a layer is being edited. Baking is an explicit operation that creates a new output image.

## 8. Path and security rules

- Resolve texture paths relative to the asset directory.
- Reject absolute paths and paths escaping the asset root.
- Validate file existence, image dimensions and supported formats.
- Avoid executing scripts or embedded code from an asset.
- Never automatically download external URLs referenced by a manifest.
- Preserve unknown metadata but ignore unknown executable behavior.

## 9. Import/export adapters

### MHMAT

Map supported MHMAT keys to the internal material model. Preserve unknown keys in an extension block where possible. Export only fields with known semantics. Warn when a feature is unsupported by the selected target.

### glTF 2.0

Map Base Color, Normal, Metallic-Roughness and Occlusion to glTF material channels where available. SSS is not a core glTF metallic-roughness property; preserve it as an extension or sidecar profile only when the target pipeline explicitly supports it.

### Future adapters

Overte/UVW adapters must declare UV conventions, material-slot mapping, texture channel semantics and supported shader features. Never assume two avatar systems share the same UV layout.

## 10. Versioning

- `format_version` is an integer.
- Breaking schema changes increment the major format version.
- Readers should reject unsupported future major versions with a clear error.
- Minor additions should use optional fields and preserve unknown data.
