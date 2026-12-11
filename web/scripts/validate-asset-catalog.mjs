import { readFile } from "node:fs/promises";
import { resolve } from "node:path";

const catalogPath = resolve(process.argv[2] ?? "public/library/catalog.json");
const catalog = JSON.parse(await readFile(catalogPath, "utf8"));
const errors = [];
if (catalog.schemaVersion !== 1) errors.push("schemaVersion must be 1");
if (!Array.isArray(catalog.assets)) errors.push("assets must be an array");
const ids = new Set();
for (const [index, asset] of (catalog.assets ?? []).entries()) {
  const at = `assets[${index}]`;
  for (const key of ["id", "name", "publisher", "kind", "license", "compatibility", "size", "sourceUrl", "projectUrl", "description"]) {
    if (typeof asset[key] !== "string" || !asset[key].trim()) errors.push(`${at}.${key} must be a non-empty string`);
  }
  if (ids.has(asset.id)) errors.push(`${at}.id duplicates ${asset.id}`);
  ids.add(asset.id);
  if (!Array.isArray(asset.categories) || asset.categories.length === 0) errors.push(`${at}.categories must be a non-empty array`);
  if (!["verified", "review-required"].includes(asset.licenseStatus)) errors.push(`${at}.licenseStatus is invalid`);
  if (!["bundled", "source-available", "review-required"].includes(asset.distributionStatus)) errors.push(`${at}.distributionStatus is invalid`);
  if (asset.distributionStatus === "bundled" && asset.licenseStatus !== "verified") errors.push(`${at}: bundled assets require verified license status`);
  for (const key of ["sourceUrl", "projectUrl"]) {
    try {
      if (new URL(asset[key]).protocol !== "https:") errors.push(`${at}.${key} must use HTTPS`);
    } catch { errors.push(`${at}.${key} must be a valid URL`); }
  }
}
if (errors.length) {
  console.error("Asset catalog validation failed:");
  for (const error of errors) console.error(` - ${error}`);
  process.exitCode = 1;
} else {
  console.log(`Asset catalog valid: ${catalog.assets.length} entries, ${ids.size} unique IDs.`);
}
