import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { Miniflare, convertV4MiniflareOptions } from "miniflare";
import { chromium } from "playwright-core";

const root = new URL(
  "../.cloudflare/output/v1/workers/default/",
  import.meta.url,
);
const device = "d".repeat(40),
  panel = "p".repeat(40);
const payload = {
  version: "0.5.0",
  inventory: {
    supported: true,
    network: 3232236288,
    mask: 4294967040,
    own: 3232236406,
    gateway: 3232236289,
    pc: 3232236388,
    devices: [
      [3232236289, "001122334455", 1, 0],
      [3232236406, "025566778899", 2, 0],
    ],
  },
  boot_id: "0123456789abcdef",
  reset_reason: "software_restart",
  control: true,
  uptime_ms: 1234,
  free_heap: 36000,
  rssi: -50,
  mode: "auto",
  pc_observation: "reachable",
  gateway: "reachable",
  targets: [{ id: "nas", state: "reachable", age_ms: 1000 }],
};

test("built Worker, real local D1 and PWA", async (t) => {
  const mf = new Miniflare(
    convertV4MiniflareOptions({
      name: "home-agent-test",
      modules: true,
      scriptPath: fileURLToPath(new URL("bundle/index.js", root)),
      compatibilityDate: "2026-12-14",
      host: "127.0.0.1",
      port: 0,
      d1Databases: { DB: "home-agent-test" },
      bindings: { DEVICE_TOKEN: device, PANEL_TOKEN: panel },
      assets: {
        directory: fileURLToPath(new URL("assets/", root)),
        binding: "ASSETS",
        run_worker_first: ["/api/*"],
        routerConfig: { has_user_worker: true },
      },
    }),
  );
  t.after(() => mf.dispose());
  const db = await mf.getD1Database("DB");
  for (const sql of readFileSync(
    new URL("../migrations/0001_monitoring.sql", import.meta.url),
    "utf8",
  )
    .split(";")
    .map((s) => s.trim())
    .filter(Boolean))
    await db.prepare(sql).run();
  for (const sql of readFileSync(
    new URL("../migrations/0002_control_history.sql", import.meta.url),
    "utf8",
  )
    .split(";")
    .map((s) => s.trim())
    .filter(Boolean))
    await db.prepare(sql).run();
  for (const sql of readFileSync(
    new URL("../migrations/0003_boot_diagnostics.sql", import.meta.url),
    "utf8",
  )
    .split(";")
    .map((s) => s.trim())
    .filter(Boolean))
    await db.prepare(sql).run();
  for (const sql of readFileSync(
    new URL("../migrations/0004_network_inventory.sql", import.meta.url),
    "utf8",
  )
    .split(";")
    .map((s) => s.trim())
    .filter(Boolean))
    await db.prepare(sql).run();
  const url = await mf.ready;
  const response = await fetch(new URL("/api/device/heartbeat", url), {
    method: "POST",
    headers: {
      Authorization: "Bearer " + device,
      "Content-Type": "application/json",
    },
    body: JSON.stringify(payload),
  });
  assert.equal(response.status, 204, await response.text());
  const dashboard = await fetch(new URL("/api/dashboard", url), {
    headers: { Authorization: "Bearer " + panel },
  });
  const result = await dashboard.json();
  assert.equal(result.telemetry.targets[0].id, "nas");
  assert.equal(result.connected, true);
  assert.equal((await fetch(new URL("/api/dashboard", url))).status, 401);
  const manifest = await (
    await fetch(new URL("/manifest.webmanifest", url))
  ).json();
  assert.equal(manifest.display, "standalone");
  for (const icon of manifest.icons)
    assert.equal((await fetch(new URL(icon.src, url))).status, 200);
  assert.match(await (await fetch(url)).text(), /Home Agent/);

  if (process.env.HOME_AGENT_BROWSER_TEST !== "1") return;
  const browser = await chromium.launch({
    headless: true,
    executablePath: process.env.BROWSER_EXECUTABLE || undefined,
    args: ["--no-sandbox"],
  });
  t.after(() => browser.close());
  const context = await browser.newContext({
    viewport: { width: 1280, height: 800 },
  });
  const page = await context.newPage();
  const errors = [];
  page.on("pageerror", (error) => errors.push(error.message));
  await page.goto(url.href);
  await page.locator("#token").fill(panel);
  await page.getByRole("button", { name: "Entrar", exact: true }).click();
  await page.locator("#dashboard").waitFor({ state: "visible" });
  assert.equal(await page.locator("#pc").textContent(), "Disponível");
  assert.equal(await page.locator("#agent").textContent(), "Online");
  assert.match(await page.locator("#boot-reason").textContent(), /software/);
  assert.match(await page.locator("#targets").textContent(), /nas/);
  assert.equal(
    await page.evaluate(() => localStorage.length + sessionStorage.length),
    0,
  );
  await page.locator("#history-charts .chart-row").first().waitFor();
  await page.locator("#inventory-results .inventory-device").first().waitFor();
  assert.equal(
    await page.locator("#inventory-results .inventory-device").count(),
    2,
  );
  await page.locator("#inventory-search").fill("192.168.3.118");
  assert.equal(
    await page.locator("#inventory-results .inventory-device").count(),
    1,
  );
  await page.locator("#inventory-search").fill("");
  // Imported records must not suppress the empty search state.
  await page.evaluate(async () => {
    const r = await fetch("/api/inventory/router", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        devices: [
          {
            ip: 3232236042,
            mac: "02aabbccdd01",
            name: "Guest TV",
            segment: "Guest",
          },
        ],
      }),
    });
    if (!r.ok) throw Error("import " + r.status);
  });
  await page.locator("#inventory-refresh").click();
  await page.getByText("Guest TV", { exact: true }).waitFor();
  await page.locator("#inventory-search").fill("does-not-exist");
  await page
    .getByText("Nenhum dispositivo correspondente.", { exact: true })
    .waitFor();
  assert.equal(
    await page.locator("#inventory-results .inventory-device").count(),
    0,
  );
  await page.locator("#inventory-search").fill("");
  // Advance the monotonic clock without refreshing the cached inventory.
  await page.getByText("Resposta recente", { exact: true }).first().waitFor();
  await page.evaluate(() => {
    const real = performance.now.bind(performance);
    Object.defineProperty(performance, "now", {
      configurable: true,
      value: () => real() + 91000,
    });
  });
  await page.waitForFunction(() =>
    document
      .querySelector("[data-inventory-summary]")
      .textContent.includes("Coleta desatualizada"),
  );
  assert.equal(
    await page.getByText("Resposta recente", { exact: true }).count(),
    0,
  );
  await page.evaluate(() => {
    delete performance.now;
  });
  await page.getByText("Resposta recente", { exact: true }).first().waitFor();
  // Clock ages cached evidence even without another inventory fetch.
  await page.evaluate(() => {
    window.dispatchEvent(new Event("offline"));
  });
  await page.waitForFunction(() =>
    document
      .querySelector("[data-inventory-summary]")
      .textContent.includes("Coleta desatualizada"),
  );
  assert.equal(
    await page.getByText("Resposta recente", { exact: true }).count(),
    0,
  );
  // A dashboard request failure also invalidates cached connectivity.
  await page.route("**/api/dashboard", (route) => route.abort());
  await page.locator("#refresh").click();
  await page.waitForFunction(() =>
    document.querySelector("#banner").textContent.includes("Falha"),
  );
  assert.equal(
    await page.getByText("Resposta recente", { exact: true }).count(),
    0,
  );
  await page.unroute("**/api/dashboard");
  await page.locator("#refresh").click();
  await page.waitForFunction(() =>
    document
      .querySelector("[data-inventory-summary]")
      .textContent.includes("Agente comunicando"),
  );

  assert.equal(await page.locator("#history-charts .chart-row").count(), 4);
  // Fixed partial buckets: widths and end label must represent actual durations.
  const chartFixture = {
    buckets: [
      {
        start_ms: 1800000000000,
        minutes: 15,
        observed: 0,
        pc_up: 0,
        pc_down: 0,
        gateway_up: 0,
        gateway_down: 0,
        internet_up: 0,
        internet_down: 0,
        reboots: 0,
        power_outage_ms: 0,
      },
      {
        start_ms: 1800000900000,
        minutes: 60,
        observed: 0,
        pc_up: 0,
        pc_down: 0,
        gateway_up: 0,
        gateway_down: 0,
        internet_up: 0,
        internet_down: 0,
        reboots: 0,
        power_outage_ms: 0,
      },
    ],
    power_events: [],
    gaps: [],
  };
  await page.route("**/api/history?days=1", (route) =>
    route.fulfill({ json: chartFixture }),
  );
  await page.getByRole("button", { name: "Atualizar", exact: true }).click();
  await page.waitForFunction(
    () =>
      document.querySelectorAll(".chart-row:first-child .chart-column")
        .length === 2,
  );
  const widths = await page
    .locator(".chart-row:first-child .chart-column")
    .evaluateAll((nodes) => nodes.map((n) => n.getBoundingClientRect().width));
  assert.ok(Math.abs(widths[1] / widths[0] - 4) < 0.05);
  const endLabel = await page.evaluate(
    (ms) =>
      new Date(ms).toLocaleString("pt-BR", {
        day: "2-digit",
        month: "2-digit",
        hour: "2-digit",
        minute: "2-digit",
      }),
    1800004500000,
  );
  assert.ok(
    (await page.locator(".chart-times").first().textContent()).endsWith(
      endLabel,
    ),
  );
  await page.unroute("**/api/history?days=1");

  const cookies = await context.cookies();
  const sessionCookie = cookies.find((c) => c.name === "__Host-home_agent");
  assert.ok(
    sessionCookie?.httpOnly &&
      sessionCookie?.secure &&
      sessionCookie?.expires > Date.now() / 1000,
  );
  assert.equal(
    await page.evaluate(() => document.cookie.includes("__Host-home_agent")),
    false,
  );
  await page.reload();
  await page.locator("#dashboard").waitFor({ state: "visible" });
  assert.equal(await page.locator("#login").isVisible(), false);
  await page.getByRole("button", { name: "Ligar PC", exact: true }).click();
  await page.getByText("Na fila", { exact: true }).waitFor();
  const beat = async (ack) =>
    fetch(new URL("/api/device/heartbeat", url), {
      method: "POST",
      headers: {
        Authorization: "Bearer " + device,
        "Content-Type": "application/json",
      },
      body: JSON.stringify({ ...payload, ack }),
    });
  const claimed = await beat();
  const wire = claimed.headers.get("X-Home-Command");
  assert.match(wire, /^[a-f0-9]{32}:wake:[0-9]{10}$/);
  await beat({ id: wire.split(":")[0], result: "packet_sent" });
  await page.getByRole("button", { name: "Atualizar", exact: true }).click();
  await page.getByText("Confirmado pelo ESP", { exact: true }).waitFor();
  assert.equal(await page.locator("#wake").isEnabled(), true);
  await page.screenshot({
    path: fileURLToPath(
      new URL("../.cloudflare/preview-dashboard.png", import.meta.url),
    ),
    fullPage: true,
  });
  await page.setViewportSize({ width: 390, height: 844 });
  assert.equal(
    await page.evaluate(
      () => document.documentElement.scrollWidth <= window.innerWidth,
    ),
    true,
  );
  await page.screenshot({
    path: fileURLToPath(
      new URL("../.cloudflare/preview-mobile.png", import.meta.url),
    ),
    fullPage: true,
  });
  await page.getByRole("button", { name: "Sair", exact: true }).click();
  await page.locator("#login").waitFor({ state: "visible" });
  assert.equal(
    (await context.cookies()).some((c) => c.name === "__Host-home_agent"),
    false,
  );
  await page.getByRole("button", { name: "Explorar demonstração" }).click();
  assert.match(await page.locator("#banner").textContent(), /Demonstração/);
  assert.deepEqual(errors, []);
});
