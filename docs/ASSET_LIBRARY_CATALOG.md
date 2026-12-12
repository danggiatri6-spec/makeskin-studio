# Asset library catalog generation

After staging the official MakeHuman packs and MPFB2 Shape data, run:

```powershell
.\tools\Download-MakeHumanCommunityPacks.ps1
.\tools\Import-MPFB2ShapeAssets.ps1
.\tools\Build-AssetLibraryCatalog.ps1
```

This creates `assets/makehuman/asset-library.json`. It indexes MHCLO, PROXY, MHMAT, TARGET (including TARGET.GZ), OBJ, MHPOSE and BVH files without flattening or modifying source assets. Each record includes a stable relative path, six-tab category, pack/source page, author where available, license, per-asset source URL, thumbnail source URL, SHA-256, byte size, thumbnail status and compatibility status.

The downloader also captures the official pack pages' per-asset metadata tables into `asset-pack-metadata.json`, including asset name, type, author, license, thumbnail and source URL. This is the attribution record for CC-BY assets. The build workflow checks this metadata and reports missing author information rather than silently assuming attribution is complete.

The generator intentionally leaves topology/UV compatibility as `unverified`: presence in the catalog is not proof that a proxy, garment, skin or target matches the active basemesh. Assets with no actual thumbnail are marked `model-render-pending`; the category glyph in the Qt browser is only a placeholder. Unknown local assets are labeled `unknown` license rather than incorrectly defaulting to CC0.
