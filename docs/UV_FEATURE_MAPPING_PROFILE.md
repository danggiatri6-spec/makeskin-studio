# UV Feature Mapping Profile

## Purpose
Store independent photo-to-UV transforms for facial regions. A model-specific profile keeps each feature's source crop and UV destination anchor separate, so eye, nose, and mouth regions do not inherit one global face scale.

## Schema
Each profile is bound to an explicit model ID, UV set ID, and texture target (for example, the head target in a split head/body layout). A profile without these bindings is rejected. This prevents facial transforms calibrated for one UV layout from being silently reused on another.

Version 1 stores, per feature:
- normalized source-photo crop and normalized UV anchor rectangle
- independent horizontal and vertical scale
- normalized horizontal and vertical offset
- rotation metadata in degrees
- feather fraction
- linked-mirror or independent symmetry mode

The core validates normalized rectangles, finite values, transform bounds, unique feature IDs, and schema version. destinationRect() calculates the scaled destination around the anchor center and rejects any result outside the UV texture.

## Current scope and limitations
This is the data and geometry foundation, not yet a complete interactive editor. Rotation is persisted but not yet applied by the patch compositor. Linked-mirror is a symmetry policy marker; automatically deriving the opposite eye's mirrored source crop and destination is a later UI/compositor task. The current rectangle transform supports independent X/Y scaling and offsets. It does not deform facial landmarks within a patch.


## Desktop editor workflow

The main window now includes a **Per-Feature UV Mapping** panel. Select left eye, right eye, nose, or mouth; enter the source-photo crop and destination UV rectangle in normalized 0–1 coordinates; then adjust Scale X/Y, Offset X/Y, and feather. Applying the mapping draws a dashed destination outline in the 2D UV editor and stores the composed patch as the active UV composite. The 3D preview and skin export both use this composed image; applying another feature starts from the previous feature composite so patches accumulate. X/Y scaling is independent and aspect ratio is intentionally not preserved.

Profiles are saved as JSON and are bound to the SHA-256 content hash of the loaded OBJ, its default OBJ UV coordinate set, and the active texture target. This prevents two different meshes with the same filename from sharing a profile accidentally. A profile is rejected when these bindings do not match the current session. Load the matching avatar OBJ before applying or loading a profile.

## Important limitations

- Source-photo crops and destination UV regions can be drawn by dragging in the 2D editor, then fine-tuned numerically. Landmark snapping is not implemented yet.
- The selected photo layer's original image is used as the source. Drag selection is converted back through the layer transform to normalized source-image coordinates; the layer's visual transform is not baked into the sampled pixels.
- The symmetry option records whether an eye pair should be linked or independent. Automatic mirrored counterpart generation is not implemented yet; apply the opposite eye as a separate feature mapping.
- The active UV composite stores applied feature patches and subsequent feature applications build on that composite. Use **Clear Applied Patches** to discard the accumulated result and return to the editable base/photo-layer composite. Changes to a source photo layer do not retroactively alter patches already applied.
- The feature overlay is a visual UV boundary aid, not part of the exported texture. The composed feature pixels are included in the active UV composite and exported skin texture.
