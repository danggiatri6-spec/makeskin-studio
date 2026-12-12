# Asset library catalog generation

After staging the official MakeHuman packs and MPFB2 Shape data, run:

```powershell
.\tools\Build-AssetLibraryCatalog.ps1
```

This creates `assets/makehuman/asset-library.json`. It indexes MHCLO, PROXY, MHMAT, TARGET (including TARGET.GZ), OBJ, MHPOSE and BVH files without flattening or modifying source assets. Each record includes a stable relative path, six-tab category, pack/source page, author when declared in the metadata, license, SHA-256, byte size, thumbnail path/status and compatibility status.

The generator intentionally leaves compatibility as `unverified`: presence in the catalog is not proof that a proxy, garment, skin or target matches the active basemesh. Assets with no actual thumbnail are marked `model-render-pending`; the category glyph in the Qt browser is only a placeholder.
