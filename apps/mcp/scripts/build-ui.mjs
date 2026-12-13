import { build } from "esbuild";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const logo = "data:image/png;base64," +
  (await readFile(resolve(root, "ui/assets/zyndeck.png"))).toString("base64");
await mkdir(resolve(root, "dist"), { recursive: true });
for (const mode of ["apps", "browser"]) {
  const result = await build({
    entryPoints: [resolve(root, "ui/viewer.ts")],
    bundle: true,
    minify: true,
    platform: "browser",
    target: "es2022",
    outfile: "viewer.js",
    write: false,
    define: {
      ZYNDECK_APPS: String(mode === "apps"),
      ZYNDECK_LOGO: JSON.stringify(logo),
    },
  });
  const script = result.outputFiles
    .find((f) => f.path.endsWith(".js"))
    .text.replaceAll("</script", "<\\/script");
  const css = result.outputFiles.find((f) => f.path.endsWith(".css")).text;
  const nonce = mode === "browser" ? ' nonce="__ZYNDECK_NONCE__"' : "";
  await writeFile(
    resolve(root, `dist/viewer-${mode}.html`),
    `<!doctype html><html lang="en"><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#0B0F17"><link rel="icon" type="image/png" href="${logo}"><title>ZynDeck Studio MCP</title><style${nonce}>${css}</style></head><body><div id="app"></div><script${nonce}>${script}</script></body></html>`,
  );
}
