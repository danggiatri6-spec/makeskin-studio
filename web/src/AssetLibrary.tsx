import { useEffect, useMemo, useState } from "react";

type LibraryAsset = {
  id: string; name: string; publisher: string; kind: string; categories: string[];
  license: string; licenseStatus: "verified" | "review-required"; distributionStatus: "bundled" | "source-available" | "review-required";
  compatibility: string; size: string; sourceUrl: string; projectUrl: string; description: string;
};
type LibraryCatalog = { schemaVersion: number; assets: LibraryAsset[] };
type InstalledSkin = { id: string; name: string; packId: string; textureUrl: string; materialUrl: string; license: string; uvCompatibility: string };
type InstalledCatalog = { schemaVersion: number; generatedUtc: string; packCount: number; skinCount: number; skins: InstalledSkin[] };

const filters = ["All", "Skin", "Avatar", "Hair", "VRM", "Realistic"];\ntype AssetLibraryProps = { hasModel: boolean; onPreviewTexture: (url: string, name: string) => void };

export default function AssetLibrary({ hasModel, onPreviewTexture }: AssetLibraryProps) {
  const [catalog, setCatalog] = useState<LibraryCatalog | null>(null);
  const [installed, setInstalled] = useState<InstalledCatalog | null>(null);
  const [query, setQuery] = useState("");
  const [filter, setFilter] = useState("All");
  const [error, setError] = useState("");

  useEffect(() => {
    let active = true;
    fetch(`${import.meta.env.BASE_URL}library/catalog.json`)
      .then((response) => { if (!response.ok) throw new Error(`Catalog request failed (${response.status})`); return response.json() as Promise<LibraryCatalog>; })
      .then((data) => { if (active) setCatalog(data); })
      .catch((reason: unknown) => { if (active) setError(reason instanceof Error ? reason.message : "Could not load the asset catalog."); });

    fetch(`${import.meta.env.BASE_URL}library/makehuman/installed-catalog.json`)
      .then((response) => response.ok ? response.json() as Promise<InstalledCatalog> : null)
      .then((data) => { if (active && data) setInstalled(data); })
      .catch(() => { /* Installed packs are optional until the local publisher step is run. */ });

    return () => { active = false; };
  }, []);

  const assets = useMemo(() => {
    const normalized = query.trim().toLowerCase();
    return (catalog?.assets ?? []).filter((asset) => {
      const matchesFilter = filter === "All" || asset.categories.some((category) => category.toLowerCase() === filter.toLowerCase());
      const searchable = [asset.name, asset.publisher, asset.description, asset.license, ...asset.categories].join(" ").toLowerCase();
      return matchesFilter && (!normalized || searchable.includes(normalized));
    });
  }, [catalog, filter, query]);

  return (
    <section className="library-section" aria-labelledby="library-title">
      <div className="library-heading">
        <div><span className="panel-kicker">05 / BUILT-IN ASSET LIBRARY</span><h2 id="library-title">Avatar & Skin Library</h2><p>Official MakeHuman packs and third-party avatar collections, with license and compatibility status visible.</p></div>
        <div className="library-count"><strong>{catalog?.assets.length ?? "—"}</strong><span>catalog entries</span></div>
      </div>
      <div className="library-toolbar">
        <input className="library-search" value={query} onChange={(event) => setQuery(event.target.value)} placeholder="Search skins, avatars, publishers…" aria-label="Search asset library" />
        <div className="library-filters" role="group" aria-label="Filter asset library">
          {filters.map((item) => <button key={item} className={filter === item ? "library-filter active" : "library-filter"} onClick={() => setFilter(item)}>{item}</button>)}
        </div>
      </div>
      {error && <div className="library-message error">{error}</div>}
      {!catalog && !error && <div className="library-message">Loading asset catalog…</div>}
      {catalog && <div className="library-grid">
        {assets.map((asset) => <article className="library-card" key={asset.id}>
          <div className="library-card-top"><span className="library-kind">{asset.kind.replaceAll("-", " ")}</span><span className={asset.licenseStatus === "verified" ? "license-pill verified" : "license-pill review"}>{asset.licenseStatus === "verified" ? "License verified" : "Review required"}</span></div>
          <h3>{asset.name}</h3><div className="library-publisher">{asset.publisher} · {asset.size}</div>
          <p>{asset.description}</p>
          <div className="library-categories">{asset.categories.map((category) => <span key={category}>{category}</span>)}</div>
          <dl className="library-metadata"><div><dt>License</dt><dd>{asset.license}</dd></div><div><dt>Distribution</dt><dd>{asset.distributionStatus === "source-available" ? "Source available · not bundled" : asset.distributionStatus === "bundled" ? "Bundled" : "Intake review"}</dd></div><div><dt>Compatibility</dt><dd>{asset.compatibility}</dd></div></dl>
          <div className="library-links"><a href={asset.sourceUrl} target="_blank" rel="noreferrer">Download / source</a><a href={asset.projectUrl} target="_blank" rel="noreferrer">Project & license</a></div>
        </article>)}
        {assets.length === 0 && <div className="library-message">No assets match this search.</div>}
      </div>}
      {installed && <div className="installed-skins">
        <div className="installed-skins-heading"><h3>Installed MakeHuman Skin Materials</h3><span>{installed.skinCount} materials · {installed.packCount} packs</span></div>
        <div className="installed-skins-grid">{installed.skins.map((skin) => <article className="installed-skin-card" key={skin.id}>
          <img src={`${import.meta.env.BASE_URL}library/${skin.textureUrl}`} loading="lazy" alt={skin.name} />
          <div><strong>{skin.name}</strong><small>{skin.packId} · {skin.license} · UV: {skin.uvCompatibility}</small></div>
          <div className="installed-skin-actions"><button disabled={!hasModel} onClick={() => onPreviewTexture(`${import.meta.env.BASE_URL}library/${skin.textureUrl}`, skin.name)}>Test on current mesh</button><a href={`${import.meta.env.BASE_URL}library/${skin.materialUrl}`} target="_blank" rel="noreferrer">MHMAT</a></div>
        </article>)}</div>
      </div>}
      <div className="library-footnote">Catalog entries are not necessarily installed. Run the MakeHuman download and publish scripts to populate the installed skin previews. Third-party items remain excluded from bundling until exact file-level redistribution rights are verified. A standalone VRM/GLB is not automatically compatible with the shared body mesh.</div>
    </section>
  );
}
