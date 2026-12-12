# MakeHuman and MPFB2 asset library

MakeSkin Studio stages two complementary libraries:

1. The 78-pack MakeHuman Community catalogue, including current system, skin, target, pose, clothing, hair, shoe, accessory, material and functional packs.
2. MPFB2's CC0 data library, including hm08 basemesh, targets, macro metadata, rig definitions and weights, poses, expressions, node trees, UV data, mesh metadata and reference textures.

For additional modernized community content, the optional MakeHuman 2 PBR expansion stages the 40 current hm08 archives published by the MakeHuman 2 CC0 and CC-BY repositories. It intentionally selects the current hm08 release archives rather than downloading both the old legacy archive and its upgraded duplicate. The selected expansion is about 2.05 GB compressed (release asset sizes checked from GitHub Releases on 2026-12-12).

## Six categories

- Shape: basemeshes, targets, morphs, proxies, rigs, poses and expressions.
- Skin: body/face skins, eyes, teeth, tongue and skin/eye materials.
- Cloth: shirts, pants, dresses, suits, underwear and costumes.
- Hair: hair meshes, eyebrows, eyelashes, beards and hair materials.
- Shoes: shoes, boots and sandals.
- Accessories: glasses, hats, jewelry, gloves, masks, nails and body parts.

Mixed archives are classified by each asset's internal folder where possible. Original filenames and folder structure are retained because MHCLO, MHMAT, OBJ and texture files use relative references.

## Download and build the complete offline bundle

Run from the repository root in PowerShell:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\tools\Download-MakeHumanCommunityPacks.ps1
.\tools\Download-MH2CommunityPbrPacks.ps1
.\tools\Import-MPFB2ShapeAssets.ps1
.\tools\Build-AssetLibraryCatalog.ps1
```

Use `-SkipCCBY` on both downloaders to stage only CC0 assets. Use `-IncludeAGPL` on the MakeHuman 2 PBR downloader to opt into the separate AGPL-licensed archive pool; its original license is retained and it is excluded by default. Use `-Force` only when intentionally replacing an extracted pack directory. Archives are cached in the system temporary directory and are not committed to Git.

The manual GitHub Actions workflow `Build fully bundled MakeSkin Studio offline library` builds, tests and packages the complete portable Windows application with the staged offline asset library. It includes options to omit the additional MakeHuman 2 PBR expansion, omit CC-BY packs or opt into the separate AGPL pool. The normal Windows application build does not download the additional 2 GB expansion; this keeps ordinary application CI from repeatedly transferring a very large optional asset bundle.

## Source repositories and licenses

- MakeHuman Community asset packs: https://static.makehumancommunity.org/assets/assetpacks/
- MPFB2 asset data: https://github.com/makehumancommunity/mpfb2
- MakeHuman 2 CC0 curated PBR archive: https://github.com/Makehuman-2/MH2_Asset_Repository_CCO
- MakeHuman 2 CC-BY curated PBR archive: https://github.com/Makehuman-2/MH2_Asset_Repository_CC-By

The MakeHuman 2 CC0 and CC-BY repository manifests, release asset URLs, original license files, source descriptions and archive SHA-256 hashes are retained with the staged bundle. CC-BY author fields are taken from embedded asset metadata where available; a pack-level description is not treated as proof that every contained asset has an identified author. Any unresolved attribution is marked for review rather than silently relabeled CC0. AGPL-only MakeHuman 2 archives are excluded by default; the optional downloader switch `-IncludeAGPL` stages them in a separately identified pool with their AGPL license file.

MPFB2 program code is GPL-3.0, while its graphical data assets are separately CC0-1.0. This importer stages the data directory, not the MPFB2 program code.

## Catalog and preview status

`asset-library.json` indexes supported MHCLO, PROXY, MHMAT, TARGET, TARGET.GZ, OBJ, MHPOSE and BVH files. Each record includes its relative path, category, source, author where available, license, SHA-256, byte size, thumbnail path/status and compatibility status.

The Qt asset browser uses the pack manifests as its primary category source. It displays actual source thumbnails when present. A generated category glyph is only a placeholder; assets without real thumbnails remain marked `model-render-pending`. Topology, UV and garment-fit compatibility remain `unverified` until checked against the active base mesh.

## Safety and reproducibility

- ZIP extraction rejects absolute paths, drive-qualified paths and parent-directory traversal.
- Archive size is compared with the publisher's release metadata.
- Original archive directory layout and source license files are retained.
- No asset is marked compatible solely because it appears in the library.
- The Windows CI syntax check does not itself prove that all archives downloaded or that every asset loads. The manual full-bundle workflow must complete before the portable package can be called ready.
