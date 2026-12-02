# MakeHuman Asset Integration Audit

Date: 2026-12-02

## Decision

Stage MakeHuman Community core graphical assets inside the MakeSkin Studio application distribution, without bundling the MakeHuman application itself or requiring Blender.

V1 keeps one combined Head + Body atlas. MakeHuman skin images are candidate base textures and photo/fusion references; each asset still needs an avatar UV compatibility check before being treated as a verified skin for the bundled mesh.

## License findings

The MakeHuman project uses a split license:
- MakeHuman application source code: AGPL-3.0.
- Core graphical assets (base mesh, targets and skins): CC0-1.0, according to the MakeHuman Community license information and asset license file.

This integration stages graphical assets only. It does not embed MakeHuman application source code. The AGPL license of the application source therefore must not be incorrectly applied to the CC0 asset files.

Official references:
- https://github.com/makehumancommunity/makehuman/blob/master/LICENSE.ASSETS.md
- https://github.com/makehumancommunity/makehuman/blob/master/LICENSE.CODE.md
- https://www.makehumancommunity.org/about/license.html
- https://static.makehumancommunity.org/assets/assetpacks.html

## Selected official CC0 packs

| Pack | Published size | Scope | License |
|---|---:|---|---|
| MakeHuman system assets | 267 MB | System skins, proxy meshes, eyes, teeth, hair and related assets | CC0 |
| Skins 01 | 99 MB | Natural female skin textures | CC0 |
| Skins 02 | 72 MB | Natural male skin textures | CC0 |

Approximate combined archive size: 438 MB. These archives are intentionally not committed to Git because of repository size. `tools/Download-MakeHumanAssets.ps1` downloads and stages the packs locally into `assets/makehuman`; CMake install copies the staged folder into the application distribution.

CC-BY and other third-party packs are excluded from this initial bundle. They can be added later only with their required attribution and license metadata.

## Model file inspection

The official MakeHuman repository file `makehuman/data/3dobjs/base.obj` was retrieved and text-inspected.

Observed OBJ records:
- 19,158 position vertices (`v`)
- 21,334 texture coordinates (`vt`)
- 0 explicit vertex-normal records (`vn`)
- 18,486 face records (`f`)

The OBJ header labels its basemesh as `hm08`. The adjacent `base.mhclo` file inspected from the same repository declares `basemesh alpha_7`. This is a compatibility warning: do not assume this legacy OBJ and the clothing/proxy metadata describe the same topology or can be paired without verification.

For that reason the download script names it `makehuman_base_reference.obj`. It is staged as a reference model, not yet declared the production MakeSkin Studio avatar mesh. The selected system asset pack also contains proxy mesh assets; those must be inspected and matched to their corresponding metadata before selecting the final mesh.

The current application can inspect an OBJ's vertex/UV/face counts. It does not yet render OBJ geometry in the 3D preview.

## Current integration

- `assets/makehuman/asset-catalog.json`: machine-readable pack catalog and source/license metadata.
- `assets/makehuman/README.md`: bundle instructions and limitations.
- `tools/Download-MakeHumanAssets.ps1`: downloads official CC0 packs, extracts relevant categories, downloads the reference OBJ and default MHMAT, and copies the CC0 license text.
- `MakeHuman Assets > Load MakeHuman Skin...`: loads a selected image into the UV editor as the current base texture.
- `MakeHuman Assets > Inspect MakeHuman Base Mesh...`: counts OBJ records and reports the result.
- CMake install rule stages `assets/makehuman` beside the executable if the folder has been populated.

## Not yet verified

- The PowerShell download/extraction script has not been run on Windows.
- The three archives have not yet been downloaded into this environment.
- Exact per-skin image dimensions and UV compatibility have not yet been audited.
- The system pack's proxy meshes have not yet been matched to rig/target metadata.
- The reference OBJ has not yet been rendered.
- No MakeHuman skin is yet certified as a seamless texture for the current combined Head + Body target mesh.
- The 3D preview is not implemented.

## Next technical steps

1. Run the staging script on Windows and record archive hashes and extracted file counts.
2. Generate a skin catalog from all `.mhmat` and image pairs, resolving relative paths.
3. Inspect texture dimensions, color spaces, alpha channels and duplicate images.
4. Inspect candidate proxy OBJ meshes and their metadata; select a compatible female/male base mesh pair or one shared topology.
5. Verify UV islands with a checker texture and apply selected skin maps to the candidate mesh.
6. Implement a native OBJ/glTF mesh renderer and connect selected skin textures to it.
7. Only then mark a model/skin pair as a verified built-in preset.
