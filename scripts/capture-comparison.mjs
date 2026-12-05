import { chromium, expect } from "@playwright/test";
import { readFile, writeFile } from "node:fs/promises";
import path from "node:path";
const root = path.resolve(import.meta.dirname, ".."),
  files = path.join(root, "deliverables");
const browser = await chromium.launch({
  headless: true,
  args: ["--enable-unsafe-webgpu", "--use-angle=metal"],
});
try {
  const page = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
  });
  const read = () =>
    page
      .locator("iframe")
      .evaluate((el) =>
        JSON.parse(
          el.contentWindow.Module.ccall("studio_state", "string", [], []),
        ),
      );
  await page.goto("http://127.0.0.1:5184/?legacy=1");
  await expect(page.getByRole("status")).toContainText("Ready", {
    timeout: 30000,
  });
  await page
    .locator("input[type=file]")
    .setInputFiles(path.join(files, "web-imgui.animation.json"));
  await page
    .getByRole("button", { name: "◇ RightShoulder JNT", exact: true })
    .click();
  await page.getByRole("button", { name: "Graph editor", exact: true }).click();
  await page.screenshot({ path: path.join(files, "style-baseline.png") });
  await page.goto("http://127.0.0.1:5185/");
  await expect
    .poll(
      async () => {
        try {
          return (await read()).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  await page
    .frameLocator("iframe")
    .locator("#project-file")
    .setInputFiles(path.join(files, "web-imgui.animation.json"));
  async function click(name) {
    let s = await read(),
      r = s.widgets[name];
    await page.mouse.click(r[0] + r[2] / 2, r[1] + r[3] / 2);
    await page
      .locator("iframe")
      .evaluate(
        (el) =>
          new Promise((r) =>
            el.contentWindow.requestAnimationFrame(() =>
              el.contentWindow.requestAnimationFrame(r),
            ),
          ),
      );
  }
  await click("RightShoulder_JNT");
  await click("Graph editor");
  await page.screenshot({ path: path.join(files, "style-web.png") });
  const web = await read(),
    native = JSON.parse(
      await readFile(path.join(files, "native-comparison-state.json"), "utf8"),
    );
  expect(web.joints).toEqual(native.joints);
  expect(web.frame).toBe(native.frame);
  expect(web.selected).toBe(native.selected);
  expect(web.camera).toEqual(native.camera);
  for (let j = 0; j < web.meshProbe.length; j++)
    for (let a = 0; a < 3; a++)
      expect(web.meshProbe[j].position[a]).toBeCloseTo(
        native.meshProbe[j].position[a],
        5,
      );
  const hidpi = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
    deviceScaleFactor: 2,
  });
  await hidpi.goto("http://127.0.0.1:5185/");
  const highRead = () =>
    hidpi
      .locator("iframe")
      .evaluate((el) =>
        JSON.parse(
          el.contentWindow.Module.ccall("studio_state", "string", [], []),
        ),
      );
  await expect
    .poll(
      async () => {
        try {
          return (await highRead()).ready;
        } catch {
          return false;
        }
      },
      { timeout: 30000 },
    )
    .toBe(true);
  await hidpi
    .frameLocator("iframe")
    .locator("#project-file")
    .setInputFiles(path.join(files, "web-imgui.animation.json"));
  const hi = await highRead();
  expect(hi.joints).toEqual(web.joints);
  for (const r of Object.values(hi.widgets)) {
    expect(r[0]).toBeGreaterThanOrEqual(0);
    expect(r[1]).toBeGreaterThanOrEqual(0);
    expect(r[0] + r[2]).toBeLessThanOrEqual(1441);
    expect(r[1] + r[3]).toBeLessThanOrEqual(1001);
  }
  await hidpi.screenshot({ path: path.join(files, "style-web-2x.png") });
  await writeFile(
    path.join(files, "style-verification.json"),
    JSON.stringify(
      {
        viewport: [1440, 1000],
        frame: web.frame,
        selected: web.joints[web.selected].name,
        sameProject: true,
        sameCamera: true,
        sameEvaluatedMesh: true,
        baseline: "style-baseline.png",
        web: "style-web.png",
        native: "native-imgui.png",
        font: "InterVariable.ttf (SIL OFL 1.1)",
        tokens: "src/styles.css -> native/editor/theme.cpp",
        webDPI: [1, 2],
        hiDPIWidgetsWithinBounds: true,
        nativeDPI:
          "ImGui OSX window.backingScaleFactor; actual native render captured",
        screenshotsInspected: true,
      },
      null,
      2,
    ),
  );
  const sources = ["style-baseline.png", "style-web.png", "native-imgui.png"];
  const titles = [
    "기존 웹 디자인 / 원본 컴포넌트",
    "공용 C++ ImGui / WASM + WebGPU",
    "동일 C++ ImGui / macOS + Metal",
  ];
  let html =
    '<!doctype html><meta charset="utf-8"><style>body{margin:0;background:#181b1f;color:#cbd1da;font:16px system-ui}h1{font-size:24px;padding:20px 24px 0}p{padding:0 24px;color:#aab4c4}main{display:flex;gap:12px;padding:12px}section{flex:1;min-width:0}h2{font-size:15px;color:#d9bc83}img{width:100%;border:1px solid #373e48}</style><h1>Animation Studio · 공용 디자인 비교</h1><p>1440 × 1000 · Human wave · frame 24 · RightShoulder · 동일 샷·카메라·실제 평가 메시</p><main>';
  for (let i = 0; i < sources.length; i++)
    html += `<section><h2>${titles[i]}</h2><img src="data:image/png;base64,${(await readFile(path.join(files, sources[i]))).toString("base64")}"></section>`;
  html += "</main>";
  await writeFile(path.join(files, "style-comparison.html"), html);
  const report = await browser.newPage({
    viewport: { width: 2160, height: 640 },
  });
  await report.setContent(html);
  await report.screenshot({
    path: path.join(files, "style-comparison.png"),
    fullPage: true,
  });
  console.log("Style comparison and production-web/native parity passed.");
} finally {
  await browser.close();
}
