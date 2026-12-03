# Avatar Preview and Resource Library

## Default full avatar preview

The Windows distribution must contain `assets/makehuman/models/makehuman_base_reference.obj`.
The build-time asset staging script downloads this official MakeHuman Community CC0 mesh and verifies:
- the OBJ declares `basemesh hm08`;
- it contains exactly 19,158 source position vertices;
- its SHA-256 is recorded in `download-manifest.json`.

The application loads this full base mesh automatically when the main window opens. The hm08 OBJ also contains helper geometry groups (hair, skirt, tights, eyes, eyelashes, teeth, tongue, and genital helpers) in the same file. The 3D preview filters by the OBJ `g` group: show the `body` group, keep teeth and tongue as standard components, and hide optional helpers unless enabled in the startup profile. This prevents hair, skirt/tights, and genital helpers from appearing in the default avatar. Keep the UI status message explicit if the file is missing or fails to load. Do not silently substitute an arbitrary proxy OBJ as the default avatar.

This reference mesh is used for the initial 3D preview. Proxy fitting, rig deformation and complete compatibility certification remain separate capabilities and must not be implied by simply loading the OBJ.

## Resource library hierarchy

The right-side inventory is organized as:

1. Source group (official MakeHuman packs, bundled morph targets, base avatar models, other resources)
2. Individual asset pack
3. Detailed resource category
4. Individual files

Categories distinguish avatar base meshes from proxy/component meshes, and separate skin, eye, hair, eyebrow, eyelash, teeth and clothing resources where path metadata permits. Morph targets are separated into facial, body and muscle groups. Search filters recursively through the hierarchy and leaves matching parent nodes expanded.

Double-click activation is supported only for asset types that the application can actually load. An indexed proxy or clothing definition is not yet a promise that proxy fitting or garment fitting is implemented.

## Validation requirements

- CI verifies the default hm08 mesh header and vertex count before packaging.
- CI confirms the mesh exists in the staged distribution.
- Add a GUI smoke test or Windows screenshot review confirming that the head and body are both visible at startup.
- Verify the inventory hierarchy against the generated asset manifest, including category counts and search behavior.

## Bundled startup workspace and resource activation

- On startup, the application generates a transparent UV overlay from the bundled hm08 base OBJ. The overlay is a separate display-only layer; it is not merged into the exported skin texture.
- The initial one-piece atlas skin is selected deterministically from the first existing entry in the active gender's bundled official CC0 skin catalog. If no valid catalog entry exists, the application reports the missing default instead of silently loading an unrelated image.
- The inventory exposes active checkboxes for skin materials, skin textures, and full model OBJ files, which currently have defined activation and reset behavior. Double-click toggles the checkbox. Unchecking a skin restores the bundled default skin; unchecking a model restores the bundled full-body avatar.
- Other resource types remain browsable and can use their existing activation actions, but are not given visibility checkboxes until they have a safe unload/restore implementation.

## Two-part conversion status

The current UI has independent Head and Body texture editors and can bind their composites to distinct imported material slots. The TwoPartSkinRemapper core exists, but a topology-derived triangle map and a real head/body mesh partition are not yet connected to the user workflow. Therefore, selecting Head + Body is currently a two-target preview mode, not a completed automatic conversion of the original one-piece avatar. Do not describe it as a converted two-part model until both the geometry split and texture remap are implemented and validated together.

## Acceptance checks

- Start with the official CC0 assets installed: full avatar visible, one-piece skin loaded, and transparent UV overlay visible.
- Toggle the UV overlay off and on; verify the exported composite never contains guide pixels.
- Check a skin in the inventory, then uncheck it and confirm the bundled default skin returns.
- Check a full model, then uncheck it and confirm the bundled full avatar returns.
- Confirm Head and Body editors remain independent and material preview uses distinct slots. Automatic conversion still requires a real UV-region map and geometry split.


## Mandatory gender selection at startup

The application no longer opens directly into an uninitialized editor. A modal startup chooser requires Female or Male selection before continuing. The selection loads, in order:

1. The bundled full hm08 base OBJ (shared topology source).
2. The corresponding official MakeHuman CC0 macrodetails target, applied at full weight to establish the selected body shape.
3. A matching one-piece skin from the female or male CC0 skin pack.
4. Material-slot discovery and preview refresh, with the built-in transparent UV guide already generated from the same hm08 base mesh.

The selected gender is also synchronized to the existing muscle preset gender selector. The Avatar menu can reopen the chooser to switch the active base. Unchecking an inventory skin restores the default skin for the active gender; unchecking an inventory model restores the active gender model.

The bundled sex-shape targets currently use MakeHuman's official `caucasian-female-young` and `caucasian-male-young` CC0 macrodetails targets because those are the verified non-empty sparse targets currently wired to the hm08 preview. The common hm08 OBJ is not itself a separate male/female mesh; the target morph is what makes the preview gender-specific. Additional ethnicity/age combinations are future preset coverage, not implied by this first selector.

## Gender startup acceptance

- On launch, the editor must be gated by the Male/Female chooser; no blank editing workspace is exposed before a choice.
- Female selection must load hm08 + female target + female CC0 skin; Male selection must load hm08 + male target + male CC0 skin.
- Confirm both morph targets pass hm08 vertex-index validation and visibly deform the preview.
- Switching gender from the Avatar menu must replace the body shape and skin without retaining the previous gender morph.
- If a required model, target, or skin asset is absent, show an explicit error instead of displaying an empty or mismatched avatar.


## Startup avatar component policy (2026-12-03, revised)

The startup profile separates required final-avatar components from optional appearance/anatomy add-ons:

- **Required for a complete avatar:** teeth and tongue. They remain part of the product's required component set, but their separate proxy meshes are not yet assembled into the 3D preview.
- **Optional:** eyes, hair, eyebrows, eyelashes, clothing (including skirt and tights), accessories, and **all genital anatomy**. Genital components are never mandatory and default to off.
- The first launch after this policy revision ignores legacy saved optional selections and starts with optional components disabled. The profile version is then saved; later user selections persist normally.
- Optional selections, including all genital types, are stored in the avatar profile. They do not falsely expose helper geometry as if it were a finished component.

**hm08 preview behavior:** the official hm08 OBJ contains the visible `body` group plus `helper-*` and `joint-*` groups. The helper groups (including hair, skirt/tights, eyes, teeth, tongue, and genital helpers) are fitting/deformation guides, not the finished visible accessory/anatomy meshes. Preview3D therefore renders **only the `body` group** for the hm08 base mesh. All helper and joint groups are hidden unconditionally. Other non-hm08 OBJ imports retain their normal all-groups-visible behavior.

**Implementation boundary:** separate MakeHuman proxy assets still require proxy fitting, material binding, and multi-part rendering. This milestone cleans the base avatar preview and records optional component selections; it does not claim that independent clothing, eye, hair, teeth, tongue, or genital proxy meshes are already fitted or assembled.


## Anatomy asset discovery milestone (2026-12-03)

The asset staging/catalog path now indexes both MakeHuman `.proxy` and legacy `.mhclo` definitions. Previously the generated proxy catalog only enumerated `.proxy`, which could omit legacy component definitions.

The resource library now gives filename/path-matched component definitions dedicated categories:
- Standard anatomy: teeth and tongue components.
- Optional anatomy: all genital components and their meshes, materials, and textures.
- Other optional components: eyes, hair, eyebrows, and eyelashes.
- Clothing remains a separate optional category.

This is a discovery/classification improvement, not a claim of automatic assembly. Category assignment is a heuristic based on asset path/name, and each definition still requires parsing and verification of its referenced OBJ, material, basemesh, and fitting data. The current Preview3D remains a single-mesh renderer; it cannot yet render the body plus several fitted proxy meshes as one assembled avatar.

**Next assembly gates:**
1. Build a verified component manifest from the generated proxy catalog, not filename guesses alone.
2. Resolve each proxy's referenced OBJ and MHMAT and confirm the files exist.
3. Verify basemesh identity/topology and fitting data; reject incompatible assets.
4. Implement MakeHuman proxy fitting against the selected base mesh.
5. Add a multi-part preview renderer that shares one avatar transform/scale and supports per-part materials.
6. Require the standard anatomy component set before marking an avatar complete or allowing final avatar export.

The startup dialog's locked teeth/tongue checkboxes express the product requirement. Every genital component is optional and starts unchecked. Until steps 1–5 are implemented and validated, the profile must not be interpreted as proof that separate proxy assets are already fitted or rendered.


## MakeHuman proxy fitting core (2026-12-03)

The native proxy document reader now parses MakeHuman exact/weighted vertex mappings,
axis scale references, and `delete_verts` metadata. A CPU-side fitting function
evaluates proxy positions against the current basemesh coordinates and validates
source vertex counts and indices before returning results.

This is a geometry-core milestone only. The fitted coordinates are not yet wired
into Preview3D, multi-part rendering, proxy material binding, or body-face masking.
Shear-based proxy transforms are explicitly rejected until implemented. See
`docs/research/MAKEHUMAN_PROXY_FITTING_ENGINE.md` for the format contract,
equations, tests, and integration gates.


## Workspace UI layout (2026-12-03)

The main editor is reorganized into a three-zone workspace:

- **Center:** the primary split view, with the 2D UV/texture editor on the left and the 3D avatar preview on the right. The center receives the available space and remains the main work surface.
- **Left dock — Tools and Properties:** tabbed pages for Avatar profile, Body Shape controls, UV Layers, Photo Layer transforms/masks, and Fusion settings. Controls that previously occupied several permanent rows below the preview are moved into contextual tabs so the 2D/3D work area stays tall.
- **Right dock — Asset Library:** hierarchical source → pack → category → resource tree, with a separate readable Type column and recursive search. The dock can be hidden or restored from the Window menu.
- **Top quick actions:** Open Skin, Add Photo, Export Texture, and Avatar Profile.
- **Window layout:** dock visibility, dock placement, and window geometry are saved in QSettings and restored on the next launch.

The UV editor toolbar retains texture layout, target selection, export resolution, and material-slot binding because these settings directly affect the active UV workspace. The UV guide controls and layer list are grouped in the UV Layers tab rather than permanently consuming canvas height.

This is a layout refactor only. It does not change avatar geometry, texture remapping, proxy fitting, or the implementation status of the Fusion panel. The Fusion panel remains a settings surface; its production fusion pipeline is not yet connected. The Body Shape tab currently exposes the existing muscle and regional controls, not a completed full set of face/body sliders.

## Proxy fitting integration status correction

The current Proxy fitting branch includes a `Preview3D::fitProxyComponent` CPU bridge: it evaluates the active morph state and returns fitted source positions for a referenced component OBJ after basemesh-label validation. This is not multi-part rendering. UVs, component normals, material binding, body masking, and OpenGL draw calls for assembled components remain future work.


## Resource-library active-state synchronization (2026-12-03)

The library's checkboxes represent runtime activation for the currently supported types (skin material, skin texture, and base OBJ), not a saved preference or a claim that every indexed asset is loadable.

- A checkbox is marked active only after the corresponding load operation succeeds. Failed material/image/OBJ loads immediately revert the attempted check.
- Only one active skin entry and one active model entry are shown at a time. Activating another supported entry clears the previous check in that resource family.
- Unchecking the currently active skin switches to Single Atlas mode and restores the selected gender's bundled default skin. Unchecking the currently active model restores the selected gender's hm08 base avatar and gender morph while preserving the currently selected skin.
- Unchecking an inactive catalog entry does not disturb the resource currently displayed.
- Startup default skin/model activation is reflected in the inventory when the corresponding bundled file is indexed.
- Rescanning the asset catalog preserves the active skin/model indicators when those files are still present.

This synchronization does not add proxy assembly or make unsupported asset types checkable. Proxy, clothing, morph, and anatomy resources remain browseable until their complete load/unload behavior exists.

### Acceptance checks

1. Start the app and confirm the bundled default skin and hm08 base mesh are checked when present in the indexed catalog.
2. Activate a different skin; confirm it becomes the only checked skin entry.
3. Uncheck it; confirm the gender-matched bundled default skin is restored and its catalog entry is checked.
4. Activate a different base OBJ; confirm it becomes the only checked model entry.
5. Uncheck it; confirm the gender-matched hm08 avatar is restored, its catalog entry is checked, and the previously selected skin remains applied.
6. Attempt an invalid material, image, or OBJ; confirm its checkbox returns to unchecked and the previously active resource remains selected.
7. Uncheck a non-active catalog entry; confirm the visible avatar/skin does not change.
8. Load a one-piece skin while Head + Body mode is active; confirm the editor switches to Single Atlas before applying that texture.
9. Rescan the library while a non-default skin and model are active; confirm both active checks remain accurate.


## Clean hm08 body-only default preview and optional component profile (2026-12-03)

The hm08 base OBJ is not a body-only file: it contains multiple OBJ groups. The 3D renderer filters the full hm08 mesh by its declared `g` groups rather than drawing every helper group as part of the body. The default preview displays only the visible body group. Every helper and joint group is hidden because those groups are fitting/rigging guides, not finished visible components. Teeth/tongue remain required product components but their separate meshes are not yet assembled. All genital anatomy remains optional and unchecked by default. Other non-hm08 OBJ imports are unchanged.

Acceptance checks:
1. On a fresh profile, launch either gender and confirm the default preview has no hair, skirt/tights, or genital helpers.
2. Confirm all hm08 helper groups (including teeth/tongue/genital guides) and joint groups remain hidden; separate required teeth/tongue meshes are a later assembly milestone.
3. Enable Hair, Clothing, or Genital anatomy in the startup profile and confirm the selection is saved without exposing hm08 helper geometry as a finished mesh.
4. Confirm all genital options are unchecked by default and can be enabled independently of gender selection.
5. Confirm imported non-hm08 OBJ files still display all their declared groups.
