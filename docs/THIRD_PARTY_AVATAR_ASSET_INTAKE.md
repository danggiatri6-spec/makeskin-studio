# Official + Third-Party Avatar Asset Intake

Status: expanded scope for the built-in library; sources below are candidates, not yet downloaded or compatibility-approved.

## Product decision

The built-in library is intended to contain the complete set of assets that MakeSkin Studio can lawfully redistribute and technically support from:
1. Official MakeHuman / MPFB core assets and official asset packs.
2. Third-party assets distributed through the MakeHuman community repositories and asset packs.
3. Independent open-license avatar and skin projects, including VRM/GLB collections and GitHub-hosted projects.

"All" means all discovered assets that pass the project's legal, integrity, compatibility and quality gates. It does not mean copying every file from the internet regardless of license, author terms, or technical fit. The catalogue must expose the full approved collection and clearly separate built-in compatible assets from standalone avatars and import-only assets.

## Three compatibility classes

- `canonical-compatible`: skin/material/body-shape/clothing asset validated against MakeSkin's single canonical body mesh, vertex order, UV and rig. These can participate in the shared clothing and skin system.
- `standalone-avatar`: a complete third-party avatar with its own mesh/UV/rig (for example, a VRM). It can be included as a selectable avatar only when its license permits redistribution and its format/rig passes runtime validation. It must not be mislabeled as a canonical skin or assumed to share canonical clothing.
- `import-only`: source/license/format/compatibility is incomplete, or redistribution is not allowed. The app may support user-local import where legally appropriate, but must not bundle or host the asset.

Do not force unrelated topology/UVs into the canonical standard by changing the original source silently. A conversion/retarget adapter must be explicit, reversible where possible, and tested.

## Official source coverage

The official MakeHuman asset-pack index lists material packs (including natural female, natural male and non-natural skins), mesh packs (body parts, brows, lashes, glasses, gloves, hair, hats, masks, pants, shirts, shoes, skirts, suits and underwear), and functional packs (hair editor, visemes and face units). Each pack must be inventoried individually; the license is not assumed from the pack name alone.

Primary indexes:
- https://static.makehumancommunity.org/assets/assetpacks.html
- https://static.makehumancommunity.org/assets/assetpacks/index.html
- https://www.makehumancommunity.org/about/license.html

The MakeHuman project states core assets are CC0, while source code has separate AGPL/GPL licensing. Community-contributed packs may use CC0, CC-BY or other terms. Record the license for each asset/pack, not merely the website-level license.

## Third-party candidate sources

These are discovery sources for intake. They are not blanket permissions to mirror every linked file.

| Source | Candidate content | Intake rule |
|---|---|---|
| MakeHuman community contributed asset repositories / packs | User-created skins, clothes, hair, proxies, accessories and morph targets | Inspect each asset's author and exact pack license; many contributed assets are third-party and terms can vary. |
| Open Source Avatars registry (ToxSam) | VRM avatar collections with per-collection metadata and license | Import registry metadata; inspect each collection's exact license and hosting terms. Include only assets whose license allows redistribution or whose author grants permission. |
| 100Avatars / PolygonalMind releases | Complete CC0 VRM/FBX avatar models and textures | Candidate standalone avatars; validate per-release files, hashes, topology, rig and texture paths. |
| VRM sample collections (including madjin/vrm-samples) | VRoid/VRM sample models | Per-model use conditions apply. Do not treat the repository as a single blanket license; inspect linked Pixiv/VRoid conditions. |
| Independent GitHub avatar generators and asset projects | Source models, skin sets and generated avatar packs | Inspect code license separately from asset license. A permissive code license does not grant rights to bundled third-party art. |

Candidate discovery URLs:
- https://github.com/ToxSam/open-source-avatars
- https://github.com/PolygonalMind/100Avatars
- https://github.com/madjin/vrm-samples
- https://github.com/ffunch/vrm-avatar-maker

## Required per-asset legal record

Every third-party item must have:
- Original asset name, author/creator, source project and exact source URL.
- Exact asset license (SPDX identifier where available), license text/version and any separate creator terms.
- Whether redistribution, modification, mirroring, bundling and derivative works are permitted.
- Attribution text and placement requirements, if any.
- Share-alike obligations and notices required for modified derivatives.
- Source revision/release, download URL, retrieval date and SHA-256.
- Whether the source permits commercial use (record this even if current deployment is non-commercial).
- A legal review status: `approved`, `approved-with-obligations`, `permission-required`, `import-only`, or `rejected`.

Never assume "free", "open source", "GitHub public", "VRM", or "non-commercial project" means redistribution is allowed. If a source requires user-specific account access, click-through terms, or individual permission, do not mirror it without satisfying those terms.

## Required technical record

For each model or material package, inventory:
- File list, total bytes, archive hash and extracted-file hashes.
- Format/version (OBJ, FBX, glTF/GLB, VRM 0.x/1.0, MHMAT, image formats).
- Mesh topology/vertex count/order hash, UV set count/profile, material slots and rig/bone map.
- Texture channels, resolution, color space, alpha mode and relative file references.
- Animation, expression/blendshape and spring-bone support where applicable.
- Preview image and provenance of that preview.
- Runtime loader test, missing-reference test, visual inspection and validation status.

## Catalogue and UI requirements

The library must provide source filters:
- Official MakeHuman / MPFB
- MakeHuman community contributors
- Independent third-party projects
- User imports

And asset-kind filters:
- Canonical body models and morph presets
- Complete realistic skins
- Anime/stylized skins on the canonical UV
- Hair, eyes, brows, lashes and accessories
- Clothing and footwear
- Standalone VRM/GLB avatars
- Expressions, poses and animations

Each card must show its compatibility class and license status. Users must be able to inspect source/author/license obligations before applying or downloading. The catalogue must not hide standalone avatars among canonical skins.

## Distribution policy

- Bundle approved CC0 assets and other assets whose license explicitly permits redistribution.
- Bundle CC-BY assets only when attribution is displayed and retained in the distributed package.
- Bundle share-alike assets only after reviewing the obligations for the asset and any modifications.
- For no-redistribution or permission-required assets, keep metadata/link only or import-only support; do not copy model/texture binaries to MakeSkin hosting.
- Pin every source revision and file hash. Avoid live, unversioned URLs in production.
- Large asset payloads live on a versioned static asset origin/CDN; the GitHub Pages app shell loads catalog metadata first and downloads selected assets on demand.

## Completion criteria

The expanded library is complete only when:
1. Official asset packs and discovered third-party repositories have been enumerated and deduplicated.
2. Every candidate has an explicit legal disposition.
3. Every approved redistributable file is mirrored, hash-verified and represented in the catalogue.
4. Canonical-compatible items have passed canonical mesh/UV/rig tests.
5. Standalone avatars pass their own format/rig/runtime tests and are visibly labeled as standalone.
6. The deployed app can browse, preview, select and load the approved collection without requiring local source files.
7. The UI reports excluded or import-only assets honestly; it never claims the entire internet has been bundled.
