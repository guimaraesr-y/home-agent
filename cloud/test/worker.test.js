import { test } from "node:test";
import assert from "node:assert/strict";
import { DatabaseSync } from "node:sqlite";
import { readFileSync } from "node:fs";
import { handle, validate } from "../src/worker.js";
const device = "d".repeat(40),
  panel = "p".repeat(40);
function fixture() {
  const sql = new DatabaseSync(":memory:");
  sql.exec(
    readFileSync(
      new URL("../migrations/0001_monitoring.sql", import.meta.url),
      "utf8",
    ),
  );
  const db = {
    prepare(query) {
      const s = sql.prepare(query);
      const bind = (...args) => ({
        first: async () => s.get(...args),
        all: async () => ({ results: s.all(...args) }),
        run: () => s.run(...args),
      });
      return { ...bind(), bind };
    },
    async batch(stmts) {
      sql.exec("BEGIN");
      try {
        for (const s of stmts) s.run();
        sql.exec("COMMIT");
      } catch (e) {
        sql.exec("ROLLBACK");
        throw e;
      }
    },
  };
  return {
    DB: db,
    DEVICE_TOKEN: device,
    PANEL_TOKEN: panel,
    ASSETS: { fetch: () => new Response("asset") },
  };
}
const telemetry = {
  version: "0.3.0",
  uptime_ms: 100,
  rssi: -50,
  free_heap: 36000,
  mode: "auto",
  pc_observation: "reachable",
  gateway: "reachable",
  targets: [{ id: "nas", state: "reachable", age_ms: 10 }],
};
function req(path, token, body) {
  return new Request("https://home.invalid" + path, {
    method: body === undefined ? "GET" : "POST",
    headers: {
      Authorization: "Bearer " + token,
      "Content-Type": "application/json",
    },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
}
test("tokens distinct and scoped; missing config fails closed", async () => {
  const env = fixture();
  assert.equal((await handle(req("/api/dashboard", device), env)).status, 401);
  assert.equal(
    (await handle(req("/api/device/heartbeat", panel, telemetry), env)).status,
    401,
  );
  assert.equal(
    (
      await handle(req("/api/dashboard", panel), {
        ...env,
        DEVICE_TOKEN: panel,
      })
    ).status,
    503,
  );
  assert.equal(
    (
      await handle(req("/api/dashboard", panel), {
        ...env,
        DEVICE_TOKEN: undefined,
      })
    ).status,
    503,
  );
  assert.equal(await (await handle(req("/", panel), env)).text(), "asset");
});
test("empty, fresh, stale and transitions; strips extra fields", async () => {
  const env = fixture();
  let res = await handle(req("/api/dashboard", panel), env, 0);
  assert.equal((await res.json()).connected, false);
  assert.equal(
    (
      await handle(
        req("/api/device/heartbeat", device, {
          ...telemetry,
          token: "not-stored",
        }),
        env,
        100,
      )
    ).status,
    204,
  );
  assert.equal(
    (
      await handle(
        req("/api/device/heartbeat", device, { ...telemetry, uptime_ms: 200 }),
        env,
        200,
      )
    ).status,
    204,
  );
  let data = await (
    await handle(req("/api/dashboard", panel), env, 300)
  ).json();
  assert.equal(data.events.length, 1);
  assert.equal(data.connected, true);
  assert.equal(data.telemetry.token, undefined);
  assert.equal(
    (
      await handle(
        req("/api/device/heartbeat", device, {
          ...telemetry,
          gateway: "unreachable",
        }),
        env,
        400,
      )
    ).status,
    204,
  );
  data = await (await handle(req("/api/dashboard", panel), env, 90401)).json();
  assert.equal(data.connected, false);
  assert.equal(data.events.length, 2);
});
test("invalid and oversized payloads; duplicate targets", async () => {
  const env = fixture();
  for (const item of [
    { ...telemetry, rssi: 5 },
    { ...telemetry, targets: [telemetry.targets[0], telemetry.targets[0]] },
    { ...telemetry, version: "<script>" },
    { ...telemetry, extra: "x".repeat(5000) },
  ])
    assert.equal(
      (await handle(req("/api/device/heartbeat", device, item), env)).status,
      400,
    );
  assert.equal(validate(null), null);
  assert.equal(validate({ ...telemetry, targets: [] }).targets.length, 0);
});
test("history bounded and API never cached", async () => {
  const env = fixture();
  for (let i = 0; i < 210; i++)
    assert.equal(
      (
        await handle(
          req("/api/device/heartbeat", device, {
            ...telemetry,
            mode: i % 2 ? "auto" : "manual",
          }),
          env,
          i,
        )
      ).status,
      204,
    );
  assert.equal(
    (await env.DB.prepare("SELECT COUNT(*) AS n FROM events").first()).n,
    200,
  );
  const result = await handle(req("/api/dashboard", panel), env, 210);
  assert.equal(result.headers.get("Cache-Control"), "no-store");
  assert.equal((await result.json()).events.length, 50);
});
