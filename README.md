# MakeSkin Studio

Standalone Windows 10/11 x64 skin texture editor built with C++17 and Qt 6.

## Product vision

A split workspace with a 2D UV editor on one side and a real-time 3D avatar preview on the other. Users can import a photograph as a non-destructive layer, position and transform it over a **single combined Head + Body UV atlas**, then blend it into the surrounding skin to reduce visible color and luminance differences while preserving facial detail. Both a single combined atlas and a split Head + Body texture layout are supported as editing targets. The UI now switches between independent Atlas, Head and Body editor instances; each retains its own loaded texture and layers. Each target also has an independent export-width setting and can be exported as a separate PNG while preserving UV aspect ratio. Material-slot binding and simultaneous multi-map 3D preview remain future work.

## Current implementation

- Qt 6 desktop application and CMake build.
- Independent UV guide display layer: load a transparent PNG, toggle visibility with a checkbox, preserve alpha, align it to the active base atlas, and keep it out of the skin composite/export. Visibility is persisted with QSettings; automated composite-isolation test added. Windows CI and manual desktop verification are pending.
- Side-by-side 2D UV workspace and OpenGL 3.3 3D OBJ mesh preview.
- Base UV texture loading and non-destructive photo overlays with move, scale, rotate and opacity controls; a layer manager supports selection, visibility, locking and stack ordering; each photo layer can also use a None/Ellipse alpha mask with adjustable 0–128 px edge feathering. Transforms and visibility are included in the UV composite and live 3D preview.
- Native C++ MHMAT text parser/writer baseline, preserving comments, entry order, repeated keys and unknown keys.
- File > Open MHMAT Material: parse common material fields and load its referenced diffuse/Base Color texture into the UV editor when the relative file exists.
- File > Export Combined Skin + MHMAT: export the current 2D composite as a PNG atlas and write a matching MHMAT file with a relative diffuseTexture reference.
- MakeHuman Assets menu: load a MakeHuman skin image, browse installed MHMAT skin materials (only entries with an existing diffuse texture are shown), load a MakeHuman `.proxy` asset and its referenced OBJ/MHMAT texture, or load a raw OBJ mesh.
- Native OBJ preview: reads positions, UVs, optional normals, triangulates polygon faces, supports negative OBJ indices and generates smooth normals if missing.
- MakeHuman morph editing: load an uncompressed sparse `.target` file, or use the bundled CC0 male/female muscularity preset slider (minimum → average → maximum). The preset fixes age to young and weight to average and requires the matching hm08 OBJ with 19,158 source position vertices. CPU deformation updates the 3D mesh live and regenerates smooth normals, including across UV seam duplicates.
- MakeHuman proxy loader: reads proxy metadata (`obj_file`, `material`, `basemesh`), resolves relative asset paths and loads the referenced static OBJ and diffuse skin map. It does not yet evaluate proxy fitting weights or rigging.
- Live skin preview: the current 2D composite is uploaded as the mesh Base Color texture whenever it changes; left-drag orbits, right/middle-drag pans vertically and horizontally, and the wheel zooms.
- File > Export Skin Texture Only: exports the current UV composite as a standalone PNG without a model or MHMAT sidecar; choose original size or 512/1024/2048/4096 px width while preserving the UV aspect ratio.
- PowerShell staging script for the official MakeHuman CC0 system assets, natural female skins and natural male skins.
- CMake install rule copies staged assets beside the executable.

**Build status:** Windows CI passed for the photo layer manager and the initial ellipse mask/feather implementation (run `46897718773`). The native morph-target parser, CPU deformation and bundled male/female muscularity slider are newly committed; their Windows build and CTest result are pending. Visual validation on a real desktop is still outstanding. The current reference OBJ is marked hm08 and is not yet certified compatible with the selected system proxy metadata. Advanced PBR material maps and production fusion are not implemented. Camera pan and standalone skin PNG export are implemented; automated resource categorization/loading and facial interpenetration diagnostics remain outstanding. MHMAT import currently inspects metadata; it does not yet bind all referenced maps to a live material. Fusion remains a masked alpha-blend baseline.

## Morph targets and body shape editing

The Body Shape panel now has three independent MakeHuman controls: overall muscularity (male/female macro), chest/pectoral volume, and back/latissimus volume. Overall muscularity uses young, average-weight CC0 target pairs with 50% as neutral; chest and back each use their own CC0 decrease/increase pair, also with 50% neutral. The three channels are added together from the original base mesh on every slider change, then smooth normals are regenerated. All bundled muscle channels require the matching hm08 OBJ declaring hm08 and containing exactly 19,158 source position vertices. This header/count gate does not prove vertex-order identity; use the official matching MakeHuman hm08 base OBJ. Arbitrary single `.target` files can also be loaded from the MakeHuman Assets menu. `.target.gz`, full macro interpolation across age/weight/gender, additional regional controls, corrective shapes and animation-aware muscle deformation remain future work.

## MakeHuman assets

The initial bundle includes:
- MakeHuman legacy base OBJ reference mesh (compatibility not yet confirmed against the system proxy metadata).
- MakeHuman system assets (including core skin textures and supporting assets).
- Natural female skin pack.
- Natural male skin pack.
- Default MHMAT material and CC0 license text.
- Official CC0 male/female minimum- and maximum-muscle morph targets (young, average-weight, hm08), with their CC0 license text.
- Official CC0 chest/pectoral and back/latissimus decrease/increase target pairs for hm08.

The selected three official archives are approximately 438 MB in total (publisher-listed archive sizes). They are downloaded locally during packaging and are not committed into this Git repository.

Run in PowerShell from the repository root:

    Set-ExecutionPolicy -Scope Process Bypass
    .\tools\Download-MakeHumanAssets.ps1

The script preserves each archive's internal directory structure under `assets/makehuman/packs/<pack-id>` so relative OBJ/MHMAT/texture references remain intact. It writes `download-manifest.json` with archive SHA-256 hashes and extracted counts, and generates `skin-catalog.json` and `proxy-catalog.json` with candidate compatibility marked `unverified`. The CMake install step copies the staged folder into the application distribution. The app's MakeHuman Assets menu starts browsing in the extracted `packs` directory.

The selected core assets are explicitly shared under CC0. Other MakeHuman community packs can have CC-BY or other licenses and are excluded until separately reviewed. MakeHuman application source code is AGPL-3.0; this asset bundle does not include or embed that application code.

Mesh inspection found 19,158 position vertices, 21,334 UV coordinates, no explicit vertex normals and 18,486 faces. The OBJ header identifies its basemesh as hm08 while the adjacent base.mhclo declares alpha_7, so this file is deliberately marked as a reference mesh until topology compatibility is proven. The app can inspect it but does not yet render it.

Sources:
- [MakeHuman asset packs](https://static.makehumancommunity.org/assets/assetpacks.html)
- [System asset pack](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html)
- [Natural female skins](https://static.makehumancommunity.org/assets/assetpacks/skins01.html)
- [Natural male skins](https://static.makehumancommunity.org/assets/assetpacks/skins02.html)

## UV guide layer

An independent transparent UV reference overlay is specified in [UV Guide Layer Specification](docs/UV_GUIDE_LAYER_SPEC.md). The planned layer has its own visibility checkbox, stays separate from editable photo layers, and is excluded from both skin texture export paths and the live 3D skin material. The specification is committed; implementation and Windows validation are still pending.

## V1 skin layout

- One combined Head + Body atlas; separate Head and Body texture files are deferred.
- Logical region masks may be used for face fitting and localized editing.
- Default resolution target: 1024 x 1024; optional 2048 x 2048.
- Avatar-specific UV profiles are required; do not assume all human meshes share the same UV layout.

## Build requirements

- Windows 10/11 x64
- Visual Studio 2022 C++ workload
- CMake 3.24+
- Qt 6.5+ (Widgets and OpenGLWidgets)

Configure with the Qt installation path:

    cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Languages

The Language menu supports English (default), Simplified Chinese, Japanese, Korean, German and French. The selected language is saved in application settings and takes effect after restarting the application. Qt translation catalogs are compiled into the executable resources.

## Controls

- File > Open Base Texture: load the combined Head + Body UV skin image.
- File > Add Photo Layer: import a photograph as a movable overlay.
- File > Open MHMAT Material: parse and inspect a MakeHuman material file; attempt to load its relative diffuseTexture image.
- File > Export Combined Skin + MHMAT: save the current combined Head + Body composite and a minimal MHMAT sidecar.
- MakeHuman Assets > Load MakeHuman Skin: load a selected skin texture into the UV editor.
- MakeHuman Assets > Browse Installed Skin Library: recursively scan installed MakeHuman packs, list MHMAT materials with existing diffuse textures, show material/texture paths and explicitly mark UV compatibility as unverified; applying a skin replaces the current UV base texture.
- MakeHuman Assets > Load MakeHuman Proxy Model + Skin: load a MakeHuman `.proxy` topology file, its referenced OBJ, and the diffuse map referenced by its MHMAT material.
- MakeHuman Assets > Load MakeHuman OBJ into 3D Preview: load a standalone OBJ mesh into the live preview.
- MakeHuman Assets > Inspect MakeHuman Base Mesh: inspect OBJ geometry counts.
- Body Shape > select Male/Female and click Load Muscle Preset: loads three independent channels. Overall muscularity: 0% minimum, 50% average, 100% maximum. Chest and Back / Latissimus: 0% decrease, 50% neutral, 100% increase. All channels require the official hm08 OBJ with 19,158 position vertices.
- MakeHuman Assets > Load MakeHuman Morph Target (.target): load one additional sparse target for the currently loaded mesh; only use a target authored for that exact base-mesh topology and vertex order.

See [MakeHuman Asset Integration Audit](docs/research/MAKEHUMAN_ASSET_INTEGRATION_AUDIT.md) for license scope, asset pack contents and model compatibility findings, and [MakeHuman Muscle Target Audit](docs/research/MAKEHUMAN_MUSCLE_TARGETS.md) for the CC0 morph target sources, vertex counts and muscularity interpolation.
- The Layers panel lists imported photo layers. Select a row to edit it, uncheck it to hide it, use Lock to prevent accidental dragging, and Move Up/Move Down to change compositing order.
- Each selected photo layer can use Mask: None or Ellipse. Feather controls the soft edge width from 0 to 128 source-image pixels; changes update the UV composite and 3D preview. The mask is non-destructive and does not modify the imported source image.
- Drag a selected photo layer in the UV canvas to move it. Use the Photo layer controls to scale (1–500%), rotate (-180° to 180°), adjust opacity (0–100%) or reset its original transform.
- Mouse wheel zooms the UV canvas.
- 3D preview: left-drag rotates; right- or middle-drag pans horizontally/vertically; wheel zooms.

## Upstream code reuse and licensing

The project may reuse/adapt MPFB2 implementation code under GPL-3.0. No MPFB2-derived source code has been copied into this repository yet. Before the first such source file is committed, the repository's top-level license and third-party notices will be updated for GPL compliance. Blender-bound code will be ported/reimplemented so Blender is not a runtime dependency.

Code licenses and asset licenses are reviewed separately. See `docs/research/MPFB2_PORTING_PLAN.md`.

## Design principles

1. Non-destructive editing; never overwrite source images.
2. UV image pixels are the editing coordinate space.
3. The 3D preview must eventually use the exact composite produced by the 2D editor.
4. Match low-frequency color and illumination while retaining high-frequency facial detail.
5. Keep mesh and UV profiles configurable.

See `docs/` for architecture, UV requirements, fusion design, material requirements and milestones.


### OBJ / MTL material preview

- OBJ `mtllib` single-library references are followed during mesh loading.
- MTL `newmtl` blocks and diffuse `map_Kd` references are parsed; common map options and quoted paths are supported.
- Relative diffuse texture paths resolve from the MTL file's directory and load into matching OBJ `usemtl` material groups.
- Explicit Head/Body editor composites override imported material diffuse textures.
- Automatic semantic Head/Body identification, multiple MTL libraries, and rendering of normal/bump/specular/AO maps are not yet implemented.


## MPFB2 Shape asset foundation

The Shape editor is intended to provide standalone MakeHuman/MPFB2-style parametric modeling, including macro body controls and detailed facial/body morphs. The current implementation is a staged foundation, not full feature parity yet.

To stage MPFB2's complete target library (compressed `.target.gz` files, target category metadata, macro metadata, and the upstream `_images` control illustrations) into the local asset tree:

```powershell
powershell -ExecutionPolicy Bypass -File tools/Import-MPFB2ShapeAssets.ps1
```

This copies assets to `assets/makehuman/mpfb2/targets` and preserves the MPFB2 asset license notice under `assets/makehuman/licenses`. The application build already copies the `assets/makehuman` tree beside the executable. Do not remove the license notice when redistributing the bundle.

The native morph parser now supports gzip-compressed targets through zlib. See [Shape editor feature parity](docs/SHAPE_EDITOR_MPFB2_FEATURE_PARITY.md) for the complete implementation and acceptance requirements. The dynamic full-body/face parameter UI and macro interpolation are still pending.
