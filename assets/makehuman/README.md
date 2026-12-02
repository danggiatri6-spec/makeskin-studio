# MakeHuman Asset Bundle

This folder is populated by `tools/Download-MakeHumanAssets.ps1`.

Initial included categories:
- MakeHuman legacy base OBJ reference mesh (topology compatibility not yet confirmed)
- System skins
- Natural female skin pack
- Natural male skin pack
- System proxy meshes, eyes, teeth, hair, eyebrows and eyelashes where present in the system pack
- Default MHMAT material
- CC0 asset license copy

The initial official asset packs are published as CC0 by MakeHuman Community. Do not add community assets to this bundle without checking their individual license. In particular, some MakeHuman packs are CC-BY rather than CC0.

The legacy base OBJ is included only as a reference: its header says hm08, while the adjacent base.mhclo metadata says alpha_7. Do not treat this as a verified production mesh until a matching proxy/topology is audited.

The asset archives are not committed into this source repository because the three selected archives total approximately 438 MB. The packaging script downloads and stages them locally so a portable application distribution can include them under `assets/makehuman`.

Run from PowerShell:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\tools\Download-MakeHumanAssets.ps1
```

The script downloads the assets only; it does not install MakeHuman or Blender. The current app can load skin images as UV base textures. The OBJ base mesh is staged for the upcoming native 3D model loader; the current preview is not yet a 3D mesh renderer.
