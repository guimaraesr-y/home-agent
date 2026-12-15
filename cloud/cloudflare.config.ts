import { bindings, defineConfig } from "cf/config";
export default defineConfig({
  worker: {
    name: "home-agent",
    compatibilityDate: "2026-12-14",
    assets: { runWorkerFirst: ["/api/*"] },
    entrypoint: "./src/worker.js",
    env: {
      DB: bindings.d1({ name: "home-agent-db" }),
      ASSETS: bindings.assets(),
      DEVICE_TOKEN: bindings.secret(),
      PANEL_TOKEN: bindings.secret(),
    },
  },
});
