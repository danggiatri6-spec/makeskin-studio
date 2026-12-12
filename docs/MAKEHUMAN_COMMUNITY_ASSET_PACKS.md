# MakeHuman Community full asset-pack integration

This repository tracks the MakeHuman Community asset-pack index and stages the complete pack collection without flattening its internal folders.

## Source and licensing

The upstream asset-pack index is https://static.makehumancommunity.org/assets/assetpacks/. It lists the current system, target, pose, material, mesh and functional packs. The index distinguishes CC0 and CC-BY packs. CC-BY is included by default; use `-SkipCCBY` for a CC0-only staging pass. Each installed pack records its source page, resolved mirror URL, license identifier, archive SHA-256 and extracted file count. Individual asset metadata and author fields remain inside the original pack.

The optional modernized third-party expansion is maintained in the MakeHuman 2 repositories https://github.com/Makehuman-2/MH2_Asset_Repository_CCO and https://github.com/Makehuman-2/MH2_Asset_Repository_CC-By. The importer uses GitHub Release metadata as the authoritative archive list and downloads only current `hm08-*.zip` assets, not the duplicate `legacy-*.zip` copies. On 2026-12-12, this resolved to 17 CC0 and 23 CC-BY archives, approximately 2.05 GB compressed. It preserves the repositories' manifests and license files. Mixed packs are categorized per asset using their internal folder layout. AGPL-only archives are excluded by default; pass `-IncludeAGPL` to the MakeHuman 2 PBR downloader to stage this separate license pool and retain its original AGPL license file.

The MPFB2 program code is GPL-3.0, but its graphical asset files are separately CC0-1.0; this project imports assets only and does not copy MPFB2 program logic. See https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.md and https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.ASSETS.md.

## Download the complete collection

From the repository root in PowerShell:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\tools\Download-MakeHumanCommunityPacks.ps1
.\tools\Download-MH2CommunityPbrPacks.ps1
# Optional AGPL archive pool:
.\tools\Download-MH2CommunityPbrPacks.ps1 -IncludeAGPL
```

The second command stages the optional ~2.05 GB modernized PBR expansion. Run it when the expanded third-party archive library is required; the standard Windows code-build workflow does not repeat this large download. By default, the script downloads all packs in `assets/makehuman/asset-packs-manifest.json`, including CC-BY packs. Use `-SkipCCBY` for a CC0-only staging pass. Existing extracted folders are retained unless `-Force` is supplied. Archives are cached in the system temporary directory and are not committed to Git.

The script checks archive size and rejects path traversal entries before extraction. It preserves archive folder structure and writes `community-download-manifest.json` with SHA-256 hashes and actual extracted file counts. It does not claim that every asset has been validated against the current MakeSkin base topology.

## Category mapping

The upstream asset pack types are mapped into the six MakeSkin Studio tabs: Shape, Skin, Cloth, Hair, Shoes and Accessories. Poses and facial/viseme deformation assets are mapped under Shape; eye materials and skins under Skin; clothing sets under Cloth; hair, eyebrows and eyelashes under Hair; shoes/boots under Shoes; glasses, hats, jewelry, gloves, masks and body parts under Accessories.

The six-tab UI is a presentation taxonomy. Original filenames, relative references, MHCLO/MHMAT/OBJ/TARGET relationships and per-asset upstream metadata must remain untouched. Mixed packs are not forced into one tab; when the manifest identifies multiple types, each asset is classified from its path within the archive.

## Thumbnail policy

Use upstream per-asset thumbnails where provided in the pack. For assets without an image thumbnail, generate a model preview in a later indexing pass. A category placeholder must never be presented as a real asset thumbnail. Compatibility and preview status must remain explicit in the catalog.
