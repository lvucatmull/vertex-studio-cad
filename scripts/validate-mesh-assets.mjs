#!/usr/bin/env node

import { readFile } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const assetDirectory = path.join(root, "public", "assets", "meshes");
const manifest = JSON.parse(await readFile(path.join(assetDirectory, "manifest.json"), "utf8"));

function readGlb(buffer) {
  if (buffer.toString("ascii", 0, 4) !== "glTF") throw new Error("Invalid GLB magic");
  if (buffer.readUInt32LE(4) !== 2) throw new Error("Only glTF 2.0 is supported");
  if (buffer.readUInt32LE(8) !== buffer.byteLength) throw new Error("GLB byte length mismatch");
  const jsonLength = buffer.readUInt32LE(12);
  const jsonType = buffer.readUInt32LE(16);
  if (jsonType !== 0x4e4f534a) throw new Error("First GLB chunk is not JSON");
  const gltf = JSON.parse(buffer.toString("utf8", 20, 20 + jsonLength).trim());
  const binaryHeaderOffset = 20 + jsonLength;
  if (binaryHeaderOffset + 8 > buffer.byteLength) throw new Error("GLB has no binary chunk");
  const binaryLength = buffer.readUInt32LE(binaryHeaderOffset);
  const binaryType = buffer.readUInt32LE(binaryHeaderOffset + 4);
  if (binaryType !== 0x004e4942) throw new Error("Second GLB chunk is not binary");
  const binaryOffset = binaryHeaderOffset + 8;
  return { gltf, binary: buffer.subarray(binaryOffset, binaryOffset + binaryLength) };
}

const componentsPerType = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT2: 4, MAT3: 9, MAT4: 16 };
const componentBytes = { 5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4 };

function readComponent(binary, offset, componentType, normalized) {
  let value;
  if (componentType === 5120) value = binary.readInt8(offset);
  else if (componentType === 5121) value = binary.readUInt8(offset);
  else if (componentType === 5122) value = binary.readInt16LE(offset);
  else if (componentType === 5123) value = binary.readUInt16LE(offset);
  else if (componentType === 5125) value = binary.readUInt32LE(offset);
  else if (componentType === 5126) return binary.readFloatLE(offset);
  else throw new Error(`Unsupported accessor component type ${componentType}`);
  if (!normalized) return value;
  if (componentType === 5120) return Math.max(value / 127, -1);
  if (componentType === 5121) return value / 255;
  if (componentType === 5122) return Math.max(value / 32767, -1);
  if (componentType === 5123) return value / 65535;
  if (componentType === 5125) return value / 4294967295;
  return value;
}

function readAccessor(gltf, binary, accessorIndex) {
  const accessor = gltf.accessors?.[accessorIndex];
  if (!accessor || accessor.bufferView === undefined) throw new Error(`Accessor ${accessorIndex} has no buffer view`);
  const view = gltf.bufferViews?.[accessor.bufferView];
  if (!view) throw new Error(`Accessor ${accessorIndex} references a missing buffer view`);
  const componentCount = componentsPerType[accessor.type];
  const byteSize = componentBytes[accessor.componentType];
  if (!componentCount || !byteSize) throw new Error(`Accessor ${accessorIndex} has an unsupported layout`);
  const stride = view.byteStride ?? componentCount * byteSize;
  const baseOffset = (view.byteOffset ?? 0) + (accessor.byteOffset ?? 0);
  return Array.from({ length: accessor.count }, (_, elementIndex) =>
    Array.from({ length: componentCount }, (_, componentIndex) =>
      readComponent(binary, baseOffset + elementIndex * stride + componentIndex * byteSize, accessor.componentType, accessor.normalized),
    ),
  );
}

for (const asset of manifest.assets) {
  const filePath = path.join(root, "public", asset.file);
  const buffer = await readFile(filePath);
  const { gltf, binary } = readGlb(buffer);
  const nodeNames = new Set((gltf.nodes ?? []).map((node) => node.name));
  for (const joint of asset.joints) {
    if (!nodeNames.has(joint)) throw new Error(`${asset.id}: missing joint ${joint}`);
  }
  const clipNames = new Set((gltf.animations ?? []).map((animation) => animation.name));
  for (const clip of asset.animationClips) {
    if (!clipNames.has(clip)) throw new Error(`${asset.id}: missing animation ${clip}`);
  }
  if ((gltf.meshes?.length ?? 0) === 0) throw new Error(`${asset.id}: no meshes found`);
  if ((gltf.skins?.length ?? 0) === 0) throw new Error(`${asset.id}: no glTF skins found`);

  const skinnedMeshIndices = new Set(
    (gltf.nodes ?? []).filter((node) => node.mesh !== undefined && node.skin !== undefined).map((node) => node.mesh),
  );
  let weightedVertices = 0;
  let primitiveCount = 0;
  for (let meshIndex = 0; meshIndex < gltf.meshes.length; meshIndex += 1) {
    const mesh = gltf.meshes[meshIndex];
    if (!skinnedMeshIndices.has(meshIndex)) throw new Error(`${asset.id}: mesh ${mesh.name ?? meshIndex} has no skinned node`);
    for (const primitive of mesh.primitives ?? []) {
      primitiveCount += 1;
      const positionIndex = primitive.attributes?.POSITION;
      const jointIndex = primitive.attributes?.JOINTS_0;
      const weightIndex = primitive.attributes?.WEIGHTS_0;
      if (positionIndex === undefined || jointIndex === undefined || weightIndex === undefined) {
        throw new Error(`${asset.id}: primitive ${primitiveCount} is missing POSITION, JOINTS_0, or WEIGHTS_0`);
      }
      const positionCount = gltf.accessors[positionIndex].count;
      const joints = readAccessor(gltf, binary, jointIndex);
      const weights = readAccessor(gltf, binary, weightIndex);
      if (joints.length !== positionCount || weights.length !== positionCount) {
        throw new Error(`${asset.id}: skin accessor count differs from POSITION count`);
      }
      for (let vertexIndex = 0; vertexIndex < weights.length; vertexIndex += 1) {
        const weightSum = weights[vertexIndex].reduce((sum, value) => sum + value, 0);
        if (Math.abs(weightSum - 1) > 0.0001) {
          throw new Error(`${asset.id}: vertex ${weightedVertices + vertexIndex} has weight sum ${weightSum}`);
        }
        if (!joints[vertexIndex].some((joint) => Number.isInteger(joint) && joint >= 0)) {
          throw new Error(`${asset.id}: vertex ${weightedVertices + vertexIndex} has invalid joint indices`);
        }
      }
      weightedVertices += positionCount;
    }
  }
  if (asset.rigging?.allVerticesWeighted !== true) throw new Error(`${asset.id}: manifest does not promise complete skinning`);
  if (asset.rigging.weightedMeshCount !== gltf.meshes.length) throw new Error(`${asset.id}: manifest weighted mesh count is stale`);
  console.log(
    `${asset.id}: ${gltf.meshes.length} skinned meshes, ${gltf.skins.length} skins, ` +
    `${asset.rigging.jointCount} rig points, ${weightedVertices} weighted vertices, ${(gltf.animations?.length ?? 0)} animation`,
  );
}
