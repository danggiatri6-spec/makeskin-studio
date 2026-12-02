# MakeSkin / MPFB2 Material System Audit

Audit date: 2026-12-02

## Scope and sources

This is a source-level audit of the public repositories:

- Legacy MakeSkin: https://github.com/makehumancommunity/community-plugins-makeskin
- MPFB2: https://github.com/makehumancommunity/mpfb2

Primary files inspected in MPFB2:

- `docs/fileformats/mhmat.md`
- `docs/entities/material/makeskinmaterial.md`
- `docs/entities/material/enhancedskinmaterial.md`
- `docs/services/materialservice.md`
- `src/mpfb/entities/material/makeskinmaterial.py`
- `src/mpfb/entities/material/enhancedskinmaterial.py`
- `src/mpfb/services/materialservice.py`
- `src/mpfb/ui/create_assets/makeskin/`
- `src/mpfb/ui/create_assets/makeup/`
- `src/mpfb/data/node_trees/makeskin.json`
- `src/mpfb/data/node_trees/enhanced_skin.json`

This document records observed upstream behavior separately from MakeSkin Studio design decisions. It is not a claim that every upstream shader feature is supported by every target renderer.

## 1. Product distinction

### Legacy MakeSkin plugin

The legacy repository describes MakeSkin as a Blender add-on for authoring MakeHuman materials with a richer material model than the simple material workflow in MakeClothes. Its main workflow is to create/import a material, edit the Blender node setup, then export an MHMAT file and its referenced texture images.

The legacy repository's LICENSE is MIT. Reuse of its code is a possible option, provided the copyright and license notice are retained and dependencies are reviewed.

Source: https://github.com/makehumancommunity/community-plugins-makeskin

### MPFB2 MakeSkin

MPFB2's MakeSkin material class bridges MHMAT settings and Blender's node-based material system:

- Import direction: MHMAT settings are mapped into the `makeskin.json` node-tree template.
- Export direction: texture nodes and Principled BSDF values are read back into material settings and serialized as MHMAT.
- Referenced images can be copied alongside the exported MHMAT.
- Texture nodes are associated with the object's UV layer.

MPFB2's MakeSkin UI includes material creation, material import and MHMAT export. It also exposes texture-map creation controls for diffuse, normal, bump, displacement, specular, roughness, metallic, AO, opacity, emission, subsurface and transmission maps.

Important source-level caveat: the MPFB2 documentation records a displacement-map intensity key-case mismatch in the export path. We must not assume every upstream round-trip is lossless.

### Related MPFB2 systems

- Enhanced Skin: a separate PBR/subsurface-scattering node-tree workflow. It uses an enhanced skin node-group template and importer presets; the documented initial roughness is adjusted by skin tweaks.
- Makeup / Ink Layers: a separate overlay system. It creates texture nodes associated with a selected UV focus map, optionally creates a transparent image, and saves an image plus JSON metadata to the user library.
- MaterialService: identifies and manages material types and operations such as adding focus nodes and loading skin/material assets.

These are related systems, not all features of the legacy MakeSkin plugin itself.

## 2. MHMAT format observations

MPFB2 documents MHMAT as a line-oriented text format with `key value` entries and comments beginning with `#` or `//`. Texture paths are relative to the MHMAT file. Absent keys use defaults.

Observed groups include:

- Metadata: name, description, UUID, license, author, homepage, repeatable tags.
- Colors: diffuse, specular, emissive, ambient and viewport colors.
- Texture references: diffuse, bump, normal, displacement, specular, transmission, opacity, roughness, metallic, AO, emission color/strength and subsurface color/strength.
- Intensities: map influence values.
- SSS: enable flag and per-channel radius scales.
- Scalar properties: metallic, roughness, shininess, opacity, IOR and translucency.
- Boolean/render flags: shadeless, wireframe, transparent, alpha-to-coverage, backface culling, depthless, cast/receive shadows and auto-blend skin.
- MakeHuman viewport shader fields.

Aliases are accepted for some texture keys (for example, albedo/base-color aliases to diffuse texture). MakeSkin Studio should preserve unknown keys during import/export where practical rather than silently discarding data.

## 3. Texture and rendering lessons

- Base Color/Diffuse is the visible color/albedo image and can carry alpha in the documented workflow.
- Normal maps encode fine surface structure without increasing mesh density.
- Roughness, specular and metallic are distinct concepts; the app must not treat them as interchangeable.
- AO behavior is renderer-dependent. The legacy MakeSkin documentation notes that its AO map was not implemented by MakeSkin and that Blender's handling differs from MakeHuman's.
- SSS may be represented by scalar settings and/or maps, but its visual result depends on the target renderer and scene scale.
- A material file's presence of a field does not guarantee that MakeHuman, Blender, glTF viewers or a game engine will render it identically.

## 4. Ink / overlay lessons

MPFB2 Ink Layers demonstrate a useful non-destructive design pattern:

1. Keep the base material intact.
2. Add an independent image-texture layer.
3. Associate the layer with a named UV focus map.
4. Store layer metadata separately from the image.
5. Allow the layer to be saved and reused.

For MakeSkin Studio, the same pattern should support photo overlays, makeup, tattoos and local corrections. A photo layer must remain editable until the user explicitly commits/bakes it.

## 5. Licensing and reuse decision

- Legacy MakeSkin repository: MIT License. Candidate for selective code reuse with preserved notices and a dependency audit.
- MPFB2 code: `LICENSE.CODE.md` states GNU GPL v3. Copying MPFB2 code into this MIT-licensed project may impose GPL obligations on the combined/derivative distribution. Do not copy MPFB2 implementation code unless the project deliberately changes its licensing strategy and completes a legal review.
- MPFB2 assets have a separate asset licensing document. Do not assume code licensing also licenses bundled textures, node assets, example characters or other art assets.
- MHMAT is a documented text format. Implementing an independent parser/writer from the format description is preferable to copying GPL implementation code.
- Preserve attribution and license notices for any third-party code or assets actually reused.

This is an engineering license-risk note, not legal advice.

## 6. Decisions for MakeSkin Studio

1. Keep the app independent of Blender and MakeHuman at runtime.
2. Use an internal material/asset model; MHMAT is an import/export adapter, not the canonical project format.
3. Implement MHMAT parsing and writing independently from its documented text syntax.
4. Treat MakeSkin, Enhanced Skin and Ink Layers as three separate upstream concepts.
5. Add a first-class non-destructive layer model with UV focus masks.
6. Keep renderer capability declarations explicit; never promise SSS/AO/alpha parity across all engines.
7. Do not bundle upstream MPFB2 textures or shader assets until their individual asset licenses have been checked.

## 7. Open questions

- Verify the exact MHMAT key support and defaults needed by current MakeHuman releases.
- Verify which MHMAT keys survive import/export in the legacy plugin versus current MPFB2.
- Validate the target glTF material mapping, especially SSS, opacity and AO.
- Confirm the actual UV/material-slot layout of each candidate avatar before deciding Head/Body texture topology.
