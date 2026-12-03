# MakeHuman Asset Bundle

This folder is populated by `tools/Download-MakeHumanAssets.ps1`.

## Included official CC0 packs

- MakeHuman System Assets
- Natural Female Skins (Skins 01)
- Natural Male Skins (Skins 02)

Each archive is extracted into its own directory under `packs/`. The script preserves the archive's complete internal directory structure. This matters because proxy and MHMAT files reference OBJ and image files using relative paths. Flattening folders can break references or overwrite files with duplicate names.

After downloading, `download-manifest.json` records each archive's SHA-256, source URL, extracted file count, proxy count, MHMAT count and image count. The script also generates `skin-catalog.json` and `proxy-catalog.json`. Skin entries include the MHMAT path, diffuse texture reference, resolved texture path and UV compatibility status; proxy entries include OBJ/material references and basemesh declaration. All compatibility values begin as `unverified`. The upstream CC0 asset license is saved as `CC0-LICENSE.txt`.

## Bundled CC0 muscle targets\n\nThis repository also includes four official MakeHuman CC0 morph targets under morphs/muscle: male/female, young, average-weight, minimum-muscle and maximum-muscle endpoints. They are based on hm08. The accompanying CC0 legal text is in morphs/CC0-LICENSE.txt. The app's first muscularity slider uses these endpoints with the neutral base mesh as the 50% midpoint. It deliberately requires an OBJ declaring hm08 and containing exactly 19,158 source position vertices. The source vertex order must still be the official matching hm08 order; the header/count check is not a cryptographic topology proof. See docs/research/MAKEHUMAN_MUSCLE_TARGETS.md.\n\n## Download

Run from the repository root in PowerShell:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\\tools\\Download-MakeHumanAssets.ps1
```

Optional switches: `-SkipSystemAssets`, `-SkipFemaleSkins`, `-SkipMaleSkins`, and `-InstallRoot "D:\\MakeSkinStudioAssets"`.

Archives are cached in the user's temporary directory. Existing extracted pack directories are kept; delete a pack directory only when you intentionally want to re-extract it.

## Compatibility and limitations

- The selected core MakeHuman graphical assets are published under CC0-1.0. Third-party community assets are excluded unless their own license is audited.
- The legacy `models/makehuman_base_reference.obj` is reference-only. Its `hm08` marker conflicts with adjacent metadata declaring `alpha_7`; it is not a verified production topology.
- The application can load a selected `.proxy` file's referenced static OBJ and MHMAT diffuse texture. It does not yet apply proxy vertex-fitting weights, targets, rigging or morphs.
- Do not label any downloaded model/skin pair verified until UV orientation, texture seams and proxy-to-base-mesh compatibility are inspected.

Archives are intentionally not committed to Git because of their size.


Regional muscle targets are also bundled under `morphs/muscle/regions`: chest/pectoral and back/latissimus decrease/increase pairs. All four are official CC0 hm08 targets. The Body Shape panel exposes them as separate 0–100% sliders with 50% neutral; see `docs/research/MAKEHUMAN_MUSCLE_TARGETS.md`.


## Official face and head morph targets

The asset installer also retrieves the MakeHuman Community face/head TARGET collection from the pinned upstream revision `a8bc2d54ff0ac92e78ff71431b1023eda42bf482`. It preserves category folders under `targets/`:

- cheek, chin, ears, eyebrows, eyes, forehead, head, mouth, nose and asymmetry.

The MakeHuman project license distinguishes AGPL application code from CC0 graphical assets and explicitly includes targets/modifiers in the CC0 asset category. The installer stores the upstream `LICENSE.ASSETS.md` as `CC0-LICENSE.txt` and generates `face-target-manifest.json` with source revision and per-category counts.

The application includes `face-morph-mappings.json`, a curated 30-control mapping across eight concise groups. The Face Editor loads the paired target files into additive morph channels and enables the controls only when the loaded OBJ declares hm08, contains exactly 19,158 source positions, and every target declares hm08 with in-range vertex indices. This metadata/range gate is a necessary compatibility check, not a cryptographic proof of vertex order; use the official MakeHuman hm08 base mesh with its original vertex order.
