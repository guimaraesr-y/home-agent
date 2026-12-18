import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { historySummary } from "../src/history-ui.js";

test("history summary state matches observed samples", () => {
  // 0% observado nunca pode ser exibido com cor de sucesso.
  assert.deepEqual(historySummary(0, 60, "Alcançável"), {
    percent: "0,0%",
    text: " “alcançável” nas amostras observadas",
    state: "bad",
  });
  // Parcial é neutro.
  assert.equal(historySummary(30, 60, "Alcançável").state, "partial");
  assert.equal(historySummary(30, 60, "Alcançável").percent, "50,0%");
  // Sucesso apenas com tudo observado alcançável.
  assert.equal(historySummary(60, 60, "Alcançável").state, "good");
  assert.equal(historySummary(60, 60, "Alcançável").percent, "100,0%");
  // Sem amostras observadas não há resumo (nada de percentual inventado).
  assert.equal(historySummary(0, 0, "Alcançável"), null);
  // Parcial não arredonda para os extremos exatos (30 dias = 43200 min).
  assert.equal(historySummary(43199, 43200, "Alcançável").percent, ">99,9%");
  assert.equal(historySummary(43199, 43200, "Alcançável").state, "partial");
  assert.equal(historySummary(1, 43200, "Alcançável").percent, "<0,1%");
  assert.equal(historySummary(1, 43200, "Alcançável").state, "partial");
});

test("PWA surfaces use the current palette and cache version", () => {
  const read = (path) => readFileSync(new URL(path, import.meta.url), "utf8");
  const manifest = JSON.parse(read("../public/manifest.webmanifest"));
  assert.equal(manifest.theme_color, "#0c100e");
  assert.equal(manifest.background_color, "#0c100e");
  const offline = read("../public/offline.html");
  assert.match(offline, /background: #0c100e/);
  assert.doesNotMatch(offline, /#101820|#86e5c3/);
  const icon = read("../public/icon.svg");
  assert.match(icon, /#0c100e/);
  assert.match(icon, /#d3af6e/);
  assert.doesNotMatch(icon, /#102721|#86e5c3/);
  // Bump de versão para instalações existentes receberem o offline novo.
  assert.match(read("../public/sw.js"), /home-agent-offline-v2/);
});
