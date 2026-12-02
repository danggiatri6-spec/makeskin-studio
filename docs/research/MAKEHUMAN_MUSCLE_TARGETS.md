# MakeHuman muscle macro targets: source and compatibility audit

## Scope

This bundled first muscle slider uses the official MakeHuman universal muscularity targets for the hm08 basemesh. It is a macro muscularity control, not a set of isolated chest/abdominal/arm muscle groups and not a normal-map/detail slider.

## Upstream sources

Repository: https://github.com/makehumancommunity/makehuman

All four target files below contain an explicit CC0 release notice in their own header and declare # basemesh hm08:

| Local file | Upstream file | Sparse rows | Highest index | Git blob |
|---|---|---:|---:|---|
| assets/makehuman/morphs/muscle/male-young-averageweight/minmuscle.target | makehuman/data/targets/macrodetails/universal-male-young-minmuscle-averageweight.target | 7,321 | 19,149 | 2b585bb27c88a0ef63972f0b2d480d61850c5889 |
| assets/makehuman/morphs/muscle/male-young-averageweight/maxmuscle.target | makehuman/data/targets/macrodetails/universal-male-young-maxmuscle-averageweight.target | 6,825 | 19,149 | b7c039c7f463fe1f1721b9ab269c7248d9c4f2f7 |
| assets/makehuman/morphs/muscle/female-young-averageweight/minmuscle.target | makehuman/data/targets/macrodetails/universal-female-young-minmuscle-averageweight.target | 5,152 | 19,149 | 8d3c861b41dda1167fac41eae3dd6458cc28e8c8 |
| assets/makehuman/morphs/muscle/female-young-averageweight/maxmuscle.target | makehuman/data/targets/macrodetails/universal-female-young-maxmuscle-averageweight.target | 6,547 | 19,143 | 91ca14d335389e4e4a964132fc6580ada688cb64 |

The upstream MakeHuman reference base OBJ inspected for this project has 19,158 position vertices and declares hm08. Thus all four targets' maximum indices are in range and their basemesh identifiers agree. This is strong metadata-level compatibility evidence, but the complete asset pair still needs visual validation in the application.

The CC0 legal text is copied to assets/makehuman/morphs/CC0-LICENSE.txt. The target files also retain their original upstream attribution and CC0 notice headers. Code and assets are licensed separately.

## Slider interpolation

The MPFB2 macro metadata defines muscularity as two segments: minimum muscularity to average muscularity, then average to maximum. The average target file contains only its header and no vertex deltas, so the neutral base mesh is the midpoint.

For slider value m from 0 to 1:

- If m < 0.5, apply the minimum-muscle target at weight 1 - 2m.
- If m = 0.5, apply no displacement (neutral average).
- If m > 0.5, apply the maximum-muscle target at weight 2m - 1.

The initial preset fixes age to young and weight to average, with a male/female target pair. It does not yet implement MakeHuman's full multi-dimensional macro interpolation across age, weight, gender and race.

## Application behavior and constraints

- CPU-side deformation; no GPU morph dependency.
- Deltas are indexed by source OBJ position, so UV seam duplicates move together.
- Smooth normals are recalculated across split render vertices after deformation.
- Target and OBJ basemesh headers are compared when both are present; index bounds are always checked.
- If an OBJ lacks a basemesh header, the app still cannot prove vertex-order identity. Only use the official matching hm08 base mesh.
- .target.gz, macro interpolation beyond this fixed preset, proxy .ptarget, rigging and corrective shapes are not implemented.
- This is body muscularity / volume. Surface muscle definition and lighting remain separate future material/shader work.

## Regional-control targets and next candidates

The upstream MakeHuman torso target directory also contains localized muscle modifiers, all with CC0 notices and hm08 headers:

| Region candidate | Upstream target pair | Sparse rows per target |
|---|---|---:|
| Back / latissimus area | torso-muscle-dorsi-decr.target / torso-muscle-dorsi-incr.target | 868 / 868 |
| Chest / pectoral area | torso-muscle-pectoral-decr.target / torso-muscle-pectoral-incr.target | 470 / 863 |

The chest and back pairs are now bundled and applied as independent channels. The runtime supports additive accumulation with the global muscularity macro. Their combinations still need visual inspection for deformation conflicts. Arms/legs targets require a separate audit before inclusion.


## Bundled regional target files

The four regional targets are now bundled under `assets/makehuman/morphs/muscle/regions`:

| Channel | Local files | Upstream target names | Sparse rows |
|---|---|---|---:|
| Chest / pectoral | `chest/decrease.target`, `chest/increase.target` | `torso-muscle-pectoral-decr.target`, `torso-muscle-pectoral-incr.target` | 470 / 863 |
| Back / latissimus | `back/decrease.target`, `back/increase.target` | `torso-muscle-dorsi-decr.target`, `torso-muscle-dorsi-incr.target` | 868 / 868 |

Each file's own header declares CC0 and `basemesh hm08`. They are applied as separate bidirectional channels with 50% as neutral, and can be combined with the global muscularity macro. The combined shape has not yet been visually reviewed; extreme slider combinations may need corrective targets.


## Next arm-shape asset candidate: Arms 01

The official MakeHuman `Arms 01` target pack is listed as CC0 and contains five arm-specific target assets:

- `elvs_ladies_elbow_dimples`
- `mindfront_arm_lower_shape`
- `mindfront_arm_upper_shape`
- `mindfront_arm_wrist_ulna`
- `mindfront_armpit`

Official pack page: https://static.makehumancommunity.org/assets/assetpacks/arms01.html

These are localized arm-shape/detail targets, not a complete biceps/triceps muscle-volume slider set. They have not yet been bundled into this repository because their individual target contents, basemesh headers, vertex-index ranges and visual effects still need direct inspection. Do not present them as muscle-volume controls until that audit is complete.
