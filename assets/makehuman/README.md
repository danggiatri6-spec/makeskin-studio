# MakeHuman / MPFB2 Asset Library

The full library is staged by `tools/Download-MakeHumanCommunityPacks.ps1` and `tools/Import-MPFB2ShapeAssets.ps1`. The official MakeHuman Community manifest currently lists 78 packs, including CC0 and CC-BY resources, mapped to Shape, Skin, Cloth, Hair, Shoes and Accessories.

## Official MakeHuman Community packs

All 78 packs are extracted into their own directories under `community-packs/`. This includes the system assets, skins, target morphs, poses, clothes, hair, shoes, accessories, material packs and functional packs. The manifest preserves the official source page, direct download URL, category and license for each pack. The script preserves the archive's complete internal directory structure. This matters because proxy and MHMAT files reference OBJ and image files using relative paths. Flattening folders can break references or overwrite files with duplicate names.

After downloading, `community-download-manifest.json` records each archive's SHA-256, source URL, extracted file count and per-pack metadata status. `asset-pack-metadata.json` preserves per-asset author, license, source page and thumbnail URL, especially for CC-BY attribution. `asset-library.json` records every supported asset file, category, relative path, SHA-256, size, license, author, thumbnail and compatibility status. The original archive folder structure and native `.thumb` images are retained.

## Bundled CC0 muscle targets\n\nThis repository also includes four official MakeHuman CC0 morph targets under morphs/muscle: male/female, young, average-weight, minimum-muscle and maximum-muscle endpoints. They are based on hm08. The accompanying CC0 legal text is in morphs/CC0-LICENSE.txt. The app's first muscularity slider uses these endpoints with the neutral base mesh as the 50% midpoint. It deliberately requires an OBJ declaring hm08 and containing exactly 19,158 source position vertices. The source vertex order must still be the official matching hm08 order; the header/count check is not a cryptographic topology proof. See docs/research/MAKEHUMAN_MUSCLE_TARGETS.md.\n\n## Download and index the complete library

Run from the repository root in PowerShell:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\\tools\\Download-MakeHumanCommunityPacks.ps1
.\\tools\\Import-MPFB2ShapeAssets.ps1
.\\tools\\Build-AssetLibraryCatalog.ps1
```

Use `-SkipCCBY` only when intentionally building a CC0-only set. CC-BY packs are included by default, and the per-asset attribution metadata is retained. Use `-Force` on the community downloader only when you intentionally want to replace extracted pack folders. The older `Download-MakeHumanAssets.ps1` script remains as a legacy three-pack CC0 subset downloader; it is not the full library workflow.

## License and attribution

CC0 assets are included with the upstream asset license notices. CC-BY assets are included only with their official source pages and per-asset author/license metadata. The Windows packaging workflow fails rather than publishing a CC-BY bundle when required attribution metadata cannot be collected. The MPFB2 Shape target data is imported separately from the MPFB2 program code and retains `LICENSE.ASSETS.md`.

## Compatibility and limitations

- The selected core MakeHuman graphical assets are published under CC0-1.0. Third-party community assets are excluded unless their own license is audited.
- The legacy `models/makehuman_base_reference.obj` is reference-only. Its `hm08` marker conflicts with adjacent metadata declaring `alpha_7`; it is not a verified production topology.
- The application can load a selected `.proxy` file's referenced static OBJ and MHMAT diffuse texture. It does not yet apply proxy vertex-fitting weights, targets, rigging or morphs.
- Do not label any downloaded model/skin pair verified until UV orientation, texture seams and proxy-to-base-mesh compatibility are inspected.

Archives are intentionally not committed to Git because of their size.


Regional muscle targets are also bundled under `morphs/muscle/regions`: chest/pectoral and back/latissimus decrease/increase pairs. All four are official CC0 hm08 targets. The Body Shape panel exposes them as separate 0–100% sliders with 50% neutral; see `docs/research/MAKEHUMAN_MUSCLE_TARGETS.md`.
