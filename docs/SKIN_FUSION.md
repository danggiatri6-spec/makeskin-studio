# Skin Photo Fusion

## Goal

Integrate an inserted photograph with the surrounding base skin. A soft edge alone is insufficient: the interior color and illumination must also be harmonized while retaining facial detail.

## Planned pipeline

1. Region mask: user-authored or assisted mask defines where the photo contributes.
2. Reference ring: sample nearby base skin while excluding unrelated UV islands and protected features.
3. Perceptual color transfer: estimate robust statistics and match low-frequency color in CIE Lab.
4. Luminance adaptation: correct broad illumination differences separately from chroma.
5. Edge-aware feathering: feather the transition band without bleeding across eyes, lips, nostrils or UV seams.
6. Multiscale blending: blend low-frequency color smoothly while retaining high-frequency facial features and texture.
7. Seam validation: inspect UV island borders and the result on the target 3D mesh under neutral lighting.

## Design constraints

- Preserve source photo and base texture.
- Provide before/after preview and adjustable strength.
- Do not claim perfect color removal: source lighting, white balance, makeup and reflectance may differ.
- Do not blur the entire face as a substitute for blending.
- Keep processing deterministic and unit-testable.
- Do not sample reference colors across unrelated UV islands.

## Implementation status

The initial code has a masked alpha blend API only. Perceptual color matching and multiscale blending are design requirements, not implemented features yet.
