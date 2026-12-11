# MakeSkin Studio Web

Initial local-first browser workspace. The Qt desktop application remains in the repository and is not replaced by this client.

## Requirements
- Node.js 20+
- npm 10+

## Run
```sh
cd web
npm install
npm run dev
```

## Verify
```sh
npm run typecheck
npm run build
```

Current browser workspace supports local OBJ import, Three.js viewport, UV wireframe inspection, local skin texture preview and a searchable Avatar & Skin source catalog. The catalog distinguishes source-download entries from assets actually bundled by MakeSkin. The mesh workflow remains intentionally read-only: no shell deletion, mesh rewriting or cloud upload is enabled yet.

The built-in Avatar & Skin Library is being expanded to cover official MakeHuman/MPFB assets and third-party open-license avatar/skin collections. Only assets whose exact terms permit bundling will be hosted by MakeSkin; other sources remain clearly labeled import-only or link-only. Assets are loaded on demand and carry per-item license and UV/rig compatibility metadata.

- [Built-in Avatar & Skin Library](../docs/BUILTIN_AVATAR_SKIN_LIBRARY.md)
- [Official + Third-Party Asset Intake](../docs/THIRD_PARTY_AVATAR_ASSET_INTAKE.md)
- [Asset Library Runtime Contract](../docs/ASSET_LIBRARY_RUNTIME.md)

See [Web Migration Plan](../docs/WEB_MIGRATION_PLAN.md) for milestones and the canonical mesh safety contract.
