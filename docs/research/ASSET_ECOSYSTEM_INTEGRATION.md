# MakeSkin Studio asset ecosystem integration

## Scope

The staging pipeline targets two independently maintained sources:

1. The current MakeHuman Community official Asset Packs index.
2. The MakeHuman-2 community CC0 pack repository and its machine-readable community_packs.json index.
3. The MakeHuman-2 community CC-BY pack repository and its machine-readable community_packs.json index.

The downloader discovers official pack detail pages from the official index and extracts the actual ZIP mirror URL from each page. It assigns CC0 or CC-BY only when the download URL identifies that license; other cases are marked REVIEW-REQUIRED.

Community CC0 and CC-BY packs are discovered from their respective repository JSON indexes. The CC0 repository provides a CC0-1.0 license. The CC-BY repository License file identifies CC-BY 4.0 and requires attribution, a license link, and indication of modifications.

## Run

    pwsh -NoProfile -ExecutionPolicy Bypass -File tools/Download-MakeHumanAssets.ps1

Options: -SkipOfficial, -SkipCommunity, -IncludeLegacyCommunity, -ForceRefresh, -InstallRoot, -RetryCount.

Downloads are cached under the current user's TEMP directory. Extracted packs preserve their folder trees under assets/makehuman/packs/.

## Generated files

- download-manifest.json: pack source, archive hash, size, license, download status and failures.
- asset-catalog.json: file-level index across all extracted packs.
- LICENSE-MakeHuman-Community-CC0-1.0.txt: community CC0 notice.
- LICENSE-MakeHuman-Community-CC-BY-4.0.txt: community CC-BY 4.0 notice.
- ASSET-LICENSE-NOTICE.txt: redistribution notice.

Compatibility is deliberately marked not-yet-validated. Downloading an asset is not proof that its MHCLO, OBJ, proxy, target or material references load correctly.

## Known limitations

- The legacy MakeHuman user asset repository is currently not browseable. Its downloadable files remain online and a master metadata JSON is documented by the community, but the canonical metadata URL and a stable replacement API must be verified before an automated importer is enabled.
- The separate MakeHuman-2 AGPL asset repository currently describes its available packs as legacy originals; it is excluded from the default bundle because the maintained CC0/CC-BY repositories provide newer alternatives. Revisit it if updated assets appear and review the AGPL obligations before redistribution.
- Third-party sources require a verifiable license and redistribution permission. A public download URL alone is not permission to redistribute.
- The Qt browser currently indexes common asset files and exposes source/license metadata. Thumbnail grids, interactive 3D garment previews, format conversion, rig retargeting and clothes fitting are not implemented yet.
