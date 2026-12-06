import { test, expect } from "@playwright/test";
import fs from "node:fs/promises";
const read = (page) =>
  page
    .locator("iframe")
    .evaluate((el) =>
      JSON.parse(
        el.contentWindow.Module.ccall("studio_state", "string", [], []),
      ),
    );
async function click(page, name) {
  const s = await read(page),
    r = s.widgets[name],
    b = await page.locator("iframe").boundingBox();
  expect(r, `widget ${name}`).toBeTruthy();
  await page.mouse.click(
    b.x + r[0] + Math.min(r[2] / 2, 45),
    b.y + r[1] + r[3] / 2,
  );
  await page
    .locator("iframe")
    .evaluate(
      (el) =>
        new Promise((resolve) =>
          el.contentWindow.requestAnimationFrame(() =>
            el.contentWindow.requestAnimationFrame(resolve),
          ),
        ),
    );
}
function ringGesture(s, axis) {
  const ring = s.screenRings[axis];
  let index = 0, best = -1;
  for (let i = 0; i < 128; i++) {
    const p = ring[i];
    const clearance = Math.min(...s.screenRings.flatMap((r,a) => a === axis ? [] : r.map(q => Math.hypot(p[0]-q[0],p[1]-q[1]))));
    if (clearance > best) { best = clearance; index = i; }
  }
  return [ring[index],ring[(index+8)%128],ring[(index+16)%128]];
}
async function field(page, name, value) {
  const state = await read(page),
    r = state.widgets[name],
    box = await page.locator("iframe").boundingBox();
  await page.mouse.click(box.x + r[0] + 12, box.y + r[1] + r[3] / 2);
  await page.keyboard.press("Control+A");
  await page.keyboard.type(String(value));
  await page.keyboard.press("Enter");
  await page
    .locator("iframe")
    .evaluate(
      (el) =>
        new Promise((resolve) =>
          el.contentWindow.requestAnimationFrame(() =>
            el.contentWindow.requestAnimationFrame(resolve),
          ),
        ),
    );
  if (name === "Current frame")
    await expect.poll(async () => (await read(page)).frame).toBe(value);
}
test("shared C++ ImGui: actual local XYZ mesh dragging before release, undo, keys, play and video", async ({
  page,
}) => {
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  // Match the native comparison canvas; the web adapter now follows actual CSS size.
  await page.setViewportSize({width:1440,height:900});
  await page.goto("/");
  await expect
    .poll(
      async () => {
        try {
          return (await read(page)).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  await click(page, "Menu Examples"); await click(page, "Menu Wave example");
  let s = await read(page);
  expect(s.model).toBe("portfolio-human-rigged");
  expect(s.evaluated[1][4]).toBe(35);
  const framebox = await page.locator("iframe").boundingBox();
  const selected = 6;
  // Click the projected rig point, not the outliner or an engine command.
  await page.mouse.click(
    framebox.x + s.screen[4][0],
    framebox.y + s.screen[4][1],
  );
  await expect.poll(async () => (await read(page)).selected).toBe(4);
  await page.mouse.click(
    framebox.x + s.screen[selected][0],
    framebox.y + s.screen[selected][1],
  );
  await expect.poll(async () => (await read(page)).selected).toBe(selected);
  const evidence = [];
  for (const mode of ["Move", "Rotate"]) {
  await click(page, mode);
  for (let axis = 0; axis < 3; axis++) {
    const before = await read(page),
      tip = before.screenAxes[selected][axis],
      point = before.screen[selected],
      len = Math.hypot(tip[0] - point[0], tip[1] - point[1]),
      dir = [(tip[0] - point[0]) / len, (tip[1] - point[1]) / len];
    const gesture = mode === "Rotate" ? ringGesture(before,axis) : [tip,[tip[0]+18*dir[0],tip[1]+18*dir[1]],[tip[0]+38*dir[0],tip[1]+38*dir[1]]];
    const x = framebox.x + gesture[0][0], y = framebox.y + gesture[0][1];
    await page.mouse.move(x, y);
    await page.mouse.down();
    await expect.poll(async () => (await read(page)).dragging).toBe(true);
    await page.mouse.move(framebox.x+gesture[1][0], framebox.y+gesture[1][1], { steps: 6 });
    await expect
      .poll(async () => JSON.stringify((await read(page)).meshProbe))
      .not.toBe(JSON.stringify(before.meshProbe));
    const first = await read(page);
    if (mode === "Rotate") {
      const u = (axis+1)%3, v = (axis+2)%3;
      const dot = (a,b) => a.reduce((s,x,i)=>s+x*b[i],0);
      expect(Math.abs(dot(before.rig[selected].axes[u],first.rig[selected].axes[u])-Math.cos(Math.PI/8))).toBeLessThan(.02);
      // Browser pointer coordinates round to CSS pixels on the projected ellipse.
      expect(Math.abs(dot(before.rig[selected].axes[v],first.rig[selected].axes[u])-Math.sin(Math.PI/8))).toBeLessThan(.02);
    } else {
      const delta = first.rig[selected].position.map((x,i)=>x-before.rig[selected].position[i]);
      const length = Math.hypot(...delta);
      expect(delta.reduce((s,x,i)=>s+x*before.rig[selected].axes[axis][i],0)/length).toBeCloseTo(1,3);
    }
    expect(first.dragging).toBe(true);
    await page.screenshot({
      path: `deliverables/web-imgui-${mode.toLowerCase()}-axis-${axis}-first.png`,
    });
    await page.mouse.move(framebox.x+gesture[2][0], framebox.y+gesture[2][1], { steps: 6 });
    await expect
      .poll(async () => JSON.stringify((await read(page)).meshProbe))
      .not.toBe(JSON.stringify(first.meshProbe));
    const second = await read(page);
    expect(second.dragging).toBe(true);
    expect(second.rig).not.toEqual(first.rig);
    await page.screenshot({
      path: `deliverables/web-imgui-${mode.toLowerCase()}-axis-${axis}-second.png`,
    });
    await page.mouse.up();
    await expect.poll(async () => (await read(page)).dragging).toBe(false);
    expect((await read(page)).meshProbe).toEqual(second.meshProbe);
    expect((await read(page)).joints).toEqual(before.joints);
    await click(page, "Undo");
    expect((await read(page)).meshProbe).toEqual(before.meshProbe);
    await click(page, "Redo");
    expect((await read(page)).meshProbe).toEqual(second.meshProbe);
    evidence.push({
      axis,
      parentWorld: before.world[1],
      before: before.meshProbe,
      first: first.meshProbe,
      second: second.meshProbe,
      beforeMouseUp: true,
      continuous: true,
      oneUndo: true,
    });
  }
  }
  await click(page, "Record pose key");
  expect((await read(page)).draftCount).toBe(0);
  const changed = await read(page);
  await field(page, "Current frame", 1);
  await expect.poll(async () => (await read(page)).frame).toBe(1);
  const rest = await read(page);
  await field(page, "Current frame", 12);
  expect((await read(page)).meshProbe).not.toEqual(rest.meshProbe);
  await click(page, "Play");
  const f = (await read(page)).frame;
  await expect
    .poll(async () => (await read(page)).frame)
    .toBeGreaterThan(f + 1);
  await click(page, "Play");
  await field(page, "Current frame", 24);
  await click(page, "Graph editor");
  await page.screenshot({ path: "deliverables/web-imgui.png" });
  let pending = page.waitForEvent("download");
  await click(page, "Save project");
  await (await pending).saveAs("deliverables/web-imgui.animation.json");
  const saved = JSON.parse(
    await fs.readFile("deliverables/web-imgui.animation.json", "utf8"),
  );
  expect(saved.joints).toEqual(changed.joints);
  await click(page, "Menu File"); await click(page, "Menu New shot");
  await page
    .frameLocator("iframe")
    .locator("#project-file")
    .setInputFiles("deliverables/web-imgui.animation.json");
  expect((await read(page)).joints).toEqual(saved.joints);
  await click(page, "Restore recovery");
  expect((await read(page)).joints).toEqual(saved.joints);
  pending = page.waitForEvent("download");
  await click(page, "Export video");
  await (await pending).saveAs("deliverables/web-imgui.webm");
  expect((await fs.stat("deliverables/web-imgui.webm")).size).toBeGreaterThan(
    3000,
  );
  await fs.writeFile(
    "deliverables/web-imgui-verification.json",
    JSON.stringify({ axes: evidence, errors }, null, 2),
  );
  expect(errors).toEqual([]);
});
test("native authored shot reopens in shared web editor with identical evaluated mesh", async ({
  page,
}) => {
  const file = "tests/fixtures/native-human.animation.json";
  test.skip(
    !(await fs.stat(file).catch(() => null)),
    "native smoke must save first",
  );
  await page.goto("/");
  await expect
    .poll(
      async () => {
        try {
          return (await read(page)).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  const saved = JSON.parse(await fs.readFile(file, "utf8"));
  await page
    .frameLocator("iframe")
    .locator("#project-file")
    .setInputFiles(file);
  await expect.poll(async () => (await read(page)).name).toBe(saved.name);
  expect((await read(page)).joints).toEqual(saved.joints);
  await field(page, "Current frame", 12);
  const s = await read(page);
  expect(s.evaluated[6][5]).not.toBe(0);
  await page.screenshot({ path: "deliverables/native-to-web.png" });
});
test("shared ImGui graph pointer retime, value edit, interpolation and undo", async ({
  page,
}) => {
  await page.goto("/");
  await expect
    .poll(
      async () => {
        try {
          return (await read(page)).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  await click(page, "Menu Examples"); await click(page, "Menu Wave example");
  await click(page, "Graph editor");
  let s = await read(page);
  const before = s.joints[6].channels[5],
    rect = s.widgets["Key 24"],
    view = await page.locator("iframe").boundingBox();
  const x = view.x + rect[0] + 7,
    y = view.y + rect[1] + 7;
  await page.mouse.move(x, y);
  await page.mouse.down();
  await page.mouse.move(x + 55, y - 12, { steps: 8 });
  await page.mouse.up();
  await expect
    .poll(async () => (await read(page)).joints[6].channels[5].keys[1].frame)
    .not.toBe(24);
  expect((await read(page)).joints[6].channels[5].keys[1].value).not.toBe(-125);
  await click(page, "Undo");
  expect((await read(page)).joints[6].channels[5]).toEqual(before);
  await click(page, "Key 24");
  await field(page, "Key frame", 30);
  await expect
    .poll(async () => (await read(page)).joints[6].channels[5].keys[1].frame)
    .toBe(30);
  await field(page, "Key value", -110);
  await expect
    .poll(async () => (await read(page)).joints[6].channels[5].keys[1].value)
    .toBe(-110);
  await click(page, "Interpolation");
  await page.keyboard.press("ArrowDown");
  await page.keyboard.press("ArrowDown");
  await page.keyboard.press("Enter");
  await expect
    .poll(async () => (await read(page)).joints[6].channels[5].keys[1].mode)
    .not.toBe("linear");
  await page.screenshot({ path: "deliverables/web-imgui-graph.png" });
});
test("robot shares the ImGui local move, rotate and scale path and opens the old project", async ({
  page,
}) => {
  await page.goto("/");
  await expect
    .poll(
      async () => {
        try {
          return (await read(page)).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  await click(page, "Base_Yaw_JNT");
  await field(page, "Rotate Y", 25);
  await click(page, "Shoulder_JNT");
  const view = await page.locator("iframe").boundingBox();
  for (const [tool, axis] of [
    ["Move", 0],
    ["Rotate", 1],
    ["Scale", 2],
  ]) {
    await click(page, tool);
    const before = await read(page),
      tip = before.screenAxes[2][axis],
      base = before.screen[2],
      len = Math.hypot(tip[0] - base[0], tip[1] - base[1]),
      dir = [(tip[0] - base[0]) / len, (tip[1] - base[1]) / len];
    const gesture = tool === "Rotate" ? ringGesture(before,axis) : [tip,[tip[0]+25*dir[0],tip[1]+25*dir[1]]];
    await page.mouse.move(view.x + gesture[0][0], view.y + gesture[0][1]);
    await page.mouse.down();
    await page.mouse.move(
      view.x + gesture[1][0],
      view.y + gesture[1][1],
      { steps: 5 },
    );
    await expect
      .poll(async () => JSON.stringify((await read(page)).meshProbe))
      .not.toBe(JSON.stringify(before.meshProbe));
    await page.mouse.up();
    await click(page, "Undo");
    expect((await read(page)).meshProbe).toEqual(before.meshProbe);
  }
  await page
    .frameLocator("iframe")
    .locator("#project-file")
    .setInputFiles("deliverables/reach-study.animation.json");
  const file = JSON.parse(
    await fs.readFile("tests/fixtures/reach-study.animation.json", "utf8"),
  );
  expect((await read(page)).joints).toEqual(file.joints);
  await page.screenshot({ path: "deliverables/web-imgui-robot.png" });
});

test("same shot mode comparison and obsolete handle exclusion", async ({page}) => {
  await page.goto("/");
  await expect.poll(async()=>{try{return (await read(page)).ready}catch{return false}}, {timeout:30000}).toBe(true);
  await page.frameLocator("iframe").locator("#project-file").setInputFiles("deliverables/web-imgui.animation.json");
  await click(page,"RightShoulder_JNT");
  await click(page,"Graph editor");
  await click(page,"Move");
  const before = await read(page);
  await page.screenshot({path:"deliverables/web-mode-move.png"});
  await click(page,"Rotate");
  await page.screenshot({path:"deliverables/web-mode-rotate.png"});
  const rotated = await read(page);
  expect(rotated.meshProbe).toEqual(before.meshProbe);
  expect(rotated.camera).toEqual(before.camera);
  await fs.writeFile("deliverables/mode-comparison-state.json",JSON.stringify({model:before.model,frame:before.frame,selected:before.selected,camera:before.camera,moveMesh:before.meshProbe,rotateMesh:rotated.meshProbe},null,2));
  const box = await page.locator("iframe").boundingBox();
  const s = await read(page);
  const tip = s.screenAxes[s.selected].find(p => Math.min(...s.screenRings.flatMap(r=>r.map(q=>Math.hypot(p[0]-q[0],p[1]-q[1]))))>12);
  expect(tip).toBeTruthy();
  await page.mouse.move(box.x+tip[0],box.y+tip[1]);
  await page.mouse.down();
  await page.waitForTimeout(100);
  expect((await read(page)).dragging).toBe(false);
  await page.mouse.up();
  await click(page,"RightShoulder_JNT");
  await click(page,"Move");
  // A compact rotation ring can cross a valid Move shaft. Click a ring-only
  // point rather than assuming every old ring point must be inert in Move mode.
  const moved = await read(page), base = moved.screen[moved.selected];
  const distanceToMove = p => Math.min(...moved.screenAxes[moved.selected].map(tip => {
    const from=[base[0]+(tip[0]-base[0])*.22,base[1]+(tip[1]-base[1])*.22];
    const dx=tip[0]-from[0],dy=tip[1]-from[1];
    const t=Math.max(0,Math.min(1,((p[0]-from[0])*dx+(p[1]-from[1])*dy)/Math.max(dx*dx+dy*dy,.001)));
    return Math.hypot(p[0]-from[0]-t*dx,p[1]-from[1]-t*dy);
  }));
  const ring = moved.screenRings.flat().reduce((a,b)=>distanceToMove(a)>distanceToMove(b)?a:b);
  expect(distanceToMove(ring)).toBeGreaterThan(12);
  await page.mouse.move(box.x+ring[0],box.y+ring[1]);
  await page.mouse.down();
  await page.waitForTimeout(100);
  expect((await read(page)).dragging).toBe(false);
  await page.mouse.up();
});

test("purpose panels: find, select, QWER, settings and bounded playback", async ({page}) => {
  await page.goto("/");
  await expect.poll(async()=>{try{return (await read(page)).ready}catch{return false}}, {timeout:30000}).toBe(true);
  await click(page, "Menu Examples"); await click(page, "Menu Wave example");
  const box = await page.locator("iframe").boundingBox();
  let s = await read(page), r = s.widgets["Find joint"];
  await page.mouse.click(box.x+r[0]+15,box.y+r[1]+r[3]/2);
  await page.keyboard.type("RightShoulder");
  await expect.poll(async()=>Boolean((await read(page)).widgets["Head_JNT"])).toBe(false);
  await click(page,"RightShoulder_JNT");
  expect((await read(page)).selected).toBe(6);
  await click(page,"Select");
  for (const [key,tool] of [["w","Move"],["e","Rotate"],["r","Scale"],["q","Select"]]) {
    await page.keyboard.press(key);
    await expect.poll(async()=>(await read(page)).tool).toBe(tool);
  }
  await click(page,"Rotate");
  expect((await read(page)).panels).toContain("Tool Settings");
  await field(page,"Playback range",12);
  s = await read(page); r=s.widgets["Playback range"];
  await page.mouse.click(box.x+r[0]+105,box.y+r[1]+r[3]/2);
  await page.keyboard.press("Control+A"); await page.keyboard.type("24"); await page.keyboard.press("Enter");
  await expect.poll(async()=>(await read(page)).playbackRange).toEqual([12,24]);
  await click(page,"Play");
  await page.waitForTimeout(850);
  s=await read(page); expect(s.frame).toBeGreaterThanOrEqual(12);expect(s.frame).toBeLessThan(25);
  await click(page,"Play");
  await click(page,"Full shot");
  expect((await read(page)).playbackRange).toEqual([1,48]);
  await field(page,"Current frame",48);
  await click(page,"Play");
  await expect.poll(async()=>(await read(page)).frame).toBeLessThan(10);
  await click(page,"Play");
  await page.screenshot({path:"deliverables/web-purpose-panels.png"});
});
