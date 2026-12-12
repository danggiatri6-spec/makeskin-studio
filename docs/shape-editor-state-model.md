# Shape Editor State and Preset Contract

## Scope

This workstream adds reliable editing history and reusable shape presets to the existing MPFB2 hm08 Shape Editor. It does not introduce new morph targets or claim that a preset changes geometry until it is backed by validated target bindings.

## State model

A shape document is a snapshot with:

- `schema_version`: integer, currently 1.
- `base_mesh_id`: stable mesh identity (initially `mpfb2-hm08-v1`).
- `topology_fingerprint`: required fingerprint of the validated base mesh.
- `profile_id`: visual style profile active when the snapshot was created.
- `values`: map of stable semantic control IDs to normalized numeric values.
- `target_values`: optional map of concrete MPFB2 target IDs to numeric weights.

The editor must reject a document whose base mesh identity or topology fingerprint differs from the loaded mesh. Unknown semantic controls are retained as unavailable metadata only when explicitly marked; they must never be silently applied to another mesh family.

## Undo/redo

Use command-based history, not a copy of the entire rendered mesh:

1. Capture the control value before the first change in a gesture.
2. While dragging, update the live preview without adding one history entry per mouse event.
3. On gesture completion, commit one command containing control ID, before value and after value.
4. Ignore no-op commands using a small numeric epsilon.
5. Clear redo history after a new committed edit.
6. Bound history by both command count and memory.
7. Applying a preset is one compound command; undo restores the entire prior state.
8. Loading a saved document establishes a clean history checkpoint.

## Preset contract

Presets are data, not hard-coded UI logic. Each preset must declare:

- stable ID and display name;
- compatible base mesh IDs and topology fingerprint;
- source/author/license metadata;
- semantic values or concrete target weights;
- unavailable controls and migration notes.

A preset with no compatible mesh identity or no validated bindings is display-only and cannot be applied.

## Acceptance tests

- A drag gesture creates exactly one undo entry.
- Undo and redo restore exact numeric control values.
- Applying a preset is undone as one operation.
- A new edit after undo clears redo.
- A topology mismatch prevents preset application.
- Unknown controls do not crash or silently map to unrelated controls.
- Saving and reloading a document preserves all supported values.

## Current boundary

The existing semi-realistic profile bindings may be used only after resolving them to controls actually present in the loaded MPFB2 metadata. This contract does not invent target IDs or claim that face presets are already implemented.
