# ComfyUI workflow starter

This folder contains an API-format starter workflow for a basic checkpoint-based
image-to-image pipeline. It is a template, not a bundled model. Replace
`REPLACE_WITH_INSTALLED_CHECKPOINT.safetensors` with a checkpoint already
installed in your ComfyUI instance.

## MakeSkin node bindings

Configure `ComfyUIImageToImageConfig` with these node IDs:

| MakeSkin binding | ComfyUI node ID | Input |
| --- | --- | --- |
| Checkpoint loader | `1` | `ckpt_name` |
| Load image | `2` | `image` |
| Positive prompt | `3` | `text` |
| Negative prompt | `4` | `text` |
| Sampler | `6` | `seed`, `denoise` |
| Save image | `8` | output node |

The starter workflow uses LoadImage -> VAEEncodeForInpaint -> KSampler ->
VAEDecode. Its mask path is LoadImage node `9` -> ImageToMask node `10` ->
VAEEncodeForInpaint node `5` / input `mask`. Set
`maskImageNodeId = "9"` in `ComfyUIImageToImageConfig` to enable per-slot mask
upload. MakeSkin writes the selected checkpoint filename into node `1` /
input `ckpt_name` before submission. Enter the exact filename as installed
under ComfyUI `models/checkpoints` in the MakeSkin dialog. The MakeSkin strength
value is mapped to KSampler denoise (0.65 for the default 65%).

When a mask node ID is configured, MakeSkin validates that the configured
LoadImage node is an ancestor of a `VAEEncodeForInpaint` node's `mask` input,
and that inpaint node feeds the configured KSampler's `latent_image`. A
disconnected mask node is rejected before any texture is uploaded.

Use the workflow's API JSON export, not the regular UI workflow export.
The ComfyUI provider is configured with node IDs so custom checkpoints,
samplers, LoRAs and inpainting graphs can be used without changing MakeSkin.

## Privacy and execution

The provider defaults to `http://127.0.0.1:8188`. Remote hosts are rejected
unless `allowRemoteServer` is explicitly enabled; remote connections must use
HTTPS. Image generation is synchronous, so call it from a worker thread.
