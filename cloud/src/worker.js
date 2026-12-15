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
async function readBody(request) {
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
    if (length > 4096) {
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
  const data = validate(await readBody(request));
  if (!data) return json({ error: "invalid_telemetry" }, 400);
  const payload = JSON.stringify(data);
  const signature = JSON.stringify([
    data.version,
    data.mode,
    data.pc_observation,
    data.gateway,
    data.targets.map((t) => [t.id, t.state]),
  ]);
  await env.DB.batch([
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
  return new Response(null, {
    status: 204,
    headers: { "Cache-Control": "no-store" },
  });
}
async function dashboard(request, env, now) {
  if (!(await authorized(request, env.PANEL_TOKEN)))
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
