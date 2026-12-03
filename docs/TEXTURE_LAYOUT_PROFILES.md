# Texture Layout Profiles

## Product requirement

MakeSkin Studio supports both one-atlas and split head/body skin layouts. These are first-class alternatives, not separate application editions. A project selects the layout that matches its avatar mesh, UV sets and material assignments.

## Layout modes

### Single Atlas

- One texture image and one UV set cover the complete avatar skin surface.
- Typical semantic regions may include head, neck, torso, arms, hands, legs and feet, but the actual regions are defined by the imported mesh/material profile.
- The editor presents one atlas canvas and one export target.
- This mode preserves compatibility with existing whole-body skin textures and assets.

### Split Head + Body

- Head uses its own texture image and UV set.
- Body uses a separate texture image and UV set. The body set may include the neck; the profile must explicitly define the seam/ownership rule.
- The editor exposes Head and Body as independently selectable editing targets, each with its own base texture, layers, UV guide, resolution and export.
- A project may use different resolutions for the two maps. For example, Head 2048x2048 and Body 2048x2048. These are independent pixel budgets, not one 2048-wide atlas divided in half.
- The 3D preview must bind each image to the correct material slot/UV set. Never assume material names or slot order without profile metadata.

## Shared editor behavior

- Photo layers, masks, transforms, opacity and fusion operate within the currently selected texture target.
- UV guide visibility and source are stored per target. A head guide must never be overlaid on the body map.
- Each target exports independently. A combined project export may package both images and the profile/manifest that maps them to materials.
- The UI must make the active target unmistakable (Single Atlas, Head, or Body) to prevent editing the wrong map.
- Keep source images non-destructive. Changing one target must not resample or overwrite the other target.

## Profile and data model

Introduce a TextureLayoutProfile concept with:
- layout mode: SingleAtlas or SplitHeadBody;
- texture targets: stable IDs such as atlas, head, body;
- per-target image dimensions and UV set identifier;
- per-target material-slot binding;
- optional semantic region labels and seam metadata;
- source mesh/profile identity and provenance.

Do not infer a split layout merely from image filenames. Prefer explicit profile metadata or validated mesh material/UV assignments. If a model has multiple materials but shares one UV atlas, it remains Single Atlas unless the profile says otherwise.

## Resolution guidance

Resolution is selected independently for each target and is not hard-coded to a single maximum. Keep 1024 and 2048 as practical defaults; allow 4096 only where the user's hardware and asset requirements justify the memory cost. A split layout increases total available texel budget, but does not automatically guarantee better visual quality: UV island area allocation and texel density still matter.

## Migration and compatibility

- Existing projects with one base texture open as SingleAtlas.
- Existing single-atlas exports remain unchanged.
- Split exports include both image files plus a machine-readable layout manifest; do not silently flatten them into one image.
- Importing an unsupported or ambiguous material/UV arrangement must produce a clear warning and retain the original assets.

## Implementation sequence

1. Define profile and target data structures; add unit tests for layout validation and legacy Single Atlas migration.
2. Refactor UV editor state so base image, photo layers, UV guide and composite belong to a selected target.
3. Add target selector UI: Atlas / Head / Body depending on profile.
4. Add per-target resolution controls and independent export. The UI now has an Export Width control persisted separately for Atlas, Head and Body; export derives height from the source aspect ratio to avoid UV distortion.
5. Connect actual mesh material slots and UV sets to 3D preview.
6. Validate with real MakeHuman assets and at least one imported split-layout avatar before claiming compatibility.

## OBJ material slot discovery

The OBJ preview loader now retains each `usemtl` group as a named material draw range and exposes the discovered slot names to the application layer. The renderer issues separate draw calls per group, preserving slot boundaries. This is groundwork only: all groups still share the current preview texture, and separate UV sets/material texture bindings are not implemented. OBJ's single `vt` stream is not sufficient to infer multiple UV sets; profile metadata or a format that explicitly carries those sets is required.

## UI implementation status

The desktop UI now exposes a layout selector (Single Atlas / Head + Body) and a target selector (Atlas / Head / Body). It maintains three independent UVEditor instances so each target retains its own loaded base image, photo layers, UV guide visibility and composite while switching. The active target selection is persisted in QSettings. The 3D preview can now bind each target image to an explicitly selected OBJ `usemtl` group and renders each group with its own texture. It does not infer head/body semantics: the user must choose the matching material group for each target. The OBJ must contain distinct material groups for Head and Body; a mesh with only one material group cannot display two independent maps. OBJ stores face UV references in one `vt` pool rather than named UV channels, so this stage relies on the UV coordinates referenced by each group's faces and does not implement named multi-UV-set selection. Each editor still requires the user to load its own matching base texture and UV guide.

## Resolution and export UI status

Each active target now has its own persisted export-width setting (16–8192 px). Export uses that width and derives height from the active composite's aspect ratio, preserving UV proportions. Default width is the loaded texture width when available, otherwise 2048 px. This is output scaling; it does not resample or overwrite the editable source texture. Separate target files can be exported by switching Atlas/Head/Body and using the existing Export Skin Texture command. A combined project manifest/export package is not implemented yet.

## Current status

The current application has three independent editing targets, per-target PNG export widths, and explicit Head/Body-to-OBJ-material-group texture binding in the 3D preview. A combined project manifest/export package and automatic semantic head/body detection are not implemented. Material binding is explicit and based on the OBJ `usemtl` group names selected by the user. OBJ UV guide generation reads UV coordinates but does not identify semantic head/body regions.