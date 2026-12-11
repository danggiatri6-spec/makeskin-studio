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

Current first slice supports local OBJ import, Three.js viewport, UV wireframe inspection and local skin texture preview. It is intentionally read-only: no shell deletion, mesh rewriting, cloud upload or export is enabled yet.

See [Web Migration Plan](../docs/WEB_MIGRATION_PLAN.md) for milestones and the canonical mesh safety contract.
