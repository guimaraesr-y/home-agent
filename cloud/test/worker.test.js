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
  sql.exec(
    readFileSync(
      new URL("../migrations/0002_control_history.sql", import.meta.url),
      "utf8",
    ),
  );
  sql.exec(
    readFileSync(
      new URL("../migrations/0003_boot_diagnostics.sql", import.meta.url),
      "utf8",
    ),
  );
  sql.exec(
    readFileSync(
      new URL("../migrations/0004_network_inventory.sql", import.meta.url),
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

const at = 1800000000000;
function panelReq(path, cookie, body, origin = "https://home.invalid") {
  return new Request("https://home.invalid" + path, {
    method: body === undefined ? "GET" : "POST",
    headers: {
      Cookie: cookie || "",
      Origin: origin,
      "Content-Type": "application/json",
    },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
}
async function session(env, now = at) {
  const response = await handle(
    panelReq("/api/session", "", { token: panel }),
    env,
    now,
  );
  assert.equal(response.status, 204);
  const header = response.headers.get("Set-Cookie");
  assert.match(header, /HttpOnly/);
  assert.match(header, /Secure/);
  assert.match(header, /SameSite=Strict/);
  assert.match(header, /Max-Age=2592000/);
  assert.ok(!header.includes(panel));
  return header.split(";")[0];
}
test("persistent session, strict origin, rotation and revocation", async () => {
  const env = fixture(),
    cookie = await session(env);
  assert.equal(
    (await handle(panelReq("/api/dashboard", cookie), env, at + 1000)).status,
    200,
  );
  assert.equal(
    (await handle(panelReq("/api/history", cookie), env, at + 1000)).status,
    200,
  );
  assert.equal(
    (await handle(panelReq("/api/session", "", { token: device }), env, at))
      .status,
    401,
  );
  assert.equal(
    (
      await handle(
        panelReq("/api/logout", cookie, {}, "https://evil.invalid"),
        env,
        at,
      )
    ).status,
    403,
  );
  assert.equal(
    (
      await handle(
        panelReq("/api/dashboard", cookie),
        { ...env, PANEL_TOKEN: "r".repeat(40) },
        at,
      )
    ).status,
    401,
  );
  assert.equal(
    (await handle(panelReq("/api/dashboard", cookie), env, at + 30 * 86400000))
      .status,
    401,
  );
  assert.equal(
    (await handle(panelReq("/api/logout", cookie, {}), env, at + 2000)).status,
    204,
  );
  assert.equal(
    (await handle(panelReq("/api/dashboard", cookie), env, at + 3000)).status,
    401,
  );
});
test("commands require a session, supported fresh device, strict allowlist and single active slot", async () => {
  const env = fixture(),
    cookie = await session(env);
  const post = (action, now = at) =>
    handle(panelReq("/api/commands", cookie, { action }), env, now);
  assert.equal((await post("wake")).status, 409);
  await handle(req("/api/device/heartbeat", device, telemetry), env, at);
  assert.equal((await post("wake")).status, 409);
  await handle(
    req("/api/device/heartbeat", device, { ...telemetry, control: true }),
    env,
    at,
  );
  assert.equal(
    (await handle(req("/api/commands", panel, { action: "wake" }), env, at))
      .status,
    403,
  );
  assert.equal(
    (await handle(panelReq("/api/commands", "", { action: "wake" }), env, at))
      .status,
    401,
  );
  assert.equal(
    (
      await handle(
        panelReq(
          "/api/commands",
          cookie,
          { action: "wake" },
          "https://evil.invalid",
        ),
        env,
        at,
      )
    ).status,
    403,
  );
  assert.equal((await post("shell")).status, 400);
  const res = await post("manual");
  assert.equal(res.status, 202);
  const { command } = await res.json();
  assert.equal((await post("wake")).status, 409);
  const beat = async (now, ack) =>
    handle(
      req("/api/device/heartbeat", device, {
        ...telemetry,
        control: true,
        ack,
      }),
      env,
      now,
    );
  const first = await beat(at + 30000);
  assert.equal(
    first.headers.get("X-Home-Command"),
    command.id + ":manual:" + Math.floor(command.expires_at / 1000),
  );
  assert.equal(
    (
      await beat(at + 60000, { id: command.id, result: "packet_sent" })
    ).headers.get("X-Home-Command"),
    null,
  );
  let data = await (
    await handle(panelReq("/api/dashboard", cookie), env, at + 60001)
  ).json();
  assert.equal(data.commands[0].status, "dispatched");
  await beat(at + 90000, { id: command.id, result: "mode_persisted" });
  data = await (
    await handle(panelReq("/api/dashboard", cookie), env, at + 90001)
  ).json();
  assert.equal(data.commands[0].status, "confirmed");
  assert.equal((await post("wake", at + 200000)).status, 409);
});
test("lost delivery expires uncertain and is not replayed, queued expiration is distinct", async () => {
  const env = fixture(),
    cookie = await session(env);
  const beat = (now) =>
    handle(
      req("/api/device/heartbeat", device, { ...telemetry, control: true }),
      env,
      now,
    );
  await beat(at);
  let r = await handle(
    panelReq("/api/commands", cookie, { action: "wake" }),
    env,
    at,
  );
  const { command } = await r.json();
  assert.equal(r.status, 202);
  assert.match(
    (await beat(at + 30000)).headers.get("X-Home-Command"),
    new RegExp(command.id),
  );
  assert.equal((await beat(at + 120001)).headers.get("X-Home-Command"), null);
  let data = await (
    await handle(panelReq("/api/dashboard", cookie), env, at + 120001)
  ).json();
  assert.equal(data.commands[0].status, "uncertain");
  r = await handle(
    panelReq("/api/commands", cookie, { action: "auto" }),
    env,
    at + 120002,
  );
  assert.equal(r.status, 202);
  await beat(at + 240003);
  data = await (
    await handle(panelReq("/api/dashboard", cookie), env, at + 240004)
  ).json();
  assert.equal(data.commands[0].status, "expired");
});
test("historical minutes, backfilled failure evidence, gaps, reboot, power interval union and removal", async () => {
  const env = fixture(),
    cookie = await session(env);
  const m = Math.floor(at / 60000);
  await handle(
    req("/api/device/heartbeat", device, { ...telemetry, uptime_ms: 120000 }),
    env,
    at,
  );
  await handle(
    req("/api/device/heartbeat", device, {
      ...telemetry,
      uptime_ms: 100,
      pc_observation: "unreachable",
      internet_failures: [m, m + 1, m + 1, m + 2, m + 9, m - 2000],
    }),
    env,
    at + 4 * 60000,
  );
  const now = at + 4 * 60000 + 1000;
  const power = async (start, end) =>
    handle(
      panelReq("/api/power-events", cookie, { start_ms: start, end_ms: end }),
      env,
      now,
    );
  const a = await power(at + 60000, at + 180000),
    b = await power(at + 120000, at + 240000);
  assert.equal(a.status, 201);
  assert.equal(b.status, 201);
  assert.equal((await power(now, now + 1000)).status, 400);
  const get = async (days) =>
    (
      await handle(panelReq("/api/history?days=" + days, cookie), env, now)
    ).json();
  const sum = (data, k) => data.buckets.reduce((n, x) => n + x[k], 0);
  let data = await get(1);
  assert.equal(sum(data, "minutes"), 1440);
  assert.equal(sum(data, "internet_up"), 2);
  assert.equal(sum(data, "internet_down"), 2);
  assert.equal(sum(data, "pc_up"), 1);
  assert.equal(sum(data, "pc_down"), 1);
  assert.equal(sum(data, "reboots"), 1);
  assert.equal(sum(data, "power_outage_ms"), 180000);
  assert.equal(data.gaps.length, 1);
  assert.equal(data.gaps[0].reboot_observed, true);
  assert.equal(sum(await get(7), "minutes"), 10080);
  assert.equal(sum(await get(30), "minutes"), 43200);
  assert.equal(
    (await handle(panelReq("/api/history?days=90", cookie), env, now)).status,
    400,
  );
  const event = await b.json();
  assert.equal(
    (
      await handle(
        panelReq("/api/power-events/remove", cookie, { id: event.id }),
        env,
        now,
      )
    ).status,
    200,
  );
  data = await get(1);
  assert.equal(sum(data, "power_outage_ms"), 120000);
});

test("boot identity detects resets without confusing millis rollover; reason stays diagnostic", async () => {
  const env = fixture(),
    cookie = await session(env);
  const first = {
    ...telemetry,
    boot_id: "0123456789abcdef",
    reset_reason: "software_restart",
    uptime_ms: 4294960000,
  };
  const beat = async (data, now) =>
    handle(req("/api/device/heartbeat", device, data), env, now);
  assert.equal((await beat(first, at)).status, 204);
  assert.equal(
    (await beat({ ...first, uptime_ms: 1000 }, at + 60000)).status,
    204,
  );
  assert.equal(
    (await beat({ ...first, uptime_ms: 61000 }, at + 120000)).status,
    204,
  );
  const next = {
    ...first,
    boot_id: "1123456789abcdef",
    reset_reason: "power_on",
    uptime_ms: 120000,
  };
  assert.equal((await beat(next, at + 180000)).status, 204);
  assert.equal(
    (await beat({ ...next, uptime_ms: 180000 }, at + 240000)).status,
    204,
  );
  const data = await (
    await handle(panelReq("/api/history?days=1", cookie), env, at + 240001)
  ).json();
  assert.equal(data.boot_events.length, 2);
  assert.equal(data.boot_events[0].reason, "power_on");
  assert.equal(data.boot_events[0].previous_boot_id, first.boot_id);
  assert.equal(data.boot_events[0].estimated_start_ms, at + 60000);
  assert.equal(
    data.buckets.reduce((n, b) => n + b.reboots, 0),
    1,
  );
  assert.equal(
    data.buckets.reduce((n, b) => n + b.power_outage_ms, 0),
    0,
  );
  assert.equal(
    validate({ ...telemetry, boot_id: "<script>", reset_reason: "power_on" })
      .boot_id,
    undefined,
  );
  assert.equal(
    validate({ ...telemetry, boot_id: first.boot_id, reset_reason: "invalid" })
      .boot_id,
    undefined,
  );
});

test("network inventory is scoped, authenticated, historical and accepts router records from other private segments", async () => {
  const env = fixture(),
    cookie = await session(env);
  const network = 0xc0a80300,
    own = network + 118;
  const inventory = {
    supported: true,
    network,
    mask: 0xffffff00,
    own,
    gateway: network + 1,
    pc: network + 100,
    devices: [
      [network + 1, "001122334455", 1, 1000],
      [own, "025566778899", 2, 0],
      [network + 2, "02aabbccdd01", 0, 2000],
    ],
  };
  const beat = async (value, now = at) =>
    handle(
      req("/api/device/heartbeat", device, { ...telemetry, inventory: value }),
      env,
      now,
    );
  const list = async (now = at) =>
    (await handle(panelReq("/api/inventory", cookie), env, now)).json();
  assert.equal(
    (await handle(req("/api/inventory", device), env, at)).status,
    401,
  );
  assert.equal(
    (await handle(req("/api/inventory", panel), env, at)).status,
    401,
  );
  assert.equal((await beat(inventory)).status, 204);
  let data = await list();
  assert.equal(data.devices.length, 3);
  assert.equal(data.devices.find((v) => v.ip === network + 1).role, "gateway");
  assert.equal(
    data.devices.find((v) => v.ip === network + 2).last_response,
    null,
  );
  assert.equal(data.devices.find((v) => v.ip === own).role, "agent");
  assert.equal(data.scope.network, network);
  assert.equal(
    (
      await beat(
        { ...inventory, devices: [[0x08080808, "001122334455", 1, 0]] },
        at + 1,
      )
    ).status,
    204,
  );
  assert.equal((await list(at + 1)).devices.length, 3);
  assert.equal(
    (
      await beat(
        { ...inventory, devices: [[network + 1, "001122334455", 0, 0]] },
        at + 60000,
      )
    ).status,
    204,
  );
  data = await list(at + 60000);
  assert.equal(
    data.devices.find((v) => v.ip === network + 1).last_response,
    at - 1000,
  );
  assert.equal(
    data.devices.find((v) => v.ip === network + 1).last_seen,
    at + 60000,
  );
  const alias = { network, ip: own, mac: "025566778899", alias: "Meu ESP" };
  assert.equal(
    (
      await handle(
        panelReq("/api/inventory/alias", cookie, alias, "https://evil.invalid"),
        env,
        at,
      )
    ).status,
    403,
  );
  assert.equal(
    (await handle(panelReq("/api/inventory/alias", cookie, alias), env, at))
      .status,
    200,
  );
  assert.equal(
    (await list()).devices.find((v) => v.ip === own).alias,
    "Meu ESP",
  );
  const imported = {
    devices: [
      {
        ip: 0xc0a8020a,
        mac: "02aabbccdd02",
        name: "TV",
        vendor: "Example",
        connection: "Wi-Fi",
        segment: "Guest",
      },
    ],
  };
  assert.equal(
    (await handle(panelReq("/api/inventory/router", cookie, imported), env, at))
      .status,
    200,
  );
  assert.equal((await list()).router_devices[0].segment, "Guest");
  assert.equal(
    (
      await handle(
        panelReq("/api/inventory/router", cookie, {
          devices: [{ ...imported.devices[0], ip: 0x08080808 }],
        }),
        env,
        at,
      )
    ).status,
    400,
  );
  const dashboard = await (
    await handle(panelReq("/api/dashboard", cookie), env, at)
  ).json();
  assert.equal(dashboard.telemetry.inventory, undefined);
  assert.equal(
    (await beat({ supported: false, devices: [] }, at + 61000)).status,
    204,
  );
  data = await list(at + 61000);
  assert.equal(data.scope.supported, 0);
  assert.equal(data.devices.length, 0);
  assert.equal(data.router_devices.length, 1);
});

test("counts multiple observed boot transitions in one minute, not repeated beats", async () => {
  const env = fixture(),
    cookie = await session(env);
  const beat = async (id, now) =>
    handle(
      req("/api/device/heartbeat", device, {
        ...telemetry,
        boot_id: id,
        reset_reason: "software_restart",
        uptime_ms: 100,
      }),
      env,
      now,
    );
  const a = "0123456789abcdef",
    b = "1123456789abcdef",
    c = "2123456789abcdef";
  for (const [id, offset] of [
    [a, 0],
    [a, 5000],
    [b, 10000],
    [b, 15000],
    [c, 20000],
    [c, 25000],
  ]) {
    assert.equal((await beat(id, at + offset)).status, 204);
  }
  const data = await (
    await handle(panelReq("/api/history?days=1", cookie), env, at + 26000)
  ).json();
  assert.equal(data.boot_events.length, 3);
  assert.equal(
    data.buckets.reduce((n, b) => n + b.reboots, 0),
    2,
  );
});

test("router import accepts 30 maximal UTF-8 records but keeps request bounds", async () => {
  const env = fixture(),
    cookie = await session(env);
  const devices = Array.from({ length: 30 }, (_, i) => ({
    ip: 0xc0a80201 + i,
    mac: "02aabbccdd" + i.toString(16).padStart(2, "0"),
    name: "\u4e2d".repeat(80),
    vendor: "\u4e2d".repeat(80),
    connection: "\u4e2d".repeat(80),
    segment: "\u4e2d".repeat(80),
  }));
  const body = { devices };
  assert.ok(new TextEncoder().encode(JSON.stringify(body)).length > 4096);
  assert.equal(
    (await handle(panelReq("/api/inventory/router", cookie, body), env, at))
      .status,
    200,
  );
  const data = await (
    await handle(panelReq("/api/inventory", cookie), env, at)
  ).json();
  assert.equal(data.router_devices.length, 30);
  assert.equal(data.router_devices[0].name.length, 80);
  assert.equal(
    (
      await handle(
        panelReq("/api/inventory/router", cookie, {
          devices,
          extra: "x".repeat(65536),
        }),
        env,
        at,
      )
    ).status,
    400,
  );
  assert.equal(
    (
      await handle(
        req("/api/device/heartbeat", device, {
          ...telemetry,
          extra: "x".repeat(4096),
        }),
        env,
        at,
      )
    ).status,
    400,
  );
});
