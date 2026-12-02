# MakeSkin Studio

Standalone Windows 10/11 x64 skin texture editor built with C++17 and Qt 6.

## Product vision

A split workspace with a 2D UV editor on one side and a real-time 3D avatar preview on the other. Users can import a photograph as a non-destructive layer, position and transform it over a UV texture, then blend it into the surrounding skin to reduce visible color and luminance differences while preserving facial detail.

## Initial milestone

This starter establishes:
- Qt 6 desktop application and CMake build.
- Side-by-side 2D UV workspace and 3D preview integration point.
- Base UV texture loading.
- Movable photo overlay layers.
- Composite image delivery to the preview panel.
- Isolated skin-fusion API and documented algorithm plan.

Important: the current preview panel is a scaffold displaying the 2D composite. It is not yet a rendered 3D avatar. The current fusion API is a masked alpha-blend baseline, not production Lab or multiscale fusion. These limitations are explicit and tracked in the roadmap.

## Build requirements

- Windows 10/11 x64
- Visual Studio 2022 C++ workload
- CMake 3.24+
- Qt 6.5+ (Widgets and OpenGLWidgets)

Configure with the Qt installation path:

    cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
    cmake --build build --config Release

## Controls

- File > Open Base Texture: load the UV skin image.
- File > Add Photo Layer: import a photograph as a movable overlay.
- Drag a photo layer to reposition it.
- Mouse wheel zooms the UV canvas.

## Design principles

1. Non-destructive editing; never overwrite source images.
2. UV image pixels are the editing coordinate space.
3. The 3D preview must eventually use the exact composite produced by the 2D editor.
4. Match low-frequency color and illumination while retaining high-frequency facial detail.
5. Keep mesh, UV layout and material profiles configurable; do not lock the editor to one avatar.

See docs/ for architecture, UV requirements, fusion design, material requirements and milestones. New research/specification documents: docs/research/MPFB2_MATERIAL_AUDIT.md, docs/SKIN_ASSET_FORMAT.md, and docs/HEAD_BODY_UV_SPEC.md.

## License

Project source is MIT licensed. Third-party assets and upstream MakeHuman/MPFB materials retain their own licenses and must be reviewed separately before redistribution.
