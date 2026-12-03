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
