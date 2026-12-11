# Built-in Avatar Model & Skin Library

Status: implementation specification for the Web edition

## Product requirement

MakeSkin Studio Web must ship with a discoverable built-in library of avatar base models, compatible avatar variants, complete skin materials and appearance presets. A new user must be able to select a bundled avatar and skin without manually finding or importing files.

"Built-in" means the assets are available from the published MakeSkin Studio deployment and can be loaded on demand. It does not mean downloading every large texture into browser memory at startup. The library UI must show local catalogue entries immediately and fetch only the selected model/material files.

The library is limited to assets that can legally be redistributed with the project. A free download is not automatically redistributable.

## Non-negotiable compatibility decisions

1. **One canonical body mesh standard.** Realistic and anime appearance modes use the same cleaned canonical body mesh, vertex order, UV layout and rig.
2. **No silent UV conversion.** Third-party VRM/GLB assets with a different UV layout are not treated as compatible skins. They must pass through an explicit, tested UV/mesh adapter or remain a separate import-only asset.
3. **No model-specific clothing fragmentation.** The built-in library must prefer skin/material variants for the canonical mesh over adding many incompatible body meshes.
4. **Head and Body may be separate texture regions.** This is a material/texture profile on the canonical mesh, not permission to change topology or UV coordinates.
5. **Preserve source provenance.** Every asset records its source, author, exact license, redistribution permission, source version/hash and any modifications.
6. **No unlicensed bundling.** Assets with unclear, non-commercial-only, attribution, share-alike or no-redistribution terms are held out until their obligations are reviewed and represented accurately. Never re-label them as CC0.
7. **Do not imply verification.** A skin is marked compatible only after its UV orientation, seams, material references and canonical-mesh mapping have been checked.

## Initial official resource set

The repository already has an official MakeHuman CC0 asset source catalogue and a downloader:

- MakeHuman System Assets (CC0-1.0): skins, proxy meshes, eyes, teeth, hair, eyebrows and eyelashes.
- Natural Female Skins / Skins 01 (CC0-1.0).
- Natural Male Skins / Skins 02 (CC0-1.0).
- Official MakeHuman hm08 morph targets already tracked in `assets/makehuman/morphs`, including global male/female muscularity endpoints and regional chest/back targets.

Source catalogue: `assets/makehuman/asset-catalog.json`.
Installer/catalog generator: `tools/Download-MakeHumanAssets.ps1`.
The source pack archive sizes listed in the catalogue are approximately 267 MB + 99 MB + 72 MB. These are source archive estimates, not a verified deployed bundle size.

The downloader currently installs packs locally and creates `download-manifest.json`, `skin-catalog.json` and `proxy-catalog.json`. It intentionally does not commit the large downloaded archives. The web deployment does not yet contain these binary packs. This specification does not claim that the online library is already populated.

## Library categories

### Avatar models

- Canonical MakeSkin body model: the cleaned, shell-audited standard mesh; one topology identity and one UV profile.
- Canonical head/body presentation profiles: separate texture/material regions while retaining the same standard mesh identity.
- Body shape presets: generated from verified MakeHuman TARGET morphs, not duplicated incompatible OBJ models.
- Proxy-derived accessories/parts: only expose after their source basemesh, OBJ references, material paths and fitting behavior are validated.
- Imported VRM/GLB avatars: user-import workflow first; only promote to built-in compatible models after topology, rig, UV and license validation.

### Skins and materials

- Complete MakeHuman female skin sets.
- Complete MakeHuman male skin sets.
- Any additional official CC0 skin/material sets discovered in the official source pack.
- Each skin is a complete material package, not just a thumbnail or diffuse image. Preserve MHMAT references and include all referenced image files.
- Track base color/diffuse, normal, roughness, AO, opacity and other maps when present. Missing channels are explicit; never fabricate them silently.
- Support 1024 and 2048 delivery variants where available or generated with documented resampling. Do not claim upscaling creates detail.

### Appearance styles

- Realistic: original compatible MakeHuman skin/materials.
- Anime: same canonical body mesh and UV profile, with a separately authored or generated anime base-color skin and style material preset. Anime textures must be UV-constrained and seam-checked. A realistic skin is not an anime skin merely because a UI label changes.
- A style preset may alter shader/material parameters but cannot swap the canonical mesh behind the user's back.

## Canonical asset manifest

Every model, skin or material package must have a versioned manifest with at least:

- `assetId`, `assetType`, `displayName`, `category`, `style`.
- `source.repository`, `source.url`, `source.version`, `source.sha256`.
- `license.spdxId`, `license.textPath`, `license.attribution`, `license.redistributionAllowed`.
- `mesh.topologyId`, `mesh.vertexCount`, `mesh.vertexOrderHash`, `mesh.uvProfileId`, `mesh.rigProfileId`.
- `files.model`, `files.material`, `files.textures[]`, `files.preview`.
- `validation.uvOrientation`, `validation.seamCheck`, `validation.materialReferences`, `validation.meshCompatibility`, `validation.status`.
- `delivery.path`, `delivery.bytes`, `delivery.sha256`.

Use stable IDs, never derive IDs from display names or mutable file paths. Preserve original pack directory structure because MHMAT and proxy files use relative references.

## Web experience

The workspace will add an **Asset Library** panel with:

- Tabs: Avatars, Skins, Anime, Realistic, My Imports.
- Filters: style, model profile, skin set, resolution and validation status.
- Search by asset name and tags.
- Cards with preview, name, style, license/source attribution and compatibility status.
- Select Avatar, Apply Skin and Reset to Base actions.
- A selected asset is loaded into the existing Three.js viewport; it must not replace the canonical mesh unless it is a model-selection action.
- Show a clear warning and disable Apply when UV/mesh compatibility is unverified.
- Load model/texture files lazily and cache them in the browser. Avoid downloading the complete library at startup.

## Distribution architecture

The source repository stores code, manifests, license texts and small previews. Large binary packs must not be committed directly to Git history.

The build/deployment pipeline will:
1. Fetch only approved, pinned source archives.
2. Verify the recorded SHA-256 before extraction.
3. Extract without flattening directories.
4. Run the catalogue generator and validate every referenced MHMAT/proxy/image path.
5. Produce a compact web delivery catalogue.
6. Publish the binary assets to a versioned static asset origin and publish the small web app through GitHub Pages.
7. Record asset version and hash in the deployment manifest so a deployment can be reproduced.

GitHub Pages should host the application shell and compact catalogue. Do not assume it is an appropriate origin for a multi-hundred-megabyte asset library. Select the static asset origin only after verifying storage limits, bandwidth, CORS and stable URLs. Until then, the web UI must not advertise source-only assets as bundled/ready.

## Implementation phases

### A1 — Inventory and legal gate
- [x] Register the official MakeHuman CC0 source packs.
- [x] Keep the official CC0 license source and attribution in the asset documentation.
- [ ] Download the packs in a controlled build environment and record actual hashes, extracted size and file counts.
- [ ] Audit every model/proxy/skin package and all nested referenced files.
- [ ] Identify complete skin packages and candidate avatar models; deduplicate identical assets.
- [ ] Exclude unclear-license and non-redistributable assets.

### A2 — Canonical compatibility
- [ ] Finish and freeze the clean canonical body mesh identity after outer-shell review.
- [ ] Record topology, vertex-order and UV profile hashes.
- [ ] Validate official MakeHuman skin and proxy assets against that exact mesh.
- [ ] Create visual regression fixtures for UV orientation, seams and material-slot mapping.

### A3 — Web asset loader and library UI
- [ ] Add typed manifest parsing and schema validation.
- [ ] Add the asset library panel and search/filter controls.
- [ ] Load selected model/skin into Three.js without mutating source assets.
- [ ] Support MHMAT diffuse/material references and all available texture channels.
- [ ] Add loading progress, errors, retry and cache behavior.

### A4 — Built-in distribution
- [ ] Select and configure the static asset origin.
- [ ] Add pinned download, checksum, extraction and deployment steps.
- [ ] Publish all approved model/skin packages with immutable version paths.
- [ ] Verify the deployed site can load every catalogue entry without local files.

### A5 — Anime library
- [ ] Create anime skin variants constrained to the canonical UV layout.
- [ ] Run seam/edge continuity checks and inspect 3D results.
- [ ] Store generated textures as derived assets with generation provenance.
- [ ] Keep realistic and anime styles on the same canonical mesh.

## Acceptance criteria

The requirement is complete only when:
- The deployed web app lists the full set of approved built-in avatar models and skins.
- Each listed asset has its files available from the deployed asset origin.
- A user can select a model, apply a complete skin and see it on the 3D avatar.
- Every skin's canonical-mesh/UV compatibility is validated or explicitly marked unavailable.
- License and source attribution are visible from the asset detail view.
- No external asset is silently fetched from an unpinned URL.
- Both realistic and anime styles use the same canonical mesh/UV/rig standard.
- The full library can be loaded on demand without forcing a multi-hundred-megabyte download at page startup.
