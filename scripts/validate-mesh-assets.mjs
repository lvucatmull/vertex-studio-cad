#!/usr/bin/env node

import { readFile } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const assetDirectory = path.join(root, "public", "assets", "meshes");
const manifest = JSON.parse(await readFile(path.join(assetDirectory, "manifest.json"), "utf8"));

function readGlbJson(buffer) {
  if (buffer.toString("ascii", 0, 4) !== "glTF") throw new Error("Invalid GLB magic");
  if (buffer.readUInt32LE(4) !== 2) throw new Error("Only glTF 2.0 is supported");
  if (buffer.readUInt32LE(8) !== buffer.byteLength) throw new Error("GLB byte length mismatch");
  const jsonLength = buffer.readUInt32LE(12);
  const jsonType = buffer.readUInt32LE(16);
  if (jsonType !== 0x4e4f534a) throw new Error("First GLB chunk is not JSON");
  return JSON.parse(buffer.toString("utf8", 20, 20 + jsonLength).trim());
}

for (const asset of manifest.assets) {
  const filePath = path.join(root, "public", asset.file);
  const buffer = await readFile(filePath);
  const gltf = readGlbJson(buffer);
  const nodeNames = new Set((gltf.nodes ?? []).map((node) => node.name));
  for (const joint of asset.joints) {
    if (!nodeNames.has(joint)) throw new Error(`${asset.id}: missing joint ${joint}`);
  }
  const clipNames = new Set((gltf.animations ?? []).map((animation) => animation.name));
  for (const clip of asset.animationClips) {
    if (!clipNames.has(clip)) throw new Error(`${asset.id}: missing animation ${clip}`);
  }
  if ((gltf.meshes?.length ?? 0) === 0) throw new Error(`${asset.id}: no meshes found`);
  console.log(`${asset.id}: ${gltf.meshes.length} meshes, ${gltf.nodes.length} nodes, ${gltf.animations.length} animation`);
}
