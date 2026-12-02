# Native MHMAT C++ Implementation

Date: 2026-12-02

## Scope

The first native material-format implementation is a standalone C++17 module. It does not depend on Blender, MakeHuman, Python, or Qt.

## Implemented

- Parse line-oriented key/value records.
- Preserve blank lines, comments and malformed/future-format lines as trivia.
- Preserve unknown keys and their values.
- Case-insensitive key lookup and update.
- Add, update and remove fields.
- Serialize back to the MHMAT-style text representation.
- Load and save files using binary-safe stream handling.
- Resolve relative texture paths against the material file directory.

## Deliberate limitations

This is the first parser foundation, not a complete MHMAT conformance implementation.

- It does not yet validate known keys against MPFB2's complete key/type catalog.
- It does not yet parse values into typed color, numeric, boolean or enum structures.
- It does not yet implement a full quoted-string escape grammar.
- Duplicate keys are retained; lookup returns the last occurrence, while set updates the first matching entry. Duplicate-key normalization policy needs fixture-based validation.
- Texture path resolution is lexical; it does not verify file existence or rewrite paths during save.
- No real upstream material fixture has yet been used for compatibility testing.

## Tests

A small dependency-free C++ test executable covers case-insensitive lookup, multi-token values, unknown-field preservation, update/remove, comments and relative path resolution. It is registered with CTest when `BUILD_TESTING` is enabled.

## Next

1. Add real MHMAT fixtures from a compatible licensed source or user-provided assets.
2. Compare parser/writer output with MPFB2 behavior.
3. Add typed accessors and known-key validation.
4. Connect import/export actions to the desktop UI.
