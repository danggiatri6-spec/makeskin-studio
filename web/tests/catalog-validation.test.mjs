import test from "node:test";
import assert from "node:assert/strict";
import { mkdtemp, writeFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { spawnSync } from "node:child_process";

const validator = resolve("scripts/validate-asset-catalog.mjs");
const catalogPath = resolve("public/library/catalog.json");

function runValidator(path) {
  return spawnSync(process.execPath, [validator, path], { encoding: "utf8" });
}

test("committed asset catalog passes validation", () => {
  const result = runValidator(catalogPath);
  assert.equal(result.status, 0, result.stderr || result.stdout);
  assert.match(result.stdout, /7 entries, 7 unique IDs/);
});

test("duplicate asset IDs are rejected", async () => {
  const dir = await mkdtemp(join(tmpdir(), "makeskin-catalog-"));
  try {
    const catalog = JSON.parse(await (await import("node:fs/promises")).readFile(catalogPath, "utf8"));
    catalog.assets.push({ ...catalog.assets[0] });
    const file = join(dir, "catalog.json");
    await writeFile(file, JSON.stringify(catalog));
    const result = runValidator(file);
    assert.notEqual(result.status, 0);
    assert.match(result.stderr, /duplicates/);
  } finally { await rm(dir, { recursive: true, force: true }); }
});

test("unverified assets cannot be marked bundled", async () => {
  const dir = await mkdtemp(join(tmpdir(), "makeskin-catalog-"));
  try {
    const catalog = JSON.parse(await (await import("node:fs/promises")).readFile(catalogPath, "utf8"));
    catalog.assets[0].licenseStatus = "review-required";
    catalog.assets[0].distributionStatus = "bundled";
    const file = join(dir, "catalog.json");
    await writeFile(file, JSON.stringify(catalog));
    const result = runValidator(file);
    assert.notEqual(result.status, 0);
    assert.match(result.stderr, /bundled assets require verified license status/);
  } finally { await rm(dir, { recursive: true, force: true }); }
});

test("non-HTTPS asset sources are rejected", async () => {
  const dir = await mkdtemp(join(tmpdir(), "makeskin-catalog-"));
  try {
    const catalog = JSON.parse(await (await import("node:fs/promises")).readFile(catalogPath, "utf8"));
    catalog.assets[0].sourceUrl = "http://example.com/asset.zip";
    const file = join(dir, "catalog.json");
    await writeFile(file, JSON.stringify(catalog));
    const result = runValidator(file);
    assert.notEqual(result.status, 0);
    assert.match(result.stderr, /must use HTTPS/);
  } finally { await rm(dir, { recursive: true, force: true }); }
});
