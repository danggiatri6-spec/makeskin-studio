# Head / Body UV and Material Region Specification

Status: proposed design; final topology decision requires real candidate-avatar inspection.

## 1. Decision

MakeSkin Studio supports both logical Head/Body regions and a single-atlas layout. The editor must not require every avatar to use separate Head and Body meshes, textures or material slots.

The project format can store separate Head and Body texture sets when the avatar supports them. It can also store one shared atlas and define named regions/focus masks inside that atlas.

## 2. Why support both

### Separate Head and Body texture sets

Advantages:
- Allocate more texel density to the face without increasing the whole-body texture size.
- Edit facial photographs without rewriting the body texture.
- Keep head and body skin variants independently manageable.
- Easier to apply different material settings to face, lips, ears and body.

Risks:
- Visible seams at neck, ears and scalp if color/lighting is inconsistent.
- Requires the avatar to expose compatible UVs/material slots or an adapter.
- More files and material bindings to manage.

### Single atlas

Advantages:
- One texture can cover the whole surface.
- Simpler export for models that use one material and one UV atlas.
- No material-slot boundary is required for editing.

Risks:
- Face texel density competes with the rest of the body.
- Photo editing can be less isolated.
- Atlas packing and UV seams become critical.

## 3. Internal model

Use logical regions independent of mesh topology:

- `head`
- `body`
- optional `eyes`, `lips`, `mouth`, `hands`, `feet`, `nails`

Each region may reference:
- a UV set name;
- a material slot name or index;
- one or more texture maps;
- one or more named focus masks;
- a resolution policy.

A region may share the same physical texture image with another region. Do not duplicate an atlas merely to create logical separation.

## 4. UV coordinate convention

The editor uses normalized UV coordinates with origin and image-row orientation explicitly defined by the avatar profile. Internally, transforms are stored in normalized UV space; pixel coordinates are derived from the actual image dimensions.

Do not hardcode vertical flipping. Importers must detect or request the source convention and validate it using a known landmark/checker texture.

## 5. Photo-to-face constraints

The Head region is the first target for Photo-to-Skin, but photo landmarks must be mapped through the selected avatar's actual UV layout.

Required behavior:
- landmark positions are editable and stored separately from source pixels;
- left/right symmetry is optional and user-controllable, not silently imposed on asymmetric photos;
- local deformation is bounded and must not drag unrelated cheek/background pixels into empty UV areas;
- eye, nose and mouth masks are independently inspectable;
- the photo layer can be hidden or reverted without changing the base skin.

## 6. Neck seam policy

When Head and Body use separate maps:
- provide a neck transition preview;
- allow shared color sampling across the boundary;
- preserve a common base color profile;
- warn if the target model has disconnected UV islands or incompatible neck coverage.

The app must not promise seamless results without inspecting the actual UV layout and mesh.

## 7. Resolution defaults

- 1024 x 1024: default lightweight editing and preview.
- 2048 x 2048: recommended detailed face/head output.
- Independent Head/Body dimensions are allowed.
- Higher dimensions are opt-in and should be justified by UV texel density and target platform requirements.

## 8. Required validation before finalizing an avatar profile

For every candidate avatar:
1. Load the actual mesh and inspect all UV sets.
2. Record material slots and assigned polygon ranges.
3. Identify whether Head and Body share an atlas.
4. Measure face UV texel area relative to body area.
5. Test UV orientation with a labeled checker texture.
6. Inspect neck, ears, eyelids, lips, fingers and toe seams.
7. Export a profile with a stable model identifier and mesh hash.

No final Head/Body topology decision is approved until at least one target avatar is tested with this checklist.
