# Ruth2 v4 UV inspection — supplied DAE

## Input

The user's previously supplied Library asset `Ruth2v4_skin_textured.dae` was parsed as Collada XML. This is an inspection of that specific textured DAE, not a claim that every Ruth2 v4 source variant has identical material assignments or UV structure.

## Geometry and UV facts

- Geometry: 10,708 position vertices.
- Triangles: 21,306.
- UV source: one Collada TEXCOORD set (set 0), with 63,918 UV coordinate records.
- Skin controller: one Collada skin controller with 10,708 vertex-weight entries and 103 joint names, including SL/Bento-style face, finger, torso, arm and leg joints. The file contains no animation clips; exact runtime skeleton compatibility still needs a bind-pose and joint-definition comparison.
- Material groups: 7.
- UV-connected islands when counted independently within each material group: 25.

| Material slot | Triangles | UV islands | Approximate UV bounds |
|---|---:|---:|---|
| mat_head | 2,968 | 11 | U 0.001–0.999, V 0.002–0.996 |
| mat_shorts | 2,072 | 2 | U 0.003–0.794, V 0.628–0.995 |
| mat_stockings | 2,992 | 4 | U 0.011–0.781, V 0.014–0.645 |
| mat_hands | 6,044 | 2 | U 0.593–0.985, V 0.016–0.395 |
| mat_sleeves | 3,436 | 2 | U 0.024–0.721, V 0.043–0.382 |
| mat_neck | 100 | 2 | U 0.179–0.835, V 0.945–0.993 |
| mat_tank | 3,694 | 2 | U 0.019–0.980, V 0.376–0.975 |

Bounds are reported from UV coordinates, not from semantic body-part recognition. Material names are preserved as source labels. The DAE's vertical coordinate ranges support a first-pass anatomical interpretation: head 1.623–1.858, neck 1.591–1.631, hands 1.494–1.547, sleeves/arms 1.465–1.592, tank/upper torso 1.141–1.605, shorts/pelvis-upper legs 0.759–1.161, stockings/lower legs 0.144–0.773. These ranges are useful hints, not a substitute for a 3D visual review.

## Material / skin texture resolution

The Collada material graph shows that `mat_head`, `mat_neck` and `mat_hands` sample the same external image, `Ruth2v4_skin_basecolor.png`. The other four slots (`mat_tank`, `mat_sleeves`, `mat_shorts`, `mat_stockings`) use flat diffuse colors in this DAE, not the shared skin image. The referenced PNG is external to the DAE and was not embedded in the supplied file. This means the supplied DAE is a weighted avatar with skin plus colored clothing/underwear-like material regions, not a clean all-skin texture atlas. The geometry is a single Ruth2v4 mesh with seven material regions, not seven separate mesh objects. The torso, arms, pelvis and leg surfaces already have UV coordinates, but are currently assigned flat-color material regions named like clothing. This is promising: a skin workflow may be able to replace those material colors with generated skin textures without changing geometry or weights. We must first confirm in a 3D preview whether these are merely material zones on the body surface or include geometry-specific clothing details.

## Important finding

Material groups reuse overlapping portions of the same normalized UV square. This is expected when each material slot samples a different image. Rasterizing every material into one combined UV guide causes unrelated layouts to overlap and makes an AI skin atlas confusing.

Therefore the exporter must create a separate guide per material slot. A future unified AI skin atlas must be a deliberate remapping/bake operation, not a simple merge of all material UVs.

## What this proves — and does not prove

It proves the supplied DAE has multiple material-specific UV layouts, a 103-joint skin controller, and fragmented UV topology. It does not prove that the UV is unsuitable for photo projection, that the 103 joints match every current SL viewer skeleton definition, or that the seven material groups correspond one-to-one with anatomy. A rendered 3D inspection, bind-pose comparison and review of the original texture image are still required.

## Next engineering step

1. Export per-material UV guides.
2. Recover or locate the referenced `Ruth2v4_skin_basecolor.png` and render a front/back/side material-ID preview in Blender.
3. Obtain the clean Ruth2 v4 base-body source (not only the textured DAE) and compare its material slots and UVs.
4. Verify the 103-joint skin controller against the target SL Bento skeleton and bind pose.
5. Build reviewed semantic masks only for confirmed skin regions.
6. Test photo projection and seam repair before designing a replacement UV.
