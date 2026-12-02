# MPFB2 Code Reuse and Porting Plan

Date: 2026-12-02

## Decision

MakeSkin Studio may reuse and adapt MPFB2 implementation code under GPL-3.0. The project owner has explicitly confirmed that GPL obligations will be followed. The first skin workflow uses **one combined Head + Body UV texture**. Head/Body may exist as logical region labels and masks, but v1 does not require separate texture files.

The product remains a standalone Windows desktop application. Blender and MakeHuman are not runtime dependencies.

## Source files inspected

Repository: https://github.com/makehumancommunity/mpfb2

The following upstream files were retrieved and inspected from the current `master` tree:

- `src/mpfb/entities/material/mhmaterial.py`
- `src/mpfb/entities/material/mhmatkeys.py`
- `src/mpfb/entities/material/mhmatkeytypes.py`
- `src/mpfb/entities/material/makeskinmaterial.py`
- `src/mpfb/entities/material/enhancedskinmaterial.py`
- `src/mpfb/services/materialservice.py`
- `src/mpfb/ui/create_assets/makeskin/makeskinpanel.py`
- `src/mpfb/ui/create_assets/makeskin/operators/creatematerial.py`
- `src/mpfb/ui/create_assets/makeskin/operators/importmaterial.py`
- `src/mpfb/ui/create_assets/makeskin/operators/writematerial.py`
- `src/mpfb/ui/create_assets/makeup/makeuppanel.py`
- `src/mpfb/ui/create_assets/makeup/operators/createink.py`
- `src/mpfb/ui/create_assets/makeup/operators/writeink.py`
- `src/mpfb/data/node_trees/makeskin.json`
- `src/mpfb/data/node_trees/enhanced_skin.json`
- `LICENSE.CODE.md`
- `LICENSE.ASSETS.md`

This is a source-level portability audit. It is not yet a completed code port, build, or runtime validation.

## What is reusable

### 1. MHMAT data model and parser

`MhMaterial`, `mhmatkeys.py`, and `mhmatkeytypes.py` provide a useful reference and reusable implementation for:

- known key catalog and grouping;
- string, float, boolean, color, shader parameter, and texture-path values;
- key aliases and case normalization;
- relative texture path resolution;
- serialization back to MHMAT.

**Porting decision:** implement a native C++ MHMAT reader/writer in MakeSkin Studio, preserving the upstream behavior and edge cases. Preserve unknown lines/keys during round-trip where possible so newer material extensions are not silently discarded. Keep texture paths relative to the material file when exporting.

The existing C++ application should not require a Python interpreter merely to parse a material file.

### 2. MakeSkin material slot model

The upstream MakeSkin model identifies the practical texture channels:

- diffuse / Base Color;
- normal and bump;
- roughness;
- AO;
- metallic;
- specular;
- opacity;
- displacement;
- emission;
- transmission;
- subsurface color/strength and scalar settings.

**Porting decision:** map these to the internal `.mskin` manifest and a renderer-neutral material object. Base Color uses sRGB interpretation; normal and scalar/data maps use linear interpretation. Unsupported channels must remain preserved in the asset even if the v1 preview renderer does not display all of them.

### 3. Enhanced Skin shader design

The upstream Enhanced Skin implementation builds a Blender node group, including diffuse and normal texture inputs, roughness controls, pore/noise detail, bump and subsurface scattering controls.

**Porting decision:** reuse the material parameters and shader behavior as a specification, not the Blender node graph runtime. Reimplement the supported subset in the MakeSkin Studio preview shader. Do not claim exact Blender parity until visually tested against reference materials.

### 4. Ink / makeup layer model

MPFB2 MakeUp stores overlay images separately from the base material and associates a layer with a UV focus region. MaterialService stacks image/alpha layers over the base color. Focus UV maps are serialized as JSON (some bundled files are gzip-compressed).

**Porting decision:** adapt the layer concept to a general non-destructive photo/paint layer stack. Each layer record should include:

- stable layer ID and display name;
- source image path and embedded/linked policy;
- enabled/visible flag, opacity and blend mode;
- 2D transform (translation, scale, rotation);
- optional alpha mask;
- UV focus/region reference (default = full combined Head + Body UV);
- color-adjustment and feather/fusion settings.

The v1 photo layer uses the complete combined UV image as its coordinate space. Region masks are optional constraints, not separate Head and Body texture outputs.

## What cannot be copied unchanged into the standalone app

The inspected MPFB2 classes and operators depend on Blender-specific APIs and services:

- `bpy` material, mesh, object, node-tree, image and UV-layer objects;
- Blender node graph creation and evaluation;
- Blender UI panels, operators, context and property registration;
- Blender path and image datablock handling.

These modules cannot execute in the current Qt/C++ application without embedding Blender. Embedding Blender is explicitly out of scope.

**Implementation rule:** copy/adapt portable parsing and data logic where practical; translate Blender-bound operations into native C++/Qt/OpenGL components. Retain attribution and mark modifications in copied/derived files.

## Proposed native module mapping

| MakeSkin Studio module | Responsibility | Upstream reference |
|---|---|---|
| `src/material/MhMatDocument.*` | Parse/write MHMAT, unknown-field preservation | `mhmaterial.py`, `mhmatkeys.py`, `mhmatkeytypes.py` |
| `src/material/SkinMaterial.*` | Renderer-neutral material/channel model | `makeskinmaterial.py` |
| `src/material/SkinShaderParameters.*` | PBR, pore and SSS parameter model | `enhancedskinmaterial.py`, node tree JSON |
| `src/layers/SkinLayer.*` | Non-destructive layer metadata and transforms | MakeUp operators, `MaterialService` |
| `src/layers/LayerCompositor.*` | CPU/GPU alpha compositing and masks | Ink-layer alpha-mixer logic |
| `src/render/AvatarPreview.*` | Native mesh/UV/material preview | Replace Blender node evaluation |

Names are proposed. Before creating these files, inspect the current repository tree to avoid duplicate or conflicting classes.

## Combined Head + Body UV decision

V1 uses one complete skin atlas for Head + Body. The preview mesh must use the same UV coordinates and the exact composite exported by the 2D editor.

- Default working/export resolution: 1024 x 1024.
- Optional high-detail resolution: 2048 x 2048.
- 4096 is not a default target.
- Head and Body region masks may be included as metadata for localized editing, face-photo fitting and future compatibility.
- Do not assume all avatar models share the same atlas layout. A profile must describe UV orientation, image dimensions, mesh/material assignment and seam behavior.
- Do not split the texture into separate Head and Body images in v1.

## GPL and third-party compliance gate

MPFB2 identifies its program source as GPLv3 and its bundled assets separately under CC0 in the upstream license files. These are different license scopes.

Before the first MPFB2-derived source file is committed to MakeSkin Studio:

1. Change the repository's top-level license from MIT to a GPL-3.0-compatible license notice for the combined covered work; do not continue presenting a GPL-derived combined program as MIT-only.
2. Include the full GPL-3.0 license text and upstream copyright/attribution notices.
3. Mark each copied or adapted file with its upstream origin, original copyright notice, license, and a short modification notice.
4. Keep a `THIRD_PARTY_NOTICES.md` inventory with exact file paths, upstream commit/revision, license, and modifications.
5. When distributing binaries, provide the Corresponding Source and required installation/build scripts under GPL terms.
6. Review Qt and every other linked dependency's license/exception and distribution obligations.
7. Review every model, texture, font, icon and other bundled asset separately. MPFB2's code license does not automatically license all assets.

This document is an engineering compliance checklist, not legal advice.

## Immediate implementation order

1. Add the GPL/third-party notice infrastructure before copying code.
2. Implement native MHMAT parse/write and tests using known-good sample files.
3. Replace the current placeholder photo overlay with a real layer model: select, move, scale, rotate, opacity, visibility, ordering, undo/redo.
4. Implement a full-atlas compositor with non-destructive masks and feathering.
5. Add a real glTF/GLB avatar loader and renderer; verify UV orientation and seams using an actual combined Head + Body atlas.
6. Connect the exact exported composite to the 3D preview.
7. Add Lab-based color adaptation and multiscale fusion after basic layer/UV correctness is proven.

## Verification status

- [x] Retrieved and inspected MPFB2 parser, key catalog and material code.
- [x] Retrieved and inspected MakeSkin and MakeUp UI/operator code.
- [x] Confirmed Blender API coupling in material creation, node application and UI operators.
- [x] Confirmed upstream separates code licensing from asset licensing.
- [x] Recorded the combined Head + Body v1 decision.
- [ ] No MPFB2 source code has yet been copied into this repository.
- [ ] No native parser port has yet been implemented.
- [ ] No real 3D avatar loader/rendering has yet been implemented or verified.
- [ ] No Windows build has yet been verified.
