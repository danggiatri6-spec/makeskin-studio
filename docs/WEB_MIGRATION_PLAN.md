# MakeSkin Studio Web Migration

## Decision

Build a browser application inside the existing repository at `web/`. Keep the Qt 6 / C++ desktop application intact. The first web milestone is a local-first inspection workspace; it is not a rewrite of the native processing engine and does not claim feature parity.

## Existing baseline

The current product is a C++17 / Qt 6 desktop application. Existing capabilities include an OpenGL OBJ preview, UV/photo-layer editing, texture compositing, MHMAT/MTL parsing, MakeHuman proxy inspection, and sparse TARGET deformation. Existing native tests remain authoritative for the desktop implementation. The Web client must not silently replace or weaken those paths.

## Target architecture

- **Web UI:** React + TypeScript + Vite.
- **3D viewport:** Three.js, initially WebGL 2-compatible rendering.
- **Mesh and UV inspection:** browser-side OBJ parsing and read-only geometry inspection.
- **Image editing:** Canvas 2D for first-pass compositing; move expensive image and mesh work to Web Workers.
- **Shared core:** extract stable, UI-independent C++ algorithms behind narrow interfaces; compile suitable deterministic modules to WebAssembly only after parity tests exist. Do not port Qt widgets to WASM.
- **Service layer:** optional Python/FastAPI services for account projects, asset catalogues and expensive AI jobs. Core UV editing and preview should not require a server.
- **Persistence:** local project files first; cloud persistence and accounts are a later milestone.

## Web milestones

### W0 — Web workspace foundation (current)
- Add isolated `web/` Vite/React/TypeScript application.
- Add Three.js OBJ viewport and UV coordinate wireframe preview.
- Add local OBJ and texture import.
- Add geometry counters and an explicit read-only mesh preparation status.
- Preserve the native desktop project and build system.

### W1 — Canonical base mesh and outer-shell audit
- [x] Add a non-destructive OBJ parser preserving original position/UV/normal indices, face-corner UV references, object/group/material/smoothing metadata, and negative indices.
- [x] Add diagnostics for connected components, duplicate/coincident triangles, degenerate triangles, and missing UV corners.
- [x] Add transparent evidence scoring for near-surface component pairs; scores prioritize human review and never authorize deletion.
- [x] Surface component and warning reports in the browser workspace.
- [x] Export a JSON audit report containing source SHA-256, component diagnostics, warnings and explicit non-destructive safety flags.
- [x] Add unit tests for parser/index behavior and non-destructive safety invariants.
- [ ] Run diagnostics against the actual staged official MakeHuman base/proxy OBJ assets and save reports with source hashes.
- [ ] Validate review-score calibration against known MakeHuman shell and intentional-anatomy fixtures; current score is a triage heuristic only.
- [ ] Calibrate near-surface tolerance and candidate thresholds against the actual MakeHuman source mesh and known intentional separate anatomy; candidate detection must not trigger deletion.
- [ ] Specify the accepted MakeHuman base mesh identity, source version and license.
- Parse OBJ positions, UVs, normals, faces, groups, object names, material assignments and smoothing groups without discarding source metadata.
- Build connected-component, duplicate-face, coincident-surface and spatial-overlap diagnostics.
- Distinguish the actual human body surface from auxiliary outer shells using explicit source metadata where available and geometric evidence where necessary.
- Produce a review report and candidate face mask before deletion. The current browser report assigns a transparent 0–100 evidence score to near-surface component pairs; the score is a manual-review priority only, not a probability that a component is a shell.
- Never infer that every disconnected component is disposable; eyes, mouth cavity, lashes, teeth or other intentional anatomy may be separate.
- Keep original vertex indices and provide a deterministic old-to-new vertex map. Preserve UV seam duplicates and per-corner UV assignments.
- Require visual review and topology/UV regression tests before enabling destructive export.

### W2 — UV and skin editor
- Independent texture targets for single atlas and split Head/Body layouts.
- Non-destructive image layers, transforms, masks, feathering and compositing.
- UV overlay remains a separate guide layer and is never baked into exported skin.
- Explicit material-slot-to-texture-target mapping; do not infer by filename or material order.

### W3 — MakeHuman compatibility
- Port/bridge MHMAT, MTL and proxy metadata parsing.
- TARGET deformation with verified base-mesh topology and vertex-order identity.
- Preserve the existing native test fixtures and compare C++ vs Web/WASM outputs.
- Add a versioned interchange format for avatar project state.

### W4 — Avatar authoring and export
- Face/body morph controls, material previews and clothing/rig workflows.
- VRM/GLB export only after topology, rig and material mapping validation.
- Separate realistic and anime appearance profiles on a shared, explicitly versioned canonical mesh standard.

### W5 — Optional cloud services
- Asset catalogue, user projects and authentication.
- Server-side AI texture transformation as an opt-in job.
- Upload only the assets needed for the requested operation; local preview/editing remains available.

### W6 — Built-in Avatar & Skin Library (new requirement)
- [ ] Build a built-in library of all legally redistributable avatar models, complete skin packages and appearance presets.
- [ ] Use one canonical cleaned body mesh, UV profile and rig for realistic and anime appearance modes.
- [ ] Integrate official MakeHuman CC0 system assets and female/male skin packs; preserve MHMAT/proxy relative paths.
- [ ] Validate every bundled skin against the canonical mesh, UV orientation, seam continuity and material mapping.
- [ ] Add typed asset manifests, licence/provenance display, search/filter and on-demand loading.
- [ ] Add a versioned static asset origin for large model/texture files; keep GitHub Pages focused on the app shell and compact catalogue.
- [ ] Create anime skin variants constrained to the same canonical UV layout; store them as derived assets with provenance.
- Detailed scope and acceptance criteria: [Built-in Avatar & Skin Library](BUILTIN_AVATAR_SKIN_LIBRARY.md).

## Canonical mesh safety contract

The MakeHuman `base.obj` outer-shell removal requirement is a first-class mesh-normalization task. “Outer shell” must be defined by evidence, not by visual intuition alone. The pipeline must classify faces as body surface, auxiliary shell, intentional separate anatomy, or unresolved. Only positively classified auxiliary faces may be removed automatically. Unresolved faces must be retained and reported.

The cleaner must:
1. Preserve the original file and emit a separate normalized output.
2. Keep a source hash, parser version, source mesh identity and cleanup report.
3. Preserve UV coordinates and face-corner UV references for retained faces.
4. Generate a deterministic vertex remap and source-face remap.
5. Detect and report non-manifold edges, boundary edges, duplicate/coincident faces, zero-area triangles and disconnected components.
6. Validate normals, winding, bounds, UV coverage and material/group assignments.
7. Refuse TARGET application unless source topology identity and vertex order are proven or an explicit remap is available.
8. Include fixtures for known shells, intentional disconnected anatomy, UV seams and ambiguous overlaps.

No automatic shell deletion is enabled in W0. The current web inspector is read-only.

## Repository layout

```
web/
  index.html
  package.json
  vite.config.ts
  tsconfig.json
  src/
    main.tsx
    App.tsx
    AvatarViewport.tsx
    styles.css
docs/
  WEB_MIGRATION_PLAN.md
  BUILTIN_AVATAR_SKIN_LIBRARY.md
```

## Development

```sh
cd web
npm install
npm run dev
npm run typecheck
npm run build
```

## Acceptance for W0

- Web app starts independently of Qt/CMake.
- A local OBJ can be imported and viewed with orbit/zoom controls.
- UV triangles are displayed when OBJ texture coordinates exist.
- A local skin image can be previewed on the mesh.
- Geometry counts are visible.
- No source asset is modified and no faces are removed.
- Existing desktop build and tests remain unchanged.

## GitHub Pages deployment

- The web app is published from the `feat/web-app-foundation` branch using `.github/workflows/deploy-web-pages.yml`.
- Deployment runs after pushes affecting `web/**` or the deployment workflow, and can also be started manually.
- Typecheck, Vitest and production build run before the Pages artifact is deployed.
- Vite uses `/makeskin-studio/` as the production base path on GitHub Actions and `/` for local development.
- Expected project URL: https://danggiatri6-spec.github.io/makeskin-studio/
- Repository Pages settings must permit GitHub Actions as the publishing source. The first deployment will verify that Pages is enabled and available.
