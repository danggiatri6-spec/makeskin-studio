# MakeSkin Studio

Standalone Windows 10/11 x64 skin texture editor built with C++17 and Qt 6.

## Product vision

A split workspace with a 2D UV editor on one side and a real-time 3D avatar preview on the other. Users can import a photograph as a non-destructive layer, position and transform it over a **single combined Head + Body UV atlas**, then blend it into the surrounding skin to reduce visible color and luminance differences while preserving facial detail.

## Current implementation

- Qt 6 desktop application and CMake build.
- Side-by-side 2D UV workspace and 3D preview integration point.
- Base UV texture loading and movable photo overlay.
- Native C++ MHMAT text document parser/writer baseline, preserving comments, entry order, repeated keys and unknown keys.
- File > Open MHMAT Material: inspect common material fields from a selected .mhmat file.
- CTest unit-test target for the MHMAT document parser.

**Not yet complete:** the preview panel is still a scaffold displaying the 2D composite, not a rendered 3D avatar. MHMAT import currently inspects metadata; it does not yet bind the referenced texture maps to a live material. Fusion remains a masked alpha-blend baseline, not production Lab or multiscale fusion. The Windows build and tests have not yet been run/verified.

## V1 skin layout

- One combined Head + Body atlas; separate Head and Body texture files are deferred.
- Logical region masks may be used for face fitting and localized editing.
- Default resolution target: 1024 x 1024; optional 2048 x 2048.
- Avatar-specific UV profiles are required; do not assume all human meshes share the same UV layout.

## Build requirements

- Windows 10/11 x64
- Visual Studio 2022 C++ workload
- CMake 3.24+
- Qt 6.5+ (Widgets and OpenGLWidgets)

Configure with the Qt installation path:

    cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

## Controls

- File > Open Base Texture: load the combined Head + Body UV skin image.
- File > Add Photo Layer: import a photograph as a movable overlay.
- File > Open MHMAT Material: parse and inspect a MakeHuman material file.
- Drag a photo layer to reposition it.
- Mouse wheel zooms the UV canvas.

## Upstream code reuse and licensing

The project may reuse/adapt MPFB2 implementation code under GPL-3.0. No MPFB2-derived source code has been copied into this repository yet. Before the first such source file is committed, the repository's top-level license and third-party notices will be updated for GPL compliance. Blender-bound code will be ported/reimplemented so Blender is not a runtime dependency.

Code licenses and asset licenses are reviewed separately. See `docs/research/MPFB2_PORTING_PLAN.md`.

## Design principles

1. Non-destructive editing; never overwrite source images.
2. UV image pixels are the editing coordinate space.
3. The 3D preview must eventually use the exact composite produced by the 2D editor.
4. Match low-frequency color and illumination while retaining high-frequency facial detail.
5. Keep mesh and UV profiles configurable.

See `docs/` for architecture, UV requirements, fusion design, material requirements and milestones.
