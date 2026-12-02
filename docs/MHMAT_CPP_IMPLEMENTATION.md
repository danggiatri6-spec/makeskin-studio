# Native MHMAT C++ Implementation

Date: 2026-12-02

## Scope

The first native material-format implementation is a standalone C++17 module. It has no Blender, MakeHuman, Python, or Qt dependency.

## Implemented

- File > Open MHMAT Material parses the selected file and attempts to load its relative `diffuseTexture` image into the UV editor.
- File > Export Combined Skin + MHMAT writes the current composite PNG atlas and a minimal MHMAT sidecar with a relative `diffuseTexture` reference.

- Parse line-oriented key/value records.
- Preserve blank lines and full-line comments in their original order.
- Preserve unknown keys and multi-token values.
- Case-insensitive key lookup, add, update and remove.
- Retain repeated keys; lookup returns the last occurrence and update changes the last occurrence.
- Serialize entries back to MHMAT-style text.
- Load and save files using binary-safe streams.
- Resolve relative texture paths against the material file directory using normalized generic path separators.

## Parser behavior and limitations

This is a parser foundation, not complete MHMAT conformance.

- A non-comment, non-blank line without a key/value separator is rejected with a line-numbered error.
- A key with an empty value is rejected.
- It does not yet validate known keys against MPFB2's complete key/type catalog.
- It does not yet parse values into typed color, numeric, boolean or enum structures.
- It does not yet implement a quoted-string escape grammar or inline-comment grammar.
- Repeated keys are retained. Lookup returns the last value; set updates the last matching entry. Real-world fixtures may reveal format-specific duplicate semantics.
- Texture path resolution is lexical. It does not verify file existence, enforce project-root containment or rewrite paths during save.
- No real upstream MHMAT fixture has yet been used for compatibility testing.

## Tests

A dependency-free C++ test executable covers case-insensitive lookup, multi-token values, unknown-field preservation, ordered comment/blank-line round-trip, repeated-key update behavior, remove, relative texture path resolution and malformed-line diagnostics. It is registered with CTest when `BUILD_TESTING` is enabled.

## Next

1. Add real MHMAT fixtures from a compatible licensed source or user-provided assets.
2. Compare parser/writer behavior with MPFB2.
3. Add typed accessors and known-key validation from the upstream key catalog.
4. Extend the UI import/export path to support additional texture maps and typed material properties.
