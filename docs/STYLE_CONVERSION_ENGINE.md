# MakeSkin Style Conversion Engine

## Product defaults

The V1 default profile is stored at `assets/style-conversion/default-semi-realistic.json`:

- Target style: `semi_realistic`
- Strength: `65` on a 0–100 scale
- Preserve original design: enabled
- Preserve source assets: enabled
- Preserve UV layout: enabled
- Preserve topology: enabled
- Preserve rig and weights: enabled
- Categories: Shape, Skin, Cloth, Hair, Shoes and Accessories

Strength is a requested style-intensity control. It is not a claim that 65% of pixels or vertices must change. Each category-specific processor must interpret it according to its own domain.

## Category processing contract

| Category | V1 processing stages | Required invariants |
| --- | --- | --- |
| Shape | Geometry, Material | Base topology and vertex order; compatible morph namespace; preserve rig and weights |
| Skin | Texture, Material | UV layout, region alignment, source maps and head/body seam correspondence |
| Cloth | Texture, Material | UV layout, print/logo placement, garment mesh, fit metadata, rig weights |
| Hair | Texture, Material | UV layout, alpha coverage, strand/card identity, mesh and rig |
| Shoes | Texture, Material | UV layout, shoe silhouette, sole/upper material boundaries |
| Accessories | Texture, Material | UV layout, material slots, transparency, metallic and emissive semantics |

The profile builder emits a deterministic plan in the category order shown above. An invalid profile produces no plan.

## Non-destructive asset policy

1. Never overwrite an imported source asset.
2. Every generated variant records the source asset ID and source content hash.
3. Generated outputs live in a separate style-variant namespace.
4. Preserve UV coordinates and material-region boundaries unless a future explicit migration tool is used.
5. Preserve garment and hair rig weights. A texture-only pass must never rewrite geometry or skinning data.
6. Shape conversion may change vertex positions only through targets compatible with the exact base-mesh topology. It must not reorder or add vertices in this phase.
7. If the source map set, UV layout, topology or rig cannot be validated, mark the asset as review-required and do not apply the conversion.

## Texture processor requirements

A texture backend must be UV-aware and must preserve image dimensions and material-region boundaries; the processor centrally enforces dimensions, source alpha, and color-space metadata. The current processor transforms Base Color and preserves optional Normal, Roughness, Metallic, AO, Emissive and Opacity maps unchanged.

For preserve-design mode:
- Keep logos, text, embroidery, patterns, seams and garment panel boundaries spatially anchored.
- Do not invent or move graphic elements across UV islands.
- Use region masks and edge-aware processing to avoid bleeding across unrelated UV islands.
- Keep original maps available for comparison and rollback.

Hair processing must preserve alpha coverage and avoid filling transparent card regions. Skin processing must keep face, neck, hands and body color relationships coherent. Footwear and accessories require material-aware processing rather than one global color filter.

## Pluggable texture backend contract

Texture execution is separated from asset orchestration through
`IStyleTextureBackend`. The processor owns manifest validation, immutable
source fingerprints, output staging, provenance, and publication. A backend
only receives a decoded Base Color image, an optional same-size grayscale
region mask, category, style ID, and strength; it returns a transformed image
and an algorithm identifier.

The deterministic color-grade backend remains the offline baseline. The
`AIStyleTextureBackend` adapter can instead call an injected
`IImageToImageProvider`; the current desktop integration supplies a local
`ComfyUIImageToImageProvider`. No hosted-service credentials or vendor SDKs
are embedded in this milestone.

The processor centrally rejects dimension changes and restores the original
alpha channel and color-space metadata after backend execution. It also applies
the validated grayscale region mask after backend execution: black pixels are
restored from the source, white pixels accept the generated result, and gray
pixels blend source and generated color proportionally. This enforcement is
backend-independent, so an AI workflow that ignores or miswires its optional
mask input cannot alter protected regions. Non-Base-Color maps remain
byte-for-byte copied and fingerprint-checked. Backend output is therefore not
allowed to silently change hair-card coverage or material-map semantics.

## AI integration boundary

The profile and planner are provider-neutral. A first `StyleTextureInput` validator now reads material manifests, resolves every map beneath an explicit asset root, rejects path traversal and missing/unsupported maps, checks that all maps share dimensions (up to 8192 px per side), and records SHA-256 fingerprints. It does not modify or decode/repaint source pixels. An AI image-to-image provider must be introduced behind a separate adapter and must receive:
- source map(s) and their hashes;
- UV/material-region masks;
- target style and strength;
- preserve-design constraints;
- output dimensions and color-space expectations.

The provider adapter must return generated maps plus provenance and validation metadata. It must not receive or mutate the source asset directory.

## Category-aware image-to-image prompt policy

`StylePromptPolicy` now generates provider-neutral positive/negative instructions
for Skin, Cloth, Hair, Shoes and Accessories. It treats the input as a flat UV
texture rather than a rendered object and explicitly forbids UV island movement,
cropping, resolution changes and baked-in lighting. Category rules call out
skin-tone continuity, garment prints and stitching, hair-card alpha coverage,
shoe sole/upper boundaries, and accessory transparency/PBR semantics.

Shape is intentionally rejected by this texture policy: Shape conversion belongs
to the geometry/morph pipeline and must preserve topology, vertex order, rig and
weights. The policy prepares instructions consumed by the AI backend. The ComfyUI
provider can execute the image-to-image request, while
`StyleTextureProcessor` remains responsible for dimensions, alpha,
color-space, source immutability and output provenance.

## AI image-to-image provider adapter

`AIStyleTextureBackend` now connects the existing processor backend contract to
an injected `IImageToImageProvider`. It passes the source Base Color, optional
region mask, category-specific positive/negative prompts, requested strength,
and optional deterministic seed/model identifier. Provider availability and
generation failures are surfaced as conversion errors; provider/model identity
is recorded in the output algorithm provenance.

The provider interface is deliberately transport-neutral. It contains no API
key, endpoint secret, vendor SDK, or network implementation. A concrete provider
(e.g. a locally hosted image workflow or a hosted service) must be supplied by
the application and own its authentication securely. The processor remains the
final authority for output dimensions, source alpha, color-space metadata,
source fingerprints, and atomic publication. AI output must still undergo
visual review for UV alignment and preservation fidelity.

The adapter is exercised by unit tests using a fake provider for request
construction, category prompts, strength, seed/model forwarding, and failure
handling. Live ComfyUI execution with a real checkpoint remains unverified.

## Local ComfyUI provider

A concrete `ComfyUIImageToImageProvider` now implements the provider contract
against ComfyUI's local HTTP API. It uploads the source texture (and optional
mask), patches a supplied API-format workflow by configured node IDs, submits
the workflow, polls its execution history, and retrieves the configured
SaveImage output. The KSampler `denoise` input receives the requested strength
as a 0.0–1.0 value; fixed or generated seeds are supported.

The workflow template is intentionally supplied by the operator because model
chains and custom nodes vary.
A starter API workflow is provided at
`assets/style-conversion/comfyui/makeskin-img2img-api.json`, with node bindings
and setup notes in the adjacent README. It is a checkpoint-based baseline;
operators must select a model installed in their own ComfyUI instance.
 Configure node IDs for LoadImage, positive and
negative CLIPTextEncode, KSampler, SaveImage, and optionally a mask LoadImage.
The provider validates these bindings at runtime and reports missing nodes or
inputs instead of silently submitting a broken workflow. The desktop dialog exposes an optional mask LoadImage node ID; it must be set whenever a single-slot or per-slot batch mask is supplied. That node must be connected in the operator's workflow to an inpainting or latent-mask input. A mask file being uploaded is not sufficient by itself to constrain generation.

The HTTP implementation is synchronous and must be called from a worker thread;
its timeout is configurable. It targets a locally operated ComfyUI service by
default and contains no hosted-service credentials. This integration is
implemented, but it has not yet been exercised against a live ComfyUI instance
or a real checkpoint/workflow. AI output still passes through the existing
processor's dimension and alpha invariants and requires UV-fidelity review.

## Deterministic local processor milestone

`StyleTextureProcessor` implements the first runnable texture pass for the semi-realistic target:

- Applies a subtle category-specific color grade to Base Color for Shape, Skin, Cloth, Hair, Shoes and Accessories.
- Uses the profile's 0–100 strength as the blend amount.
- Accepts an optional same-size grayscale region mask; black leaves a pixel unchanged and white applies the full requested grade.
- Preserves image dimensions, source alpha and Qt color-space metadata.
- Copies non-Base-Color maps byte-for-byte rather than corrupting Normal, Roughness, Metallic, AO, Emissive or Opacity data.
- Writes to a separate `<output-root>/<asset-id>/<style>/<material-slot>` directory and emits a provenance manifest with source map fingerprints, algorithm ID and output Base Color fingerprint.
- Uses atomic output writes and rejects unsafe asset/material path components.

This pass is a deterministic color-grade baseline, not generative repainting. It does not invent new fabric detail, hair strands, pores, stitching or material maps. It also does not infer UV islands: the caller must supply a validated region mask if only selected UV regions should be changed.

The deterministic processor is the local offline baseline. The optional ComfyUI provider supplies an AI image-to-image path, but live model quality and UV fidelity still require real-scene validation.

## V1 acceptance criteria

- Defaults load as semi-realistic / 65 / preserve design / all six categories.
- Invalid style IDs, strengths, duplicate categories and unknown categories are rejected.
- The plan is deterministic and separates Shape geometry from texture/material processing.
- Texture manifests are validated against their asset root, map dimensions and SHA-256 fingerprints.
- The deterministic processor creates a separate variant, preserves alpha/dimensions/color-space metadata, copies non-Base-Color maps unchanged, and emits provenance.
- Every plan item carries the preservation requirements.
- Serialization round-trips without losing selected categories or safety flags.
- Source assets remain immutable; generated variants are separate outputs.


## Multi-material batch processor

The core now provides `StyleTextureBatchProcessor` for processing multiple
material slots belonging to one asset in a single request. A batch must use
the same Asset ID, UV Layout ID, output root, style, strength, preservation
policy and asset category; each material slot must be unique. All inputs,
profiles, backend compatibility and path components are preflighted before
the first output is published.

Slots are processed sequentially and each slot is published atomically by the
existing texture processor. On a rerun, an existing slot is skipped only when
its provenance manifest matches the requested asset, UV layout, style,
strength, category, design-preservation setting and source-map SHA-256 values,
and every output map passes its recorded SHA-256 check. An incomplete,
corrupted or mismatched existing directory stops the batch rather than being
overwritten. If a later slot fails during execution, previously completed
slots remain published; the result reports created/skipped counts and
per-slot outcomes. This is intentionally not described as a whole-batch
transaction. The desktop dialog now accepts an asset-level JSON manifest and submits its
material slots through this processor. A per-slot progress callback reports
processing, completed, skipped and failed states; the dialog displays these in
a live queue while the worker thread runs. Failed slots can be retried by
rerunning the manifest; already-published slots are safely refused rather than
overwritten. The batch can be cancelled between material slots. An in-flight
ComfyUI request is not forcibly aborted; it is allowed to finish, its output is
retained if successful, and cancellation is then observed before the next slot.

The batch processor is covered by tests for two-slot success, duplicate slot
rejection, mismatched UV-layout rejection and empty-batch rejection. The
asset-level manifest parser has separate tests for multi-slot parsing,
duplicate slots, unsupported schema versions, Shape rejection and missing
Base Color maps.

## Native application entry point

The desktop application exposes the conversion workflow under
**Style Conversion → AI Texture Style Conversion**. It retains the single-slot
manual picker and also accepts a multi-material asset manifest. The batch
manifest is selected as one JSON file; each material slot declares its own
Base Color and optional Normal, Roughness, Metallic, Ambient Occlusion,
Emissive and Opacity maps relative to the manifest directory. The
manifest validator requires all supplied maps to have matching dimensions and
keeps every resolved file inside that folder. The dialog exposes editable Asset ID, UV Layout ID and Material Slot provenance fields (with a filename-derived Asset ID default), as well as one of the five texture categories (Skin, Cloth, Hair, Shoes or Accessories), strength, design-preservation preference, ComfyUI server, API workflow, checkpoint filename and output folder. Single-slot mode includes a region-mask editor with source-pixel brush sizing, adjustable hardness and opacity, soft-edge strokes, paint/erase modes, whole-mask Fill: Preserve / Fill: Convert actions, and undo/redo for authoring a grayscale region mask directly over the Base Color image. White enables conversion; black preserves the source. Soft brush strokes are interpolated to avoid gaps; hardness controls the solid center versus feathered edge, while opacity controls mask coverage. Whole-mask fill actions are undoable. The saved PNG retains exact source dimensions, must be stored beside the Base Color image, and cannot overwrite the source texture. It is validated and fingerprinted before processing. Batch manifests declare one explicit region_mask path per material slot; the single-slot painter does not silently apply one mask to all slots. The conversion runs on a worker thread.

In both single-slot and batch UI modes, Base Color is AI-converted while all
other maps are copied byte-for-byte and fingerprinted in the output provenance
manifest. Batch slots are processed sequentially on a worker thread. Shape
remains outside this dialog because it needs a separate geometry/morph
conversion pipeline. The UI does not yet provide a multi-asset queue or a full-resolution comparison workspace. It provides batch cancellation between slots, a side-by-side source/result preview for the selected batch material slot, and an in-dialog batch-slot mask painter. The selected slot also has a full-resolution comparison workspace: result-opacity blending over the source, optional blue mask overlay, mouse-wheel zoom, drag-to-pan and Fit-to-view. The overlay is a visual inspection aid and does not alter source, result or mask files. The operator can select a validated material slot, paint its own mask, and atomically save the relative mask path back into the asset batch manifest without reusing another slot's mask.


## Asset-level batch manifest format

A batch manifest is UTF-8 JSON stored alongside the texture files. Every map
path is relative to the manifest's directory and is validated by the same
asset-root path, image-size, readability and SHA-256 checks used by a
single-material manifest. Schema version 1 supports 1–64 unique material slots.
All slots share one asset ID, UV layout ID and texture category. Shape is
rejected here because it belongs to the geometry pipeline.

```json
{
  "schema_version": 1,
  "asset_id": "jacket_001",
  "uv_layout_id": "jacket_uv_v1",
  "category": "cloth",
  "materials": [
    {
      "material_slot": "fabric",
      "maps": {
        "base_color": "fabric/base_color.png",
        "normal": "fabric/normal.png",
        "roughness": "fabric/roughness.png"
      },
      "region_mask": "fabric/region-mask.png"
    },
    {
      "material_slot": "metal_trim",
      "maps": {
        "base_color": "trim/base_color.png",
        "metallic": "trim/metallic.png",
        "roughness": "trim/roughness.png"
      },
      "region_mask": "trim/region-mask.png"
    }
  ]
}
```

The UI validates the complete manifest before starting the batch, then reports
per-slot completion and skipped states. The current batch runner is sequential
and is not a whole-batch transaction: if a later slot fails, earlier published
slots remain. Rerunning the manifest verifies completed outputs and skips
matching slots, allowing the remaining slots to be retried without overwriting
existing variants.
