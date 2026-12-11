import { useEffect, useMemo, useState } from "react";
import * as THREE from "three";
import { OBJLoader } from "three/examples/jsm/loaders/OBJLoader.js";
import AvatarViewport from "./AvatarViewport";
import AssetLibrary from "./AssetLibrary";
import { analyzeObjDocument, parseObjDocument, type MeshAnalysisReport } from "./mesh/meshCanonicalizer";

type ModelInfo = { name: string; vertices: number; faces: number; uvCount: number };

function countModel(group: THREE.Group): ModelInfo {
  let vertices = 0;
  let faces = 0;
  let uvCount = 0;
  group.traverse((node) => {
    if (!(node instanceof THREE.Mesh)) return;
    const geometry = node.geometry;
    const position = geometry.getAttribute("position");
    vertices += position?.count ?? 0;
    const index = geometry.getIndex();
    faces += index ? index.count / 3 : (position?.count ?? 0) / 3;
    uvCount += geometry.getAttribute("uv")?.count ?? 0;
  });
  return { name: "Imported OBJ", vertices, faces, uvCount };
}

function UVPreview({ model }: { model: THREE.Group | null }) {
  const triangles = useMemo(() => {
    if (!model) return [];
    const result: Array<[number, number, number, number, number, number]> = [];
    model.traverse((node) => {
      if (!(node instanceof THREE.Mesh)) return;
      const geometry = node.geometry;
      const uv = geometry.getAttribute("uv");
      if (!uv) return;
      const index = geometry.getIndex();
      const count = index ? index.count : uv.count;
      for (let i = 0; i + 2 < count; i += 3) {
        const a = index ? index.getX(i) : i;
        const b = index ? index.getX(i + 1) : i + 1;
        const c = index ? index.getX(i + 2) : i + 2;
        result.push([uv.getX(a), uv.getY(a), uv.getX(b), uv.getY(b), uv.getX(c), uv.getY(c)]);
      }
    });
    return result;
  }, [model]);

  return (
    <svg className="uv-svg" viewBox="0 0 1 1" preserveAspectRatio="none" role="img" aria-label="Imported mesh UV wireframe">
      <rect width="1" height="1" fill="#202630" />
      {Array.from({ length: 9 }, (_, i) => (
        <g key={i} stroke="#343e4d" strokeWidth="0.001">
          <path d={`M ${(i + 1) / 10} 0 V 1 M 0 ${(i + 1) / 10} H 1`} />
        </g>
      ))}
      {triangles.map((t, i) => (
        <path key={i} d={`M ${t[0]} ${1 - t[1]} L ${t[2]} ${1 - t[3]} L ${t[4]} ${1 - t[5]} Z`} fill="none" stroke="#78b7a5" strokeWidth="0.0008" />
      ))}
    </svg>
  );
}

export default function App() {
  const [model, setModel] = useState<THREE.Group | null>(null);
  const [modelInfo, setModelInfo] = useState<ModelInfo | null>(null);
  const [meshReport, setMeshReport] = useState<MeshAnalysisReport | null>(null);
  const [meshSourceHash, setMeshSourceHash] = useState<string | null>(null);
  const [textureUrl, setTextureUrl] = useState<string | null>(null);
  const [textureName, setTextureName] = useState<string | null>(null);
  const [notice, setNotice] = useState("Import a MakeHuman OBJ mesh to begin.");

  useEffect(() => () => {
    if (textureUrl) URL.revokeObjectURL(textureUrl);
  }, [textureUrl]);

  const loadObj = async (file?: File) => {
    if (!file) return;
    try {
      const source = await file.text();
      const analysis = analyzeObjDocument(parseObjDocument(source));
      const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(source));
      const sourceHash = Array.from(new Uint8Array(digest), (byte) => byte.toString(16).padStart(2, "0")).join("");
      const parsed = new OBJLoader().parse(source);
      const info = countModel(parsed);
      info.name = file.name;
      setModel(parsed);
      setModelInfo(info);
      setMeshReport(analysis);
      setMeshSourceHash(sourceHash);
      setNotice(info.uvCount > 0 ? "OBJ loaded. UV coordinates detected." : "OBJ loaded, but no UV coordinates were found.");
    } catch (error) {
      setNotice(error instanceof Error ? error.message : "Could not parse this OBJ file.");
    }
  };

  const exportMeshAudit = () => {
    if (!meshReport || !modelInfo || !meshSourceHash) return;
    const payload = {
      schemaVersion: 1,
      sourceFile: modelInfo.name,
      sourceSha256: meshSourceHash,
      generatedAt: new Date().toISOString(),
      report: meshReport,
      safety: {
        sourceModified: false,
        automaticFaceDeletion: false,
        vertexReordering: false,
        note: "Diagnostic evidence only. Candidate surfaces require visual and topology review before any cleanup."
      }
    };
    const blob = new Blob([JSON.stringify(payload, null, 2)], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = `${modelInfo.name.replace(/\.obj$/i, "")}-mesh-audit.json`;
    anchor.click();
    URL.revokeObjectURL(url);
  };

  const loadTexture = (file?: File) => {
    if (!file) return;
    if (textureUrl) URL.revokeObjectURL(textureUrl);
    setTextureUrl(URL.createObjectURL(file));
    setTextureName(file.name);
    setNotice("Texture loaded for 3D preview. Source file remains unchanged.");
  };

  return (
    <main className="app-shell">
      <header className="topbar">
        <div className="brand-mark">MS</div>
        <div className="brand-copy"><strong>MakeSkin Studio</strong><span>WEB WORKSPACE · EARLY ACCESS</span></div>
        <div className="topbar-spacer" />
        <span className="status-dot" /> <span className="status-label">Local session</span>
        <button className="quiet-button" onClick={() => { setModel(null); setModelInfo(null); setMeshReport(null); setMeshSourceHash(null); setNotice("Workspace cleared. Original files were not modified."); }}>Clear workspace</button>
      </header>

      <section className="intro-row">
        <div><div className="eyebrow">AVATAR CREATION WORKSPACE</div><h1>Skin & Mesh Studio</h1><p>Inspect your base mesh, UV layout and skin texture in one browser workspace.</p></div>
        <div className="import-actions">
          <label className="primary-button">Import OBJ<input type="file" accept=".obj,text/plain" onChange={(e) => void loadObj(e.target.files?.[0])} /></label>
          <label className="secondary-button">Load skin texture<input type="file" accept="image/png,image/jpeg,image/webp" onChange={(e) => loadTexture(e.target.files?.[0])} /></label>
        </div>
      </section>

      <section className="workspace-grid">
        <article className="panel model-panel">
          <div className="panel-heading"><div><span className="panel-kicker">01 / GEOMETRY</span><h2>3D Avatar Preview</h2></div><span className="panel-tag">THREE.JS</span></div>
          <div className="viewport-wrap">
            <AvatarViewport model={model} textureUrl={textureUrl} />
            {!model && <div className="empty-overlay"><div className="empty-icon">◇</div><strong>No mesh loaded</strong><span>Import a MakeHuman-compatible OBJ file.</span></div>}
          </div>
          <div className="panel-footer"><span>Orbit: drag · Zoom: wheel</span><span>{modelInfo ? modelInfo.name : "Waiting for OBJ"}</span></div>
        </article>

        <article className="panel uv-panel">
          <div className="panel-heading"><div><span className="panel-kicker">02 / UV COORDINATES</span><h2>UV Layout</h2></div><span className="panel-tag">0–1 SPACE</span></div>
          <div className="uv-stage"><UVPreview model={model} />{!modelInfo?.uvCount && <div className="uv-empty">UV map will appear here</div>}</div>
          <div className="uv-legend"><span><i className="legend-line" /> Mesh UV edges</span><span>{modelInfo ? `${modelInfo.uvCount.toLocaleString()} UV vertices` : "No UV data"}</span></div>
          <div className="texture-row"><span>Active texture</span><strong>{textureName ?? "None loaded"}</strong></div>
        </article>
      </section>

      <section className="inspector-grid">
        <article className="panel inspector-panel">
          <div className="panel-heading"><div><span className="panel-kicker">03 / MESH INSPECTOR</span><h2>Geometry report</h2></div><span className="panel-tag">READ ONLY</span></div>
          <div className="metrics">
            <div><strong>{modelInfo?.vertices.toLocaleString() ?? "—"}</strong><span>Vertices</span></div>
            <div><strong>{modelInfo?.faces.toLocaleString() ?? "—"}</strong><span>Triangles</span></div>
            <div><strong>{modelInfo?.uvCount.toLocaleString() ?? "—"}</strong><span>UV vertices</span></div>
          </div>
        </article>
        <article className="panel pipeline-panel">
          <div className="panel-heading"><div><span className="panel-kicker">04 / CANONICAL MESH PIPELINE</span><h2>Base mesh diagnostics</h2></div><span className="panel-tag pending">{meshReport ? "ANALYZED" : "WAITING"}</span></div>
          <div className="pipeline-state"><span className="pipeline-indicator" /><div><strong>Non-destructive OBJ analysis</strong><span>{meshReport ? `${meshReport.components.length} connected components · ${meshReport.duplicateTriangleCount} duplicate triangles` : "Import an OBJ to inspect connected components and suspicious geometry."}</span></div></div>
          {meshReport && <div className="mesh-report">
            <div className="audit-export-row">
              <span>Source SHA-256 · <code>{meshSourceHash?.slice(0, 16)}…</code></span>
              <button className="secondary-button" onClick={exportMeshAudit}>Export audit JSON</button>
            </div>
            <div className="mesh-report-stats">
              <span><b>{meshReport.polygonCount.toLocaleString()}</b> polygons</span>
              <span><b>{meshReport.triangleCount.toLocaleString()}</b> triangles</span>
              <span><b>{meshReport.degenerateTriangleCount.toLocaleString()}</b> degenerate</span>
              <span><b>{meshReport.missingUvCornerCount.toLocaleString()}</b> corners without UV</span>
            </div>
            <div className="component-list">
              {meshReport.components.slice(0, 6).map((component) => <div className="component-row" key={component.id}>
                <div><strong>Component {component.id}</strong><span>{component.objectNames.join(", ") || "unnamed"} · {component.groupNames.join(", ") || "no group"}</span></div>
                <b>{component.faceCount.toLocaleString()} faces</b>
                {component.metadataHint && <em>name hint</em>}
              </div>)}
            </div>
            {meshReport.nearSurfaceComponentPairs.length > 0 && <div className="surface-pairs">
              <strong>Near-surface review signals</strong>
              {meshReport.nearSurfaceComponentPairs.slice(0, 4).map((pair) => <div key={`${pair.componentA}-${pair.componentB}`}>
                Components {pair.componentA} / {pair.componentB}: {pair.matchingTrianglePairs} similar face pair(s), min centroid gap {pair.minimumCentroidDistance.toFixed(5)}
                {pair.reviewCandidate ? " · review candidate" : " · weak signal"}
                <span className="review-score"> · evidence score {pair.reviewScore}/100{pair.reviewPriority ? " · prioritize manual review" : ""}</span>
                {pair.reviewSignals.length > 0 && <ul>{pair.reviewSignals.map((signal) => <li key={signal}>{signal}</li>)}</ul>}
              </div>)}
            </div>}
            {meshReport.warnings.length > 0 && <ul className="mesh-warnings">{meshReport.warnings.slice(0, 4).map((warning) => <li key={warning}>{warning}</li>)}</ul>}
            <p className="safety-note">Analysis only. No faces are deleted. Disconnected components, matching geometry or OBJ naming hints are not sufficient proof that a surface is an auxiliary shell. Export remains locked until the source topology, UV corners and vertex remap are verified.</p>
          </div>}
        </article>
      </section>

      <AssetLibrary hasModel={Boolean(model)} onPreviewTexture={(url, name) => { setTextureUrl(url); setTextureName(name); setNotice("Testing the selected skin on the imported mesh. UV compatibility is not yet certified."); }} />

      <footer className="app-footer"><span>{notice}</span><span>Desktop edition remains unchanged · Web migration in progress</span></footer>
    </main>
  );
}
