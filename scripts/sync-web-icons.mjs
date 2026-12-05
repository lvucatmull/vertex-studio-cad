import { copyFileSync, mkdirSync } from "node:fs";
const root = new URL("../", import.meta.url);
mkdirSync(new URL("public/icons/", root), { recursive: true });
for (const [source, target] of [
  ["Original.svg", "icons/original.svg"],
  ["Animation Studio Original.ico", "favicon.ico"],
  ["keyflow-16.png", "icons/favicon-16.png"],
  ["keyflow-32.png", "icons/favicon-32.png"],
]) copyFileSync(new URL(`assets/app-icon/${source}`, root), new URL(`public/${target}`, root));
console.log("Synced Original web icons from native app assets");
