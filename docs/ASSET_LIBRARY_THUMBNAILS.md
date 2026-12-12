# Native MakeHuman thumbnails

MakeHuman asset thumbnails are PNG images renamed to the `.thumb` extension. They sit beside the asset definition and share its basename (for example `dress.mhclo` and `dress.thumb`). This is the canonical convention documented by MakeHuman Community and used by MPFB2 AssetService.

The asset browser checks for the sibling `.thumb` before attempting a material texture fallback. The catalog generator records the relative thumbnail path and marks missing previews as `model-render-pending`. It must not mistake a diffuse texture for a rendered garment thumbnail.
