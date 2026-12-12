# Asset Thumbnail Rendering

## Goal

Replace placeholder category glyphs with deterministic previews rendered from the actual asset whenever the source format is supported.

## Thumbnail states

Every catalog item has one explicit preview state:

- `source_thumbnail`: genuine upstream thumbnail;
- `rendered_3d`: generated from the actual mesh;
- `material_preview`: generated from a material/texture asset;
- `placeholder`: category icon only;
- `failed`: generation attempted but failed, with a diagnostic.

The UI must distinguish these states. A placeholder must never be presented as a model render.

## Supported source classes

Initial renderer adapters:

- OBJ: mesh preview with material references where available;
- GLB/GLTF: scene preview preserving node transforms and materials;
- MHCLO/PROXY: resolve referenced mesh and material through the asset catalog before rendering;
- MHMAT: sphere or head/skin swatch using referenced textures;
- image textures: color-managed 2D thumbnail, with alpha checkerboard where useful.

TARGET and pose files are not standalone meshes. They require a compatible reference mesh and must be labelled as derived previews.

## Determinism

- fixed camera presets and framing rules per category;
- fixed preview lighting and neutral background;
- bounded texture resolution and render time;
- stable thumbnail dimensions and color space;
- cache key includes source content hash, renderer version and preview settings;
- failed renders preserve diagnostics and do not block catalog generation.

## Camera framing

Use bounds-based framing with category-specific bias: face for head/skin, full silhouette for clothing, top/side bias for shoes, and centered crop for accessories. Avoid clipping long hair or tall accessories.

## Acceptance

- each rendered thumbnail traces to a source asset hash;
- unsupported formats remain visibly placeholders;
- repeated generation with identical inputs produces equivalent output;
- corrupt files fail safely;
- thumbnail generation can be rerun incrementally without rerendering unchanged assets.
