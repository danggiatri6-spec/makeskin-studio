# Multi-Source Resource Integration System

Date: 2026-12-03

## Product decision

The resource library is no longer MakeHuman-only. It is the unified resource entry point for MakeHuman, MakeHuman 2, MPFB2, MB-Lab, MakeSkin/MakeTarget resources, and user-imported assets. The application remains a standalone Qt/C++ application; Blender and MakeHuman are not runtime dependencies.

The first implementation step is a source-aware registry and compatibility model. It must not imply that assets from different projects can be combined merely because they share an extension or look similar.

## Source providers

Initial provider identifiers:

| Provider ID | Source | Integration policy |
|---|---|---|
| makehuman | MakeHuman Community | First native reference format and bundled CC0 asset source |
| makehuman2 | MakeHuman 2 | Separate adapter; verify actual format/topology before reuse |
| mpfb2 | MPFB2 | Reuse portable format knowledge and GPL-3.0 code only after license gate |
| mb_lab | MB-Lab | Separate adapter; topology/rig/UV are independent until proven |
| makeskin | MakeSkin / community skin tools | Material and skin authoring references |
| maketarget | MakeTarget | TARGET authoring/inspection reference; MPFB2 is its successor workflow |
| user_import | User-selected folders/files | Preserve origin and user-supplied license metadata |

Provider roots are independent. A provider may be present as source code, assets, or both; installing source code does not automatically import or redistribute its assets.

## Canonical asset record

Every discovered file is represented by a registry record with these fields (optional values may be absent):

- `id`: stable ID derived from provider ID + normalized relative path; do not use display name as identity.
- `providerId`, `providerName`, `sourceRepository`, `sourceRevision`.
- `assetType`: `avatar_mesh`, `head_mesh`, `skin_texture`, `material`, `morph_target`, `proxy`, `clothing`, `hair`, `eye`, `teeth`, `rig`, `pose`, `animation`, `other_texture`, `unknown`.
- `nativeFormat`, `filePath`, `relativePath`, `dependencies`.
- `licenseId`, `licenseUrl`, `author`, `attributionRequired`, `redistributionAllowed`, `licenseEvidencePath`.
- `meshProfileId`, `topologyHash`, `vertexCount`, `faceCount`.
- `uvProfileId`, `uvSetNames`, `textureDimensions`, `textureColorSpace`.
- `skeletonProfileId`, `boneNamesHash`, `weightProfileId`.
- `materialChannels` (Base Color, Normal, Roughness, AO, Metallic, Specular, Opacity, Displacement, Emission, Transmission, SSS).
- `compatibilityStatus`, `compatibilityReasons`, `lastInspectedAt`.

The registry stores paths and metadata; it does not rewrite or flatten original source directories. Derived/converted files are stored separately with a link to their source record and a conversion report.

## Compatibility states

- `unknown`: not inspected; never auto-apply.
- `candidate`: format parsed, but mesh/UV/rig match is not proven.
- `compatible`: required profile IDs and dependencies match.
- `verified`: passed visual and automated validation against a named target profile.
- `incompatible`: a concrete mismatch was detected.

A filename, extension, gender label, vertex count alone, or similar appearance is not sufficient to mark a morph target compatible. TARGET files require exact base mesh vertex identity/order. Clothing/proxy fitting data requires the correct base mesh mapping. Skin maps require the matching UV profile and material assignment. Skeleton compatibility requires explicit bone mapping and weight validation.

## Adapters

Adapters are isolated by source format/provider. Initial priority:

1. MakeHuman: OBJ, MHMAT, TARGET/TARGET.GZ, PROXY/MHCLO, image maps.
2. MPFB2: same interoperable formats plus asset metadata and gzip variants; do not import Blender UI/runtime code.
3. MakeHuman 2: inspect and implement only after confirming its actual file formats and asset provenance.
4. MB-Lab: import neutral mesh/material/rig metadata; morph conversion is a separate, explicit operation.
5. Generic interchange: OBJ/MTL and glTF 2.0/GLB first; FBX/DAE only after choosing and validating a parser.

Each adapter returns canonical records and diagnostics. It must not silently convert, retopologize, rescale, or rebind an asset during scanning.

## Resource library UI

The library should support:

- source/provider grouping and category grouping;
- search by name, provider, format, tag, license, compatibility state and profile;
- filters for asset type, gender where source metadata actually provides it, base mesh, UV profile, skeleton and license;
- file details, dependencies, attribution and compatibility warnings;
- add/remove resource folder, rescan and preserve per-user roots;
- preview/open only when a matching adapter exists; otherwise show metadata and an explicit unsupported-format message.

Initial roots are the bundled `assets/<provider-id>` directories plus user-added folders. Never write user data into the installation directory.

## Resource combination workflow

1. Select a target avatar/base mesh profile.
2. Show only compatible or verified resources by default; allow candidates with a warning.
3. Resolve dependencies (material maps, OBJ references, proxy fitting data, rig/weight files).
4. Preview the combination without modifying source assets.
5. Validate UV, topology, scale, skeleton and material channels.
6. Save a project manifest recording source asset IDs, versions, licenses and conversion steps.
7. Export a UVW-ready avatar package with provenance and a compatibility report.

## License and redistribution gate

Code and graphical assets have separate license scopes. MPFB2 source code is GPL-3.0 while its bundled assets are separately identified as CC0 by the upstream project; MakeHuman code/assets also have separate license files. MB-Lab, MakeHuman 2, community packs and user assets must be checked independently.

Before redistributing any asset, record the exact upstream license evidence. Unknown or missing license means local-only import and no bundling in the portable ZIP. Before committing MPFB2-derived code, follow `docs/research/MPFB2_PORTING_PLAN.md` including repository license, attribution, source-distribution and dependency checks.

## Non-goals for the first registry milestone

- No automatic topology conversion or retargeting.
- No promise that arbitrary skins can be applied to arbitrary meshes.
- No Blender runtime or embedded Python dependency.
- No automatic bundling of every downloaded resource.
- No silent overwriting or moving of original files.

## Acceptance criteria

- Multiple provider roots can be scanned into one library without losing origin information.
- Every record exposes format, source, license state and compatibility state.
- Unknown compatibility is visible and prevents automatic application.
- Existing MakeHuman actions continue to work.
- User-added resource roots persist across restarts.
- Automated tests cover provider detection, stable IDs, category mapping and compatibility gates.
- Windows CI builds and tests pass before the feature is called complete.


## Implementation status — registry foundation

The first registry model is implemented in `src/assets/AssetRecord.h/.cpp`:

- JSON round-trip for source, asset type, format, license evidence, mesh/UV/rig profiles, dependencies, material channels and compatibility diagnostics.
- Stable 24-character SHA-256 identity derived from normalized provider ID + relative path; path separator differences do not change identity.
- Compatibility evaluator distinguishes candidate, compatible and incompatible. Morph targets require an exact topology hash; missing evidence is not treated as a successful match.
- Redistribution gate blocks unknown licenses, missing permission, missing license evidence and missing required attribution.

Automated coverage is added as `AssetRecordTests` in CTest. This is a foundation, not yet the live scanner integration: existing library rows still use their initial scan-time classification until the next milestone connects scanner output to persisted registry records. The scanner now creates/updates these records during every rescan and persists them as `asset-registry.json` under `QStandardPaths::AppDataLocation` using `QSaveFile`; bundled and user-added roots are not modified. The library tooltip exposes the stable ID, recorded license and compatibility state. Existing license/profile evidence is retained across rescans. A compatible profile match is not equivalent to verified visual correctness; assets still require preview and validation before being marked verified.


## Native MakeHuman text-format parsers

The scanner now invokes the native C++ parsers instead of treating these files as extension-only entries:

### MHMAT
- Preserves ordered source lines, comments, blank lines, duplicate keys and unknown/vendor keys for round-trip editing.
- Provides typed RGB, scalar and boolean accessors, repeatable tags, material identity/license/author fields, and texture-reference enumeration.
- Resolves relative texture paths against the material file directory and records missing texture dependencies as diagnostics.
- Recognizes texture-map and color/roughness/metallic/opacity channel declarations without pretending to render every shader feature.

### MHCLO / PROXY
- Parses identity, description, author/license comments, base-mesh declaration, OBJ/material/vertex-weight references, tags, Z depth and scale references.
- Parses exact vertex mappings (one base vertex index) and weighted mappings (three base indices, three barycentric weights and XYZ offsets).
- Parses delete-vertex indices and inclusive ranges.
- Keeps fitting data as metadata; it does not yet deform or skin the referenced mesh.
- Requires an OBJ reference. Missing dependent files are surfaced in the resource record.

### TARGET / PTARGET
- Parses sparse vertex displacement rows, rejects malformed/non-finite values and duplicate vertex indices, records the optional base-mesh header and distinguishes proxy targets.
- Supports .target.gz and .ptarget.gz through zlib gzip decompression, with a 256 MiB decompressed-size limit.
- Converts MakeHuman's stored X/Z/negative-Y convention into the application's XYZ displacement convention.
- Does not calculate a topology hash from sparse deltas. A parsed target remains a candidate until matched against the exact base-mesh vertex order.

### Validation
Unit fixtures cover typed MHMAT values and texture paths, exact/weighted MHCLO mappings and delete ranges, plain and gzip TARGET/PTARGET files, malformed input and duplicate indices. A CI integration test walks the downloaded MakeHuman resource packs and requires the three parser families to parse actual upstream assets. Parser success is recorded separately from compatibility status; successful parsing never automatically marks an asset compatible or redistributable.

Format references used for implementation:
- MPFB2 MHCLO format: https://github.com/makehumancommunity/mpfb2/blob/master/docs/fileformats/mhclo.md
- MPFB2 TARGET/PTARGET format: https://github.com/makehumancommunity/mpfb2/blob/master/docs/fileformats/target.md
- MPFB2 MHMAT key catalog: https://github.com/makehumancommunity/mpfb2/blob/master/docs/entities/material/mhmat_keys.md
