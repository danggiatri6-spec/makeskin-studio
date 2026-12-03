# Avatar Preview and Resource Library

## Default full avatar preview

The Windows distribution must contain `assets/makehuman/models/makehuman_base_reference.obj`.
The build-time asset staging script downloads this official MakeHuman Community CC0 mesh and verifies:
- the OBJ declares `basemesh hm08`;
- it contains exactly 19,158 source position vertices;
- its SHA-256 is recorded in `download-manifest.json`.

The application loads this full base mesh automatically when the main window opens. It is a complete head-and-body reference mesh, not one of the headless clothing/body proxy component meshes. Keep the UI status message explicit if the file is missing or fails to load. Do not silently substitute an arbitrary proxy OBJ as the default avatar.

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
- The initial one-piece atlas skin is selected deterministically from the first existing entry in the bundled official CC0 female-skin catalog. If no valid catalog entry exists, the application reports the missing default instead of silently loading an unrelated image.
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
