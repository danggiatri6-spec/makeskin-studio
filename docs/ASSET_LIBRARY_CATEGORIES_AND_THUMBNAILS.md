# MakeSkin Studio Asset Library UI

The desktop asset browser uses six top-level categories in this fixed order:

1. **Shape** — base meshes, body/head parts, topology, proxies used as body shapes, and morph/target files.
2. **Skin** — skin materials and skin texture assets.
3. **Cloth** — tops, bottoms, dresses, suits, underwear, and other garments.
4. **Hair** — hair, eyebrows, eyelashes, and hair materials.
5. **鞋子** — shoes, boots, and sandals.
6. **配饰** — glasses, hats, jewelry, gloves, masks, equipment, nails, and other accessories.

Each discovered asset is displayed as an individual row with a 76×76 icon:
- Image assets use their own image as the thumbnail.
- MHMAT assets attempt to use the referenced diffuse texture.
- Proxy/material assets attempt to resolve a referenced material or texture.
- Assets without a usable image receive a generated category placeholder. The tooltip explicitly says that a model-render thumbnail is pending; placeholders are not presented as actual model previews.

This first UI pass does not yet render OBJ/MHCLO geometry into thumbnails. A later thumbnail-generation pass should render a neutral studio preview for each mesh-based asset, cache it under a stable asset ID, and retain the original source texture thumbnail as a fallback.

The browser continues to preserve original asset paths and emits the existing `assetActivated(path, kind)` signal on double-click, so activation behavior remains owned by MainWindow.
