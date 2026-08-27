import { readFileSync, writeFileSync } from "node:fs";
import path from "node:path";

const [runtimePath, projectDirectory] = process.argv.slice(2);

if (!runtimePath || !projectDirectory) {
  throw new Error(
    "Usage: node scripts/sanitize-native-runtime.mjs <runtime-js> <project-directory>",
  );
}

const absoluteProjectDirectory = path.resolve(projectDirectory);
const absolutePackagePath = path.join(
  absoluteProjectDirectory,
  "public",
  "native-runtime",
  "index.data",
);
const publicPackagePath = "/native-runtime/index.data";
const source = readFileSync(runtimePath, "utf8");
const sanitized = source
  .replaceAll(absolutePackagePath, publicPackagePath)
  .replace(
    /\/(?:Users|home)\/[^"'\\]+\/public\/native-runtime\/index\.data/g,
    publicPackagePath,
  )
  .replace(
    /[A-Za-z]:\\\\Users\\\\[^"'\n]+\\\\public\\\\native-runtime\\\\index\.data/g,
    publicPackagePath,
  );

if (sanitized.includes(absoluteProjectDirectory)) {
  throw new Error("Native runtime still contains the local project directory");
}

if (/\/Users\//.test(sanitized) || /\/home\/(?!web_user(?:\/|["']))/.test(sanitized)) {
  throw new Error("Native runtime contains an absolute user home path");
}

writeFileSync(runtimePath, sanitized);
