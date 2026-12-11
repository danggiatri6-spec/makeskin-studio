# Avatar & Skin Library Runtime

## Runtime entry points

- UI: `web/src/AssetLibrary.tsx`
- Catalog: `web/public/library/catalog.json`
- Mount point: `web/src/App.tsx`

The browser loads the catalog from `import.meta.env.BASE_URL + library/catalog.json`. This keeps the path valid both at the Vite root and under the GitHub Pages repository prefix.

## Catalog contract

Each entry has a stable `id`, display name, publisher, kind, category tags, license statement, license status, distribution status, compatibility statement, source URL, project URL, and description.

### License status

- `verified`: the identified asset pack has a documented license for the described files.
- `review-required`: exact file-level terms or redistribution permission have not been approved.

### Distribution status

- `bundled`: the actual asset files are included in the MakeSkin distribution and have passed integrity checks.
- `source-available`: the publisher download is linked, but MakeSkin does not yet host the files.
- `review-required`: do not mirror or redistribute until intake review is complete.

A catalog entry must never be promoted to `bundled` merely because a public download URL exists.

## Compatibility labels

Compatibility descriptions are conservative. A VRM or GLB file remains standalone unless the import pipeline proves that its topology, vertex order, UV layout, material regions, and rig can be mapped to the canonical body. A license check and a mesh-compatibility check are independent gates.

## Next runtime stages

1. Download and extract the three official CC0 packs into a versioned asset origin.
2. Generate `download-manifest.json`, skin/proxy catalogs, archive SHA-256 values, and extracted-file integrity records.
3. Add a browser-side pack loader that resolves relative MHMAT texture paths without flattening the source directories.
4. Add asset thumbnails and a preview action using the existing Three.js viewport.
5. Import third-party collections only after file-level license and integrity review.
6. Keep large archives outside the Pages build artifact; serve versioned static assets from a dedicated object store/CDN or another suitable static origin.

## Current limitation

The first UI iteration is a searchable source catalog. It does not claim that the listed packs have been downloaded, extracted, or deployed. The official packs are currently marked `source-available`; third-party candidates are marked `review-required`.
