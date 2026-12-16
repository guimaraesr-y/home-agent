const DAY = 86400000;
const integer = (v, min, max) => Number.isInteger(v) && v >= min && v <= max;
const uint = (v) => integer(v, 0, 0xffffffff);
const privateIp = (ip) =>
  uint(ip) && (ip >>> 24 === 10 || ip >>> 20 === 0xac1 || ip >>> 16 === 0xc0a8);
const macValid = (mac) =>
  typeof mac === "string" &&
  /^[0-9a-f]{12}$/.test(mac) &&
  mac !== "000000000000" &&
  !(parseInt(mac.slice(0, 2), 16) & 1);
export function validateInventory(input) {
  if (
    !input ||
    typeof input !== "object" ||
    !Array.isArray(input.devices) ||
    input.devices.length > 6
  )
    return null;
  if (input.supported === false)
    return input.devices.length ? null : { supported: false, devices: [] };
  const { network, mask, own, gateway, pc } = input;
  if (
    input.supported !== true ||
    ![network, mask, own, gateway, pc].every(uint)
  )
    return null;
  const host = ~mask >>> 0;
  if (
    host < 3 ||
    host > 1023 ||
    (host & (host + 1)) !== 0 ||
    !privateIp(network) ||
    !privateIp((network | host) >>> 0) ||
    (network & mask) >>> 0 !== network
  )
    return null;
  const inScope = (ip) =>
    uint(ip) &&
    (ip & mask) >>> 0 === network &&
    ip !== network &&
    ip !== (network | host) >>> 0;
  if (!inScope(own)) return null;
  const devices = [];
  for (const v of input.devices) {
    if (
      !Array.isArray(v) ||
      v.length !== 4 ||
      !inScope(v[0]) ||
      !macValid(v[1]) ||
      !integer(v[2], 0, 2) ||
      !integer(v[3], 0, 1800000) ||
      (v[2] === 2 && v[0] !== own)
    )
      return null;
    const role =
      v[2] === 2
        ? "agent"
        : v[0] === gateway
          ? "gateway"
          : v[0] === pc
            ? "pc_address"
            : "other";
    devices.push({ ip: v[0], mac: v[1], evidence: v[2], age: v[3], role });
  }
  return { supported: true, network, mask, devices };
}
export function inventoryStatements(db, input, now) {
  const batch = validateInventory(input);
  if (!batch) return [];
  const statements = [
    db
      .prepare(
        "INSERT INTO inventory_scope(id,supported,network,mask,observed_at) VALUES(1,?,?,?,?) ON CONFLICT(id) DO UPDATE SET supported=excluded.supported,network=excluded.network,mask=excluded.mask,observed_at=excluded.observed_at",
      )
      .bind(
        batch.supported ? 1 : 0,
        batch.network ?? null,
        batch.mask ?? null,
        now,
      ),
  ];
  for (const v of batch.devices) {
    const seen = now - v.age;
    statements.push(
      db
        .prepare(
          "INSERT INTO inventory_devices(network,ip,mac,first_seen,last_seen,last_response,evidence,role) VALUES(?,?,?,?,?,?,?,?) ON CONFLICT(network,ip,mac) DO UPDATE SET first_seen=min(first_seen,excluded.first_seen),last_seen=max(last_seen,excluded.last_seen),last_response=CASE WHEN excluded.last_response IS NULL THEN last_response ELSE max(coalesce(last_response,0),excluded.last_response) END,evidence=CASE WHEN excluded.last_seen>=last_seen THEN excluded.evidence ELSE evidence END,role=CASE WHEN excluded.last_seen>=last_seen THEN excluded.role ELSE role END",
        )
        .bind(
          batch.network,
          v.ip,
          v.mac,
          seen,
          seen,
          v.evidence ? seen : null,
          v.evidence,
          v.role,
        ),
    );
  }
  statements.push(
    db
      .prepare("DELETE FROM inventory_devices WHERE last_seen<?")
      .bind(now - 30 * DAY),
  );
  return statements;
}
export async function readInventory(db, now) {
  const scope = await db
    .prepare(
      "SELECT supported,network,mask,observed_at FROM inventory_scope WHERE id=1",
    )
    .first();
  const rows = scope?.supported
    ? await db
        .prepare(
          "SELECT ip,mac,first_seen,last_seen,last_response,evidence,role,alias FROM inventory_devices WHERE network=? AND ip>? AND ip<? AND last_seen>=? ORDER BY last_seen DESC LIMIT 1025",
        )
        .bind(
          scope.network,
          scope.network,
          (scope.network | ~scope.mask) >>> 0,
          now - 30 * DAY,
        )
        .all()
    : { results: [] };
  const imported = await db
    .prepare(
      "SELECT ip,mac,name,vendor,connection,segment,observed_at FROM router_inventory WHERE observed_at>=? ORDER BY observed_at DESC LIMIT 1025",
    )
    .bind(now - 30 * DAY)
    .all();
  return {
    scope,
    server_time: now,
    devices: rows.results.slice(0, 1024),
    router_devices: imported.results.slice(0, 1024),
    truncated: rows.results.length > 1024 || imported.results.length > 1024,
  };
}
export async function renameInventory(db, body) {
  if (
    !body ||
    !privateIp(body.network) ||
    !privateIp(body.ip) ||
    !macValid(body.mac) ||
    typeof body.alias !== "string" ||
    body.alias.length > 64 ||
    /[\x00-\x1f\x7f]/.test(body.alias)
  )
    return false;
  return !!(await db
    .prepare(
      "UPDATE inventory_devices SET alias=? WHERE network=? AND ip=? AND mac=? RETURNING ip",
    )
    .bind(body.alias.trim(), body.network, body.ip, body.mac)
    .first());
}
// Optional import from a trusted router export: observations, never scan instructions.
export async function importRouter(db, body, now) {
  if (
    !Array.isArray(body?.devices) ||
    body.devices.length < 1 ||
    body.devices.length > 30
  )
    return false;
  const rows = [];
  for (const v of body.devices) {
    if (!v || !privateIp(v.ip) || !macValid(v.mac)) return false;
    const fields = [
      v.name ?? "",
      v.vendor ?? "",
      v.connection ?? "",
      v.segment ?? "",
    ];
    if (
      fields.some(
        (x) =>
          typeof x !== "string" || x.length > 80 || /[\x00-\x1f\x7f]/.test(x),
      )
    )
      return false;
    rows.push(
      db
        .prepare(
          "INSERT INTO router_inventory(ip,mac,name,vendor,connection,segment,observed_at) VALUES(?,?,?,?,?,?,?) ON CONFLICT(ip,mac) DO UPDATE SET name=excluded.name,vendor=excluded.vendor,connection=excluded.connection,segment=excluded.segment,observed_at=excluded.observed_at",
        )
        .bind(v.ip, v.mac, ...fields, now),
    );
  }
  rows.push(
    db
      .prepare("DELETE FROM router_inventory WHERE observed_at<?")
      .bind(now - 30 * DAY),
  );
  await db.batch(rows);
  return true;
}
