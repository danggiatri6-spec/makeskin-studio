# Asset library catalog generation

After staging the official MakeHuman packs, optional curated MakeHuman 2 PBR archives and MPFB2 data, run:

```powershell
.\tools\Download-MakeHumanCommunityPacks.ps1
.\tools\Download-MH2CommunityPbrPacks.ps1
.\tools\Import-MPFB2ShapeAssets.ps1
.\tools\Build-AssetLibraryCatalog.ps1
```

This creates `assets/makehuman/asset-library.json`. It indexes MHCLO, PROXY, MHMAT, TARGET (including TARGET.GZ), OBJ, MHPOSE, BVH and image texture files (PNG/JPEG/WebP/BMP/TIFF) without flattening or modifying source assets. Each record includes a stable relative path, six-tab category, pack/source page, author where available, license, per-asset source URL, thumbnail source URL, SHA-256, byte size, thumbnail status and compatibility status. Image files are indexed as source-image assets; mesh/definition files without an actual source thumbnail remain model-render-pending.

The official pack downloader captures per-asset page metadata into `asset-pack-metadata.json`. The MakeHuman 2 PBR downloader preserves the upstream CC0/CC-BY manifests, original license files, GitHub release URLs and archive hashes under `mh2-community-source/` and `mh2-community-download-manifest.json`. Its CC-BY records keep pack authors where stated in the upstream description; the catalog also reads embedded `author` fields from individual assets when present. Missing attribution is not converted to CC0.

The generator uses official pack category metadata for single-category archives and the internal asset path for mixed archives. The generator intentionally leaves topology/UV compatibility as `unverified`: presence in the catalog is not proof that a proxy, garment, skin or target matches the active basemesh. Assets with no actual thumbnail are marked `model-render-pending`; the category glyph in the Qt browser is only a placeholder. Unknown local assets are labeled `unknown` license rather than incorrectly defaulting to CC0.
