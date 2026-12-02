# Head / Body UV and Material Region Specification

Status: **v1 decision approved — one combined Head + Body atlas**. Avatar-specific UV details still require inspection of real mesh assets.

## 1. V1 decision

MakeSkin Studio v1 edits and exports one complete **Head + Body skin texture atlas**. It does not create separate Head and Body texture files.

The internal model may still define logical regions and masks such as `head`, `body`, `eyes`, `lips`, `hands` and `feet`. These regions are editing constraints and metadata over the same atlas; they are not separate texture outputs.

Future avatar profiles may add adapters for separate texture sets, but that is deferred and must not complicate the v1 workflow.

## 2. Why one combined atlas first

Advantages:
- One base skin image and one composite/export path.
- The 2D editor and 3D preview always consume the same final image.
- Fewer texture bindings and simpler project management.
- Easier first implementation of photo placement, masking, feathering and fusion.

Trade-offs:
- Face texel density competes with the rest of the body.
- A photo edit must be positioned correctly in the complete atlas.
- Atlas packing and UV seams become critical.
- A 1024 atlas may be insufficient for some high-detail face assets; 2048 remains optional.

The application must show these constraints rather than silently stretching or blurring facial features.

## 3. Internal region model

Logical regions are stored independently of mesh topology:

- `head`
- `body`
- optional `eyes`, `lips`, `mouth`, `hands`, `feet`, `nails`

Each region may reference:
- UV set name;
- material slot name or index;
- one or more masks in atlas coordinates;
- editable landmark sets;
- optional region-specific fusion settings.

All v1 regions resolve to the same physical combined atlas. Do not duplicate the atlas to create logical separation.

## 4. UV coordinate convention

The editor uses normalized UV coordinates with origin and image-row orientation explicitly defined by the avatar profile. Internally, transforms are stored in normalized UV space; pixel coordinates are derived from actual image dimensions.

Do not hardcode vertical flipping. Importers must detect or request the source convention and validate it using a labeled checker texture.

## 5. Photo-to-face constraints

The Head region is the first Photo-to-Skin target, but photo landmarks must map through the selected avatar's actual UV layout.

Required behavior:
- landmark positions are editable and stored separately from source pixels;
- left/right symmetry is optional and user-controllable;
- local deformation is bounded and must not drag unrelated cheek/background pixels into empty UV areas;
- eye, nose and mouth masks are independently inspectable;
- the photo layer can be hidden or reverted without changing the base skin;
- final compositing occurs on the complete combined atlas.

## 6. Neck and UV seam policy

Even with one atlas, UV islands can have visible discontinuities. The app must:
- inspect the mesh and UV islands rather than assume adjacency;
- provide a checker/diagnostic view;
- support seam-aware edge padding and color bleed where appropriate;
- avoid promising seamless output until tested on the actual mesh.

## 7. Resolution defaults

- 1024 x 1024: default lightweight editing and preview.
- 2048 x 2048: optional higher-detail output.
- 4096 and larger: not default; only add if a measured target-avatar requirement justifies it.

## 8. Required validation for every avatar profile

1. Load the actual mesh and inspect all UV sets.
2. Record material slots and assigned polygon ranges.
3. Confirm the combined atlas covers Head and Body.
4. Measure face UV texel area relative to body area.
5. Test UV orientation with a labeled checker texture.
6. Inspect neck, ears, eyelids, lips, fingers and toe seams.
7. Export a profile with stable model identifier and mesh hash.
8. Confirm that changing the 2D composite updates the exact same atlas on the 3D preview.

No avatar profile is considered verified until this checklist is executed on the actual model.
