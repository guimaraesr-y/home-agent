import { hasSession, login, logout, sameOrigin } from "./session.js";
import {
  parseAck,
  expireCommands,
  acknowledge,
  claim,
  enqueue,
  recentCommands,
} from "./control.js";
import {
  sampleStatements,
  history,
  recordPower,
  removePower,
} from "./history.js";
import { validateBoot, bootStatements } from "./boot.js";
import {
  inventoryStatements,
  readInventory,
  renameInventory,
  importRouter,
} from "./inventory.js";
const STATES = new Set([
  "reachable",
  "unreachable",
  "unknown",
  "invalid_target",
  "identity_mismatch",
  "identity_unknown",
]);
const TOKEN = /^[A-Za-z0-9_-]{32,128}$/;
const configuredToken = (value) =>
  typeof value === "string" &&
  TOKEN.test(value) &&
  !/^replace[-_]/i.test(value);
const integer = (v, min, max) => Number.isInteger(v) && v >= min && v <= max;
function json(data, status = 200) {
  return Response.json(data, {
    status,
    headers: {
      "Cache-Control": "no-store",
      "X-Content-Type-Options": "nosniff",
    },
  });
}
async function authorized(request, expected) {
  const value = request.headers.get("Authorization") || "";
  if (value.length > 140) return false;
  const encoder = new TextEncoder();
  const [a, b] = await Promise.all(
    [value, "Bearer " + expected].map((s) =>
      crypto.subtle.digest("SHA-256", encoder.encode(s)),
    ),
  );
  const x = new Uint8Array(a),
    y = new Uint8Array(b);
  let diff = 0;
  for (let i = 0; i < x.length; i++) diff |= x[i] ^ y[i];
  return diff === 0;
}
export function validate(input) {
  if (!input || typeof input !== "object" || Array.isArray(input)) return null;
  const {
    version,
    uptime_ms,
    free_heap,
    rssi,
    mode,
    pc_observation,
    gateway,
    targets,
  } = input;
  if (
    typeof version !== "string" ||
    !/^[0-9]+\.[0-9]+\.[0-9]+$/.test(version) ||
    version.length > 20 ||
    !integer(uptime_ms, 0, 4294967295) ||
    !integer(free_heap, 0, 1000000) ||
    !integer(rssi, -127, 0) ||
    !["auto", "manual"].includes(mode) ||
    !STATES.has(pc_observation) ||
    !STATES.has(gateway) ||
    !Array.isArray(targets) ||
    targets.length > 4
  )
    return null;
  const ids = new Set(),
    clean = [];
  for (const t of targets) {
    if (
      !t ||
      typeof t.id !== "string" ||
      !/^[a-z0-9_-]{1,24}$/.test(t.id) ||
      ids.has(t.id) ||
      !STATES.has(t.state) ||
      !integer(t.age_ms, 0, 4294967295)
    )
      return null;
    ids.add(t.id);
    clean.push({ id: t.id, state: t.state, age_ms: t.age_ms });
  }
  return {
    ...validateBoot(input),
    control: input.control === true,
    version,
    uptime_ms,
    free_heap,
    rssi,
    mode,
    pc_observation,
    gateway,
    targets: clean.sort((a, b) => a.id.localeCompare(b.id)),
  };
}
async function readBody(request, limit = 4096) {
  if (
    !request.headers
      .get("Content-Type")
      ?.toLowerCase()
      .startsWith("application/json")
  )
    return null;
  const reader = request.body?.getReader();
  if (!reader) return null;
  const chunks = [];
  let length = 0;
  while (true) {
    const { value, done } = await reader.read();
    if (done) break;
    length += value.byteLength;
    if (length > limit) {
      await reader.cancel();
      return null;
    }
    chunks.push(value);
  }
  const bytes = new Uint8Array(length);
  let offset = 0;
  for (const chunk of chunks) {
    bytes.set(chunk, offset);
    offset += chunk.byteLength;
  }
  try {
    return JSON.parse(new TextDecoder("utf-8", { fatal: true }).decode(bytes));
  } catch {
    return null;
  }
}
async function heartbeat(request, env, now) {
  if (!(await authorized(request, env.DEVICE_TOKEN)))
    return json({ error: "unauthorized" }, 401);
  const input = await readBody(request);
  const data = validate(input);
  if (!data) return json({ error: "invalid_telemetry" }, 400);
  data.internet_failures = Array.isArray(input.internet_failures)
    ? [
        ...new Set(
          input.internet_failures
            .slice(0, 32)
            .filter(
              (m) =>
                Number.isSafeInteger(m) &&
                m >= Math.floor(now / 60000) - 1440 &&
                m < Math.floor(now / 60000),
            ),
        ),
      ]
    : [];
  const payload = JSON.stringify(data);
  const signature = JSON.stringify([
    data.version,
    data.mode,
    data.pc_observation,
    data.gateway,
    data.targets.map((t) => [t.id, t.state]),
  ]);
  await env.DB.batch([
    ...sampleStatements(env.DB, data, now),
    ...bootStatements(env.DB, data, now),
    ...inventoryStatements(env.DB, input.inventory, now),
    env.DB.prepare(
      "INSERT INTO events(observed_at,payload) SELECT ?,? WHERE NOT EXISTS (SELECT 1 FROM snapshot WHERE id=1 AND signature=?)",
    ).bind(now, payload, signature),
    env.DB.prepare(
      "INSERT INTO snapshot(id,observed_at,payload,signature) VALUES(1,?,?,?) ON CONFLICT(id) DO UPDATE SET observed_at=excluded.observed_at,payload=excluded.payload,signature=excluded.signature",
    ).bind(now, payload, signature),
    env.DB.prepare(
      "DELETE FROM events WHERE id IN (SELECT id FROM events ORDER BY id DESC LIMIT -1 OFFSET 200)",
    ),
  ]);
  const headers = { "Cache-Control": "no-store" };
  if (data.control) {
    await expireCommands(env.DB, now);
    await acknowledge(env.DB, parseAck(input.ack), now);
    const cmd = await claim(env.DB, now);
    if (cmd)
      headers["X-Home-Command"] =
        cmd.id + ":" + cmd.action + ":" + Math.floor(cmd.expires_at / 1000);
  }
  return new Response(null, { status: 204, headers });
}
async function dashboard(request, env, now) {
  if (
    !(await authorized(request, env.PANEL_TOKEN)) &&
    !(await hasSession(request, env, now))
  )
    return json({ error: "unauthorized" }, 401);
  const [row, result] = await Promise.all([
    env.DB.prepare(
      "SELECT observed_at,payload FROM snapshot WHERE id=1",
    ).first(),
    env.DB.prepare(
      "SELECT observed_at,payload FROM events ORDER BY id DESC LIMIT 50",
    ).all(),
  ]);
  return json({
    server_time: now,
    connected: !!row && now - row.observed_at <= 90000,
    last_seen: row?.observed_at ?? null,
    telemetry: row ? JSON.parse(row.payload) : null,
    commands: await recentCommands(env.DB, now),
    events: result.results.map((r) => ({
      observed_at: r.observed_at,
      telemetry: JSON.parse(r.payload),
    })),
  });
}
export async function handle(request, env, now = Date.now()) {
  const path = new URL(request.url).pathname;
  if (path.startsWith("/api/")) {
    if (
      !configuredToken(env.DEVICE_TOKEN) ||
      !configuredToken(env.PANEL_TOKEN) ||
      env.DEVICE_TOKEN === env.PANEL_TOKEN
    )
      return json({ error: "not_configured" }, 503);
    try {
      if (path === "/api/device/heartbeat" && request.method === "POST")
        return await heartbeat(request, env, now);
      if (path === "/api/dashboard" && request.method === "GET")
        return await dashboard(request, env, now);
      if (
        request.method === "POST" &&
        path.startsWith("/api/") &&
        !sameOrigin(request)
      )
        return json({ error: "origin_denied" }, 403);
      if (path === "/api/session" && request.method === "POST") {
        const body = await readBody(request);
        if (
          !body ||
          !configuredToken(body.token) ||
          !(await authorized(
            new Request(request.url, {
              headers: { Authorization: "Bearer " + body.token },
            }),
            env.PANEL_TOKEN,
          ))
        )
          return json({ error: "unauthorized" }, 401);
        return await login(env, now);
      }
      if (path === "/api/logout" && request.method === "POST")
        return await logout(request, env);
      if (path === "/api/commands" && request.method === "POST") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        const body = await readBody(request);
        const result = await enqueue(env.DB, body?.action, now);
        return json(result, result.status);
      }
      if (path === "/api/inventory" && request.method === "GET") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        return json(await readInventory(env.DB, now));
      }
      if (path === "/api/inventory/alias" && request.method === "POST") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        return (await renameInventory(env.DB, await readBody(request)))
          ? json({ saved: true })
          : json({ error: "invalid_device" }, 400);
      }
      if (path === "/api/inventory/router" && request.method === "POST") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        return (await importRouter(env.DB, await readBody(request, 65536), now))
          ? json({ saved: true })
          : json({ error: "invalid_import" }, 400);
      }
      if (path === "/api/history" && request.method === "GET") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        const result = await history(
          env.DB,
          Number(new URL(request.url).searchParams.get("days") || 1),
          now,
        );
        return result ? json(result) : json({ error: "invalid_range" }, 400);
      }
      if (path === "/api/power-events/remove" && request.method === "POST") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        const body = await readBody(request);
        return (await removePower(env.DB, body?.id))
          ? json({ removed: true })
          : json({ error: "not_found" }, 404);
      }
      if (path === "/api/power-events" && request.method === "POST") {
        if (!(await hasSession(request, env, now)))
          return json({ error: "unauthorized" }, 401);
        const result = await recordPower(env.DB, await readBody(request), now);
        return result
          ? json(result, 201)
          : json({ error: "invalid_interval" }, 400);
      }
      return json({ error: "not_found" }, 404);
    } catch {
      return json({ error: "service_unavailable" }, 503);
    }
  }
  return env.ASSETS.fetch(request);
}
export default {
  fetch(request, env) {
    return handle(request, env);
  },
};
