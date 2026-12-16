import { bootHistory } from "./boot.js";
const DAY = 86400000;
const MINUTE = 60000;
const state = (v) => (["reachable", "unreachable"].includes(v) ? v : "unknown");
export function sampleStatements(db, data, now) {
  const minute = Math.floor(now / MINUTE);
  // One observation per minute. A reboot is evidence of reset, not of mains failure.
  return [
    db
      .prepare(
        "INSERT INTO minute_samples(minute,pc,gateway,internet,uptime_ms,reboot) VALUES(?,?,?,?,?,CASE WHEN EXISTS(SELECT 1 FROM snapshot WHERE id=1 AND (CASE WHEN json_extract(payload,'$.boot_id') IS NOT NULL AND ? IS NOT NULL THEN json_extract(payload,'$.boot_id')!=? ELSE json_extract(payload,'$.uptime_ms')>? AND NOT (json_extract(payload,'$.uptime_ms')>4294900000 AND ?<120000) END)) THEN 1 ELSE 0 END) ON CONFLICT(minute) DO UPDATE SET pc=excluded.pc,gateway=excluded.gateway,internet=excluded.internet,uptime_ms=excluded.uptime_ms,reboot=max(minute_samples.reboot,excluded.reboot)",
      )
      .bind(
        minute,
        state(data.pc_observation),
        state(data.gateway),
        "reachable",
        data.uptime_ms,
        data.boot_id ?? null,
        data.boot_id ?? null,
        data.uptime_ms,
        data.uptime_ms,
      ),
    ...data.internet_failures.map((m) =>
      db
        .prepare(
          "INSERT OR IGNORE INTO minute_samples(minute,pc,gateway,internet,uptime_ms,reboot) VALUES(?,'unknown','reachable','unreachable',0,0)",
        )
        .bind(m),
    ),
    db
      .prepare("DELETE FROM minute_samples WHERE minute < ?")
      .bind(minute - 90 * 1440),
  ];
}
export async function history(db, days, now) {
  if (![1, 7, 30].includes(days)) return null;
  const step = days === 1 ? 60 : 1440;
  const end = Math.floor(now / MINUTE) + 1;
  const start = end - days * 1440;
  const firstBucket = Math.floor(start / step) * step;
  const rows = await db
    .prepare(
      "SELECT CAST(minute / ? AS INTEGER)*? AS bucket, COUNT(*) AS observed, SUM(pc='reachable') AS pc_up,SUM(pc='unreachable') AS pc_down,SUM(gateway='reachable') AS gateway_up,SUM(gateway='unreachable') AS gateway_down,SUM(internet='reachable') AS internet_up,SUM(internet='unreachable') AS internet_down,SUM(reboot) AS reboots FROM minute_samples WHERE minute>=? AND minute<? GROUP BY bucket ORDER BY bucket",
    )
    .bind(step, step, start, end)
    .all();
  const power = await db
    .prepare(
      "SELECT id,start_ms,end_ms FROM power_events WHERE start_ms<? AND end_ms>? ORDER BY start_ms",
    )
    .bind(now, start * MINUTE)
    .all();
  const map = new Map(rows.results.map((r) => [r.bucket, r]));
  const buckets = [];
  for (let b = firstBucket; b < end; b += step) {
    const r = map.get(b) || {};
    const from = Math.max(b, start) * MINUTE;
    const to = Math.min(b + step, end) * MINUTE;
    const expected = (to - from) / MINUTE;
    const intervals = power.results
      .map((p) => [Math.max(p.start_ms, from), Math.min(p.end_ms, to, now)])
      .filter(([s, e]) => e > s)
      .sort((a, b) => a[0] - b[0]);
    let confirmed = 0,
      last = -Infinity;
    for (const [s, e] of intervals) {
      confirmed += Math.max(0, e - Math.max(s, last));
      last = Math.max(last, e);
    }
    buckets.push({
      start_ms: from,
      minutes: expected,
      observed: r.observed || 0,
      pc_up: r.pc_up || 0,
      pc_down: r.pc_down || 0,
      gateway_up: r.gateway_up || 0,
      gateway_down: r.gateway_down || 0,
      internet_up: r.internet_up || 0,
      internet_down: r.internet_down || 0,
      reboots: r.reboots || 0,
      power_outage_ms: confirmed,
    });
  }
  const gaps = await db
    .prepare(
      "WITH beats AS (SELECT minute,reboot,LAG(minute) OVER(ORDER BY minute) AS previous FROM minute_samples WHERE minute>=? AND minute<? AND internet='reachable') SELECT previous,minute,reboot FROM beats WHERE minute-previous>2 ORDER BY minute DESC LIMIT 50",
    )
    .bind(start, end)
    .all();
  return {
    days,
    buckets,
    power_events: power.results,
    boot_events: await bootHistory(db, start * MINUTE, end * MINUTE),
    gaps: gaps.results.map((g) => ({
      last_seen_ms: g.previous * MINUTE,
      returned_ms: g.minute * MINUTE,
      reboot_observed: !!g.reboot,
    })),
  };
}
export async function recordPower(db, body, now) {
  const { start_ms: start, end_ms: end } = body || {};
  if (
    !Number.isSafeInteger(start) ||
    !Number.isSafeInteger(end) ||
    start < now - 90 * DAY ||
    end > now ||
    end <= start
  )
    return null;
  const id = crypto.randomUUID();
  await db
    .prepare("INSERT INTO power_events(id,start_ms,end_ms) VALUES(?,?,?)")
    .bind(id, start, end)
    .run();
  return { id, start_ms: start, end_ms: end };
}

export async function removePower(db, id) {
  if (typeof id !== "string" || !/^[a-f0-9-]{36}$/.test(id)) return false;
  const row = await db
    .prepare("DELETE FROM power_events WHERE id=? RETURNING id")
    .bind(id)
    .first();
  return !!row;
}
