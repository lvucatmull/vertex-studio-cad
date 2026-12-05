#!/usr/bin/env node

import * as THREE from "three";
import { GLTFExporter } from "three/addons/exporters/GLTFExporter.js";
import { FontLoader } from "three/addons/loaders/FontLoader.js";
import { TextGeometry } from "three/addons/geometries/TextGeometry.js";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { readFile, mkdir, writeFile } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

class NodeFileReader {
  readAsArrayBuffer(blob) {
    blob.arrayBuffer().then((result) => {
      this.result = result;
      this.onloadend?.({ target: this });
    });
  }

  readAsDataURL(blob) {
    blob.arrayBuffer().then((buffer) => {
      this.result = `data:${blob.type};base64,${Buffer.from(buffer).toString("base64")}`;
      this.onloadend?.({ target: this });
    });
  }
}

globalThis.FileReader ??= NodeFileReader;

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const outputDirectory = path.join(root, "public", "assets", "meshes");

const materials = {
  shell: new THREE.MeshStandardMaterial({ name: "Shell_Satin", color: 0x8d9298, metalness: 0.78, roughness: 0.34 }),
  shellLight: new THREE.MeshStandardMaterial({ name: "Shell_Light", color: 0xc0c4c8, metalness: 0.7, roughness: 0.3 }),
  frame: new THREE.MeshStandardMaterial({ name: "Frame_Dark", color: 0x3c4147, metalness: 0.72, roughness: 0.4 }),
  joint: new THREE.MeshStandardMaterial({ name: "Joint_Black", color: 0x20252a, metalness: 0.58, roughness: 0.32 }),
  bearing: new THREE.MeshStandardMaterial({ name: "Bearing_Steel", color: 0xadb3b8, metalness: 0.92, roughness: 0.2 }),
  rubber: new THREE.MeshStandardMaterial({ name: "Rubber", color: 0x181b1e, metalness: 0.05, roughness: 0.78 }),
  sensor: new THREE.MeshStandardMaterial({ name: "Sensor_Glass", color: 0x243844, metalness: 0.28, roughness: 0.18 }),
  accent: new THREE.MeshStandardMaterial({ name: "Rig_Accent", color: 0x356fa4, metalness: 0.55, roughness: 0.3 }),
};

function mesh(name, geometry, material, { position, rotation, scale } = {}) {
  const result = new THREE.Mesh(geometry, material);
  result.name = name;
  if (position) result.position.set(...position);
  if (rotation) result.rotation.set(...rotation);
  if (scale) result.scale.set(...scale);
  result.castShadow = true;
  result.receiveShadow = true;
  return result;
}

function roundedBox(name, size, radius, material, options) {
  return mesh(name, new RoundedBoxGeometry(size[0], size[1], size[2], 4, radius), material, options);
}

function cylinder(name, radius, depth, material, { axis = "y", ...options } = {}) {
  const result = mesh(name, new THREE.CylinderGeometry(radius, radius, depth, 32, 1, false), material, options);
  if (axis === "x") result.rotation.z += Math.PI / 2;
  if (axis === "z") result.rotation.x += Math.PI / 2;
  return result;
}

function torus(name, radius, tube, material, { axis = "z", ...options } = {}) {
  const result = mesh(name, new THREE.TorusGeometry(radius, tube, 12, 40), material, options);
  if (axis === "y") result.rotation.x += Math.PI / 2;
  if (axis === "x") result.rotation.y += Math.PI / 2;
  return result;
}

function jointGroup(name, axis, limits) {
  const group = new THREE.Bone();
  group.name = name;
  group.userData = {
    nodeType: "joint",
    rigPointId: name,
    displayRadius: 0.08,
    axis,
    limitsDeg: { min: limits[0], max: limits[1] },
    riggable: true,
  };
  return group;
}

function addRigidSkinning(scene, rootBone) {
  scene.updateMatrixWorld(true);
  const bones = [];
  rootBone.traverse((node) => {
    if (node.isBone) bones.push(node);
  });
  const boneIndices = new Map(bones.map((bone, index) => [bone.uuid, index]));
  const skeleton = new THREE.Skeleton(bones);
  skeleton.calculateInverses();

  const sourceMeshes = [];
  scene.traverse((node) => {
    if (node.isMesh && !node.isSkinnedMesh) sourceMeshes.push(node);
  });

  const geometryRoot = new THREE.Group();
  geometryRoot.name = `${rootBone.name}_Skinned_Geometry`;
  geometryRoot.userData = {
    nodeType: "skin-container",
    skinMethod: "rigid-mechanical",
    allVerticesWeighted: true,
  };
  scene.add(geometryRoot);

  for (const sourceMesh of sourceMeshes) {
    let owner = sourceMesh.parent;
    while (owner && !owner.isBone) owner = owner.parent;
    owner ??= rootBone;
    const ownerIndex = boneIndices.get(owner.uuid);
    if (ownerIndex === undefined) throw new Error(`${sourceMesh.name}: no owning rig point`);

    const geometry = sourceMesh.geometry.clone();
    geometry.applyMatrix4(sourceMesh.matrixWorld);
    const vertexCount = geometry.getAttribute("position").count;
    const skinIndices = new Uint16Array(vertexCount * 4);
    const skinWeights = new Float32Array(vertexCount * 4);
    for (let vertex = 0; vertex < vertexCount; vertex += 1) {
      skinIndices[vertex * 4] = ownerIndex;
      skinWeights[vertex * 4] = 1;
    }
    geometry.setAttribute("skinIndex", new THREE.Uint16BufferAttribute(skinIndices, 4));
    geometry.setAttribute("skinWeight", new THREE.Float32BufferAttribute(skinWeights, 4));

    const skinnedMesh = new THREE.SkinnedMesh(geometry, sourceMesh.material);
    skinnedMesh.name = sourceMesh.name;
    skinnedMesh.userData = {
      ...sourceMesh.userData,
      owningRigPoint: owner.name,
      skinMethod: "rigid-mechanical",
      weightedVertexCount: vertexCount,
    };
    skinnedMesh.castShadow = sourceMesh.castShadow;
    skinnedMesh.receiveShadow = sourceMesh.receiveShadow;
    skinnedMesh.bind(skeleton, new THREE.Matrix4());
    geometryRoot.add(skinnedMesh);
    sourceMesh.removeFromParent();
  }

  scene.updateMatrixWorld(true);
  return { jointCount: bones.length, weightedMeshCount: sourceMeshes.length };
}

function addJointHousing(parent, name, radius = 0.25, width = 0.22, axis = "z") {
  parent.add(cylinder(`${name}_Housing`, radius, width, materials.frame, { axis }));
  parent.add(cylinder(`${name}_Bearing`, radius * 0.72, width + 0.025, materials.bearing, { axis }));
  parent.add(cylinder(`${name}_Cap`, radius * 0.38, width + 0.045, materials.joint, { axis }));
  parent.add(torus(`${name}_Retainer`, radius * 0.78, radius * 0.055, materials.shellLight, { axis }));
}

function addFastenerRing(parent, prefix, radius, count, zOffset, boltRadius = 0.025) {
  for (let index = 0; index < count; index += 1) {
    const angle = (index / count) * Math.PI * 2;
    parent.add(cylinder(`${prefix}_Bolt_${String(index + 1).padStart(2, "0")}`, boltRadius, 0.035, materials.joint, {
      axis: "z",
      position: [Math.cos(angle) * radius, Math.sin(angle) * radius, zOffset],
    }));
  }
}

function addArmLink(parent, prefix, length, width, depth) {
  parent.add(roundedBox(`${prefix}_Main_Link`, [width, length, depth], Math.min(width, depth) * 0.2, materials.shell, {
    position: [0, length / 2, 0],
  }));
  parent.add(roundedBox(`${prefix}_Inset`, [width * 0.52, length * 0.67, depth + 0.018], Math.min(width, depth) * 0.14, materials.frame, {
    position: [0, length * 0.53, 0],
  }));
  parent.add(roundedBox(`${prefix}_Spine`, [width * 0.12, length * 0.64, depth + 0.035], width * 0.04, materials.bearing, {
    position: [0, length * 0.52, 0],
  }));
}

function quaternionTrack(nodeName, axis, times, angles) {
  const values = [];
  for (const angle of angles) {
    values.push(...new THREE.Quaternion().setFromAxisAngle(axis, angle).toArray());
  }
  return new THREE.QuaternionKeyframeTrack(`${nodeName}.quaternion`, times, values);
}

function createRobotArm() {
  const scene = new THREE.Scene();
  scene.name = "Industrial_Robot_Arm_Asset";

  const rootNode = new THREE.Bone();
  rootNode.name = "RobotArm_Assembly";
  rootNode.userData = { assetId: "robot-arm-v1", nodeType: "joint", rigPointId: "RobotArm_Assembly", units: "meter", upAxis: "Y", kind: "skinned-articulated-assembly" };
  scene.add(rootNode);

  rootNode.add(roundedBox("Base_Plate", [1.05, 0.16, 0.9], 0.08, materials.frame, { position: [0, 0.08, 0] }));
  rootNode.add(roundedBox("Base_Pedestal", [0.76, 0.24, 0.62], 0.07, materials.shell, { position: [0, 0.27, 0] }));
  rootNode.add(cylinder("Base_Rotary_Ring", 0.38, 0.16, materials.bearing, { position: [0, 0.46, 0] }));
  rootNode.add(torus("Base_Seal", 0.34, 0.035, materials.rubber, { axis: "y", position: [0, 0.55, 0] }));

  const baseYaw = jointGroup("Base_Yaw_JNT", "Y", [-170, 170]);
  baseYaw.position.y = 0.55;
  rootNode.add(baseYaw);
  baseYaw.add(roundedBox("Base_Turret", [0.72, 0.47, 0.58], 0.09, materials.shell, { position: [0, 0.2, 0] }));

  const shoulder = jointGroup("Shoulder_JNT", "Z", [-120, 95]);
  shoulder.position.set(0, 0.42, 0);
  shoulder.rotation.z = -0.52;
  baseYaw.add(shoulder);
  addJointHousing(shoulder, "Shoulder", 0.31, 0.43, "z");
  addFastenerRing(shoulder, "Shoulder", 0.235, 8, 0.235);
  addArmLink(shoulder, "UpperArm", 1.42, 0.45, 0.36);

  const elbow = jointGroup("Elbow_JNT", "Z", [-135, 135]);
  elbow.position.y = 1.42;
  elbow.rotation.z = 1.05;
  shoulder.add(elbow);
  addJointHousing(elbow, "Elbow", 0.28, 0.39, "z");
  addFastenerRing(elbow, "Elbow", 0.205, 8, 0.215);
  addArmLink(elbow, "Forearm", 1.24, 0.38, 0.31);

  const wristPitch = jointGroup("Wrist_Pitch_JNT", "Z", [-120, 120]);
  wristPitch.position.y = 1.24;
  wristPitch.rotation.z = -0.62;
  elbow.add(wristPitch);
  addJointHousing(wristPitch, "WristPitch", 0.23, 0.33, "z");
  wristPitch.add(roundedBox("Wrist_Link", [0.31, 0.56, 0.29], 0.07, materials.shell, { position: [0, 0.3, 0] }));

  const wristRoll = jointGroup("Wrist_Roll_JNT", "Y", [-180, 180]);
  wristRoll.position.y = 0.58;
  wristPitch.add(wristRoll);
  wristRoll.add(cylinder("Wrist_Roll_Housing", 0.2, 0.38, materials.frame));
  wristRoll.add(cylinder("Wrist_Roll_Bearing", 0.145, 0.41, materials.bearing));
  wristRoll.add(roundedBox("Gripper_Palm", [0.66, 0.2, 0.38], 0.06, materials.shell, { position: [0, 0.2, 0] }));

  const leftFinger = jointGroup("Left_Gripper_JNT", "Z", [0, 38]);
  leftFinger.position.set(-0.25, 0.28, 0);
  leftFinger.rotation.z = 0.18;
  wristRoll.add(leftFinger);
  addArmLink(leftFinger, "LeftFinger", 0.5, 0.13, 0.16);
  leftFinger.add(roundedBox("Left_Finger_Pad", [0.18, 0.2, 0.2], 0.035, materials.rubber, { position: [0.05, 0.53, 0] }));

  const rightFinger = jointGroup("Right_Gripper_JNT", "Z", [-38, 0]);
  rightFinger.position.set(0.25, 0.28, 0);
  rightFinger.rotation.z = -0.18;
  wristRoll.add(rightFinger);
  addArmLink(rightFinger, "RightFinger", 0.5, 0.13, 0.16);
  rightFinger.add(roundedBox("Right_Finger_Pad", [0.18, 0.2, 0.2], 0.035, materials.rubber, { position: [-0.05, 0.53, 0] }));

  const times = [0, 1, 2, 3, 4];
  const clip = new THREE.AnimationClip("RobotArm_Demo", 4, [
    quaternionTrack("Base_Yaw_JNT", new THREE.Vector3(0, 1, 0), times, [-0.35, 0, 0.35, 0, -0.35]),
    quaternionTrack("Shoulder_JNT", new THREE.Vector3(0, 0, 1), times, [-0.52, -0.35, -0.2, -0.35, -0.52]),
    quaternionTrack("Elbow_JNT", new THREE.Vector3(0, 0, 1), times, [1.05, 0.85, 0.65, 0.85, 1.05]),
    quaternionTrack("Wrist_Pitch_JNT", new THREE.Vector3(0, 0, 1), times, [-0.62, -0.2, 0.25, -0.2, -0.62]),
    quaternionTrack("Left_Gripper_JNT", new THREE.Vector3(0, 0, 1), times, [0.18, 0.35, 0.05, 0.35, 0.18]),
    quaternionTrack("Right_Gripper_JNT", new THREE.Vector3(0, 0, 1), times, [-0.18, -0.35, -0.05, -0.35, -0.18]),
  ]);

  return { scene, animations: [clip], rigging: addRigidSkinning(scene, rootNode) };
}

function addLeg(body, prefix, x, z, front, phase) {
  const side = x < 0 ? -1 : 1;
  const hip = jointGroup(`${prefix}_Hip_JNT`, "X", [-55, 55]);
  hip.position.set(x, -0.08, z);
  hip.rotation.x = front ? -0.28 : 0.28;
  body.add(hip);
  addJointHousing(hip, `${prefix}_Hip`, 0.23, 0.2, "x");

  hip.add(roundedBox(`${prefix}_UpperLeg`, [0.25, 0.68, 0.29], 0.07, materials.shell, {
    position: [side * 0.045, -0.38, front ? 0.05 : -0.05],
    rotation: [0, 0, side * 0.05],
  }));
  hip.add(roundedBox(`${prefix}_UpperLeg_Inset`, [0.13, 0.43, 0.31], 0.045, materials.frame, {
    position: [side * 0.052, -0.37, front ? 0.06 : -0.06],
  }));

  const knee = jointGroup(`${prefix}_Knee_JNT`, "X", [5, 135]);
  knee.position.set(side * 0.045, -0.72, front ? 0.08 : -0.08);
  knee.rotation.x = front ? 0.78 : -0.78;
  hip.add(knee);
  addJointHousing(knee, `${prefix}_Knee`, 0.19, 0.18, "x");
  knee.add(roundedBox(`${prefix}_LowerLeg`, [0.2, 0.62, 0.22], 0.055, materials.shellLight, { position: [0, -0.34, 0] }));
  knee.add(roundedBox(`${prefix}_LowerLeg_Spine`, [0.09, 0.46, 0.245], 0.03, materials.frame, { position: [0, -0.34, 0] }));

  const ankle = jointGroup(`${prefix}_Ankle_JNT`, "X", [-45, 45]);
  ankle.position.y = -0.65;
  ankle.rotation.x = front ? -0.42 : 0.42;
  knee.add(ankle);
  addJointHousing(ankle, `${prefix}_Ankle`, 0.13, 0.16, "x");
  ankle.add(roundedBox(`${prefix}_Foot`, [0.34, 0.12, 0.42], 0.055, materials.rubber, {
    position: [0, -0.12, front ? 0.11 : -0.11],
  }));
  ankle.add(roundedBox(`${prefix}_Toe_Plate`, [0.28, 0.055, 0.28], 0.025, materials.bearing, {
    position: [0, -0.19, front ? 0.18 : -0.18],
  }));

  const times = [0, 0.5, 1, 1.5, 2];
  const swing = phase ? [0.38, 0, -0.38, 0, 0.38] : [-0.38, 0, 0.38, 0, -0.38];
  const kneeAngles = phase ? [0.55, 0.95, 0.65, 0.82, 0.55] : [0.65, 0.82, 0.55, 0.95, 0.65];
  return [
    quaternionTrack(hip.name, new THREE.Vector3(1, 0, 0), times, swing),
    quaternionTrack(knee.name, new THREE.Vector3(1, 0, 0), times, kneeAngles.map((angle) => front ? angle : -angle)),
  ];
}

function createQuadruped() {
  const scene = new THREE.Scene();
  scene.name = "Quadruped_Robot_Asset";

  const rootNode = new THREE.Bone();
  rootNode.name = "Quadruped_Assembly";
  rootNode.userData = { assetId: "quadruped-v1", nodeType: "joint", rigPointId: "Quadruped_Assembly", units: "meter", upAxis: "Y", kind: "skinned-articulated-assembly" };
  scene.add(rootNode);

  const body = new THREE.Bone();
  body.name = "Body_Root";
  body.userData = { nodeType: "joint", rigPointId: "Body_Root", displayRadius: 0.1, riggable: true };
  body.position.y = 1.42;
  rootNode.add(body);

  body.add(roundedBox("Body_Frame", [1.28, 0.54, 2.25], 0.18, materials.frame));
  body.add(roundedBox("Body_Shell", [1.38, 0.6, 1.82], 0.22, materials.shell, { position: [0, 0.04, 0] }));
  body.add(roundedBox("Top_Service_Panel", [0.92, 0.12, 1.38], 0.08, materials.shellLight, { position: [0, 0.35, 0] }));
  body.add(roundedBox("Front_Sensor_Block", [0.82, 0.42, 0.34], 0.11, materials.frame, { position: [0, 0.02, 1.1] }));
  body.add(roundedBox("Front_Sensor_Glass", [0.52, 0.18, 0.07], 0.035, materials.sensor, { position: [0, 0.06, 1.29] }));
  body.add(roundedBox("Rear_Power_Module", [0.82, 0.42, 0.34], 0.1, materials.frame, { position: [0, 0.02, -1.1] }));

  for (const x of [-0.7, 0.7]) {
    for (const z of [-0.78, 0.78]) {
      body.add(cylinder(`Hip_Drive_${x}_${z}`, 0.25, 0.17, materials.bearing, { axis: "x", position: [x, -0.06, z] }));
      body.add(cylinder(`Hip_Cap_${x}_${z}`, 0.14, 0.2, materials.joint, { axis: "x", position: [x, -0.06, z] }));
    }
  }

  for (let index = 0; index < 5; index += 1) {
    body.add(roundedBox(`Top_Vent_${index + 1}`, [0.055, 0.025, 0.52], 0.014, materials.joint, {
      position: [-0.25 + index * 0.125, 0.42, -0.08],
    }));
  }

  const tracks = [
    ...addLeg(body, "FrontLeft", -0.69, 0.8, true, false),
    ...addLeg(body, "FrontRight", 0.69, 0.8, true, true),
    ...addLeg(body, "RearLeft", -0.69, -0.8, false, true),
    ...addLeg(body, "RearRight", 0.69, -0.8, false, false),
  ];

  const bodyTimes = [0, 0.5, 1, 1.5, 2];
  tracks.push(new THREE.VectorKeyframeTrack("Body_Root.position", bodyTimes, [
    0, 1.42, 0,
    0, 1.46, 0.04,
    0, 1.42, 0.08,
    0, 1.46, 0.12,
    0, 1.42, 0.16,
  ]));

  return {
    scene,
    animations: [new THREE.AnimationClip("Quadruped_Walk", 2, tracks)],
    rigging: addRigidSkinning(scene, rootNode),
  };
}

function createHumanoid() {
  const scene=new THREE.Scene(), root=jointGroup("Hips_JNT","y",[-180,180]);root.position.y=1.05;scene.add(root);
  const bone=(parent,name,p)=>{const b=jointGroup(name+"_JNT","z",[-160,160]);b.position.set(...p);parent.add(b);return b;};
  const cloth=new THREE.MeshStandardMaterial({color:0x558fa9,roughness:.8}),skin=new THREE.MeshStandardMaterial({color:0xe4b797,roughness:.85});
  const part=(b,name,size,p,mat=cloth)=>b.add(roundedBox(name,size,.055,mat,{position:p}));
  part(root,"Pelvis",[.42,.25,.26],[0,0,0]);
  const spine=bone(root,"Spine",[0,.18,0]);part(spine,"Shirt",[.5,.52,.28],[0,.23,0]);
  const head=bone(spine,"Head",[0,.59,0]);part(head,"Head",[.3,.36,.29],[0,.13,0],skin);
  for(const side of [-1,1]){
    const n=side<0?"Left":"Right", arm=bone(spine,n+"Shoulder",[side*.3,.43,0]);
    part(arm,n+"UpperArm",[.2,.4,.2],[0,-.18,0]);
    const elbow=bone(arm,n+"Elbow",[0,-.4,0]);part(elbow,n+"Forearm",[.16,.34,.17],[0,-.15,0],skin);
    const hand=bone(elbow,n+"Wrist",[0,-.34,0]);part(hand,n+"Hand",[.16,.2,.1],[0,-.08,0],skin);
    const hip=bone(root,n+"Hip",[side*.15,-.12,0]);part(hip,n+"Thigh",[.23,.43,.24],[0,-.2,0],materials.frame);
    const knee=bone(hip,n+"Knee",[0,-.43,0]);part(knee,n+"Shin",[.19,.4,.2],[0,-.18,0],materials.frame);
    const foot=bone(knee,n+"Ankle",[0,-.4,0]);part(foot,n+"Shoe",[.23,.14,.38],[0,-.03,.09],materials.rubber);
  }
  return {scene,animations:[],rigging:addRigidSkinning(scene,root)};
}


async function createLampStage(){
  const scene=new THREE.Scene(),root=jointGroup("Stage_JNT","y",[-180,180]);scene.add(root);
  const bone=(p,n,pos)=>{const b=jointGroup(n,"z",[-160,160]);b.position.set(...pos);p.add(b);return b;};
  const lamp=bone(root,"LampRoot_JNT",[-6,0,0]);
  lamp.add(cylinder("Weighted circular foot",.46,.14,materials.shellLight,{position:[0,.07,0]}));
  const lower=bone(lamp,"LowerArm_JNT",[0,.18,0]);
  const bar=(p,a,b,r=.055)=>{const d=new THREE.Vector3(...b).sub(new THREE.Vector3(...a)),m=mesh("Parallel arm",new THREE.CylinderGeometry(r,r,d.length(),12),materials.shellLight);m.position.copy(new THREE.Vector3(...a).add(new THREE.Vector3(...b)).multiplyScalar(.5));m.quaternion.setFromUnitVectors(new THREE.Vector3(0,1,0),d.normalize());p.add(m);};
  for(const z of [-.14,.14])bar(lower,[0,0,z],[-.55,.92,z]);
  const elbow=bone(lower,"Elbow_JNT",[-.55,.92,0]);
  elbow.add(cylinder("Elbow bearing",.13,.4,materials.bearing,{axis:"z"}));
  lower.add(cylinder("Foot hinge",.13,.4,materials.bearing,{axis:"z"}));
  for(const z of [-.14,.14])bar(elbow,[0,0,z],[.75,.83,z]);
  const shade=bone(elbow,"Shade_JNT",[.75,.83,0]);
  shade.add(cylinder("Head hinge",.12,.4,materials.bearing,{axis:"z"}));
  const hood=mesh("Open bell shade",new THREE.CylinderGeometry(.17,.48,.56,96,4,true),materials.shellLight,{position:[.18,-.15,0],rotation:[0,0,.65]});shade.add(hood);
  shade.add(mesh("Bulb",new THREE.SphereGeometry(.16,32,24),materials.shellLight,{position:[.31,-.36,0]}));
  const font=new FontLoader().parse(JSON.parse(await readFile(path.join(rootDirectoryForFont(),"public/assets/fonts/optimer_bold.typeface.json"),"utf8")));
  for(const [i,ch] of [..."PIXAR"].entries()){
    const b=bone(root,"Letter_"+ch+"_JNT",[-3+i*1.8,0,-.35]);
    const g=new TextGeometry(ch,{font,size:1.65,depth:.24,curveSegments:16,bevelEnabled:true,bevelThickness:.015,bevelSize:.012,bevelSegments:3});g.computeBoundingBox();const sy=1.72/(g.boundingBox.max.y-g.boundingBox.min.y);g.scale(1,sy,1);g.translate(0,-g.boundingBox.min.y*sy,0);g.computeBoundingBox();g.translate(-(g.boundingBox.max.x+g.boundingBox.min.x)/2,0,0);
    b.add(mesh("Extruded "+ch,g,materials.frame));
  }
  return {scene,animations:[],rigging:addRigidSkinning(scene,root)};
}
function rootDirectoryForFont(){return root;}

async function exportGlb(fileName, source) {
  source.scene.updateMatrixWorld(true);
  const exporter = new GLTFExporter();
  const result = await exporter.parseAsync(source.scene, {
    binary: true,
    animations: source.animations,
    onlyVisible: true,
    truncateDrawRange: true,
  });
  await writeFile(path.join(outputDirectory, fileName), new Uint8Array(result));
}

await mkdir(outputDirectory, { recursive: true });

const lampStage=await createLampStage();
await exportGlb("lamp-stage-rigged.glb",lampStage);
const humanoid = createHumanoid();
const robotArm = createRobotArm();
const quadruped = createQuadruped();

await Promise.all([
  exportGlb("portfolio-human-rigged.glb", humanoid),
  exportGlb("industrial-robot-arm-rigged.glb", robotArm),
  exportGlb("quadruped-robot-rigged.glb", quadruped),
]);

const manifest = {
  generatedAt: "2026-08-27",
  license: "Original portfolio assets; reusable within this project",
  coordinateSystem: { upAxis: "Y", units: "meter" },
  assets: [
    {id:"lamp-stage-v1",label:"Articulated lamp and PIXAR stage",file:"/assets/meshes/lamp-stage-rigged.glb",license:"Original mechanical geometry; Optimer font license embedded in source JSON",animationClips:[],rootNode:"Stage_JNT",joints:["Stage_JNT","LampRoot_JNT","LowerArm_JNT","Elbow_JNT","Shade_JNT",... [..."PIXAR"].map(c=>"Letter_"+c+"_JNT")],rigging:{method:"rigid-mechanical",allVerticesWeighted:true,...lampStage.rigging}},
    {id:"human-v1",label:"Portfolio Human",file:"/assets/meshes/portfolio-human-rigged.glb",license:"CC0-1.0",animationClips:[],joints:["Hips_JNT","Spine_JNT","Head_JNT",...["Left","Right"].flatMap(s=>["Shoulder","Elbow","Wrist","Hip","Knee","Ankle"].map(j=>s+j+"_JNT"))],rootNode:"Hips_JNT",rigging:{method:"rigid-mechanical",allVerticesWeighted:true,...humanoid.rigging}},
    {
      id: "robot-arm-v1",
      label: "Industrial Robot Arm",
      file: "/assets/meshes/industrial-robot-arm-rigged.glb",
      sourceDirection: "Concept option 1",
      animationClips: ["RobotArm_Demo"],
      rootNode: "RobotArm_Assembly",
      rigging: { method: "rigid-mechanical", allVerticesWeighted: true, ...robotArm.rigging },
      joints: ["Base_Yaw_JNT", "Shoulder_JNT", "Elbow_JNT", "Wrist_Pitch_JNT", "Wrist_Roll_JNT", "Left_Gripper_JNT", "Right_Gripper_JNT"],
    },
    {
      id: "quadruped-v1",
      label: "Quadruped Robot",
      file: "/assets/meshes/quadruped-robot-rigged.glb",
      sourceDirection: "Concept option 2",
      animationClips: ["Quadruped_Walk"],
      rootNode: "Quadruped_Assembly",
      rigging: { method: "rigid-mechanical", allVerticesWeighted: true, ...quadruped.rigging },
      joints: [
        "FrontLeft_Hip_JNT", "FrontLeft_Knee_JNT", "FrontLeft_Ankle_JNT",
        "FrontRight_Hip_JNT", "FrontRight_Knee_JNT", "FrontRight_Ankle_JNT",
        "RearLeft_Hip_JNT", "RearLeft_Knee_JNT", "RearLeft_Ankle_JNT",
        "RearRight_Hip_JNT", "RearRight_Knee_JNT", "RearRight_Ankle_JNT",
      ],
    },
  ],
};

await writeFile(path.join(outputDirectory, "manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);
console.log(`Generated 4 GLB assets in ${outputDirectory}`);
