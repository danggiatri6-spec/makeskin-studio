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

The starter workflow uses VAEEncode -> KSampler -> VAEDecode. MakeSkin writes the
selected checkpoint filename into node `1` / input `ckpt_name` before submission.
Enter the exact filename as installed under ComfyUI `models/checkpoints` in the
MakeSkin dialog. The MakeSkin strength value is mapped to KSampler denoise
(0.65 for the default 65%).

This starter does not connect a mask node. For masked conversion, create a
workflow that loads the uploaded mask and connects it to an inpainting or
latent-mask path; then set `maskImageNodeId` to that mask LoadImage node.
Merely loading a mask without connecting it to the graph does not apply it.

Use the workflow's API JSON export, not the regular UI workflow export.
The ComfyUI provider is configured with node IDs so custom checkpoints,
samplers, LoRAs and inpainting graphs can be used without changing MakeSkin.

## Privacy and execution

The provider defaults to `http://127.0.0.1:8188`. Remote hosts are rejected
unless `allowRemoteServer` is explicitly enabled; remote connections must use
HTTPS. Image generation is synchronous, so call it from a worker thread.
