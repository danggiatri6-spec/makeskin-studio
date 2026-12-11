# MakeHuman Asset Download and Local Web Preview

The repository includes a reproducible PowerShell pipeline for the three official MakeHuman CC0 packs.

## 1. Download and extract

From the repository root in Windows PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\Download-MakeHumanAssets.ps1
```

The downloader preserves each archive's directory structure and creates:

- `assets/makehuman/download-manifest.json` — archive URL, SHA-256, pack counts.
- `assets/makehuman/skin-catalog.json` — MHMAT diffuse texture references and texture-existence checks.
- `assets/makehuman/proxy-catalog.json` — proxy definitions and referenced OBJ/material paths.
- `assets/makehuman/packs/` — extracted source assets.

The downloaded archives are cached under the current user's temporary directory. Re-run after removing an extracted pack directory if you intentionally need a fresh extraction.

## 2. Publish into the local web preview

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\Publish-MakeHumanAssetsToWeb.ps1
```

This copies the extracted pack files into `web/public/library/makehuman/` and writes `installed-catalog.json`. The browser detects that catalog automatically and displays installed skin texture previews with MHMAT links.

## 3. Run the web app

```powershell
cd web
npm install
npm run dev
```

The downloaded pack files and generated manifests are git-ignored. Do not commit hundreds of megabytes of binary archives or extracted textures. For a public deployment, publish the generated `web/public/library/makehuman/` directory to a versioned static asset origin/CDN and configure the app's asset base URL accordingly.

## Important compatibility note

The installed preview proves only that a source material and its diffuse texture were found. It does not prove that the texture UV layout matches the canonical MakeSkin body. UV compatibility remains `unverified` until the material is rendered on the exact canonical mesh and visually inspected for seams, mirrored islands, and face/body alignment.
