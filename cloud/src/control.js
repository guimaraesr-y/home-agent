const ACTIONS = new Set(["wake", "auto", "manual"]);
const RESULTS = new Set([
  "packet_sent",
  "mode_persisted",
  "already_reachable",
  "invalid_monitor",
  "rate_limited",
  "send_failed",
  "persistence_failed",
  "busy",
]);
const ID = /^[a-f0-9]{32}$/;
const TTL = 120000;
const STALE = 90000;
export function parseAck(value) {
  if (
    !value ||
    typeof value.id !== "string" ||
    !ID.test(value.id) ||
    !RESULTS.has(value.result)
  )
    return null;
  return { id: value.id, result: value.result };
}
export async function expireCommands(db, now) {
  await db.batch([
    db
      .prepare(
        "UPDATE commands SET status='expired',finished_at=? WHERE status='queued' AND expires_at<=?",
      )
      .bind(now, now),
    db
      .prepare(
        "UPDATE commands SET status='uncertain',finished_at=? WHERE status='dispatched' AND expires_at<=?",
      )
      .bind(now, now),
    db
      .prepare(
        "DELETE FROM commands WHERE created_at<? AND status NOT IN ('queued','dispatched')",
      )
      .bind(now - 90 * 86400000),
  ]);
}
export async function acknowledge(db, ack, now) {
  if (!ack) return;
  const ok = ["packet_sent", "mode_persisted", "already_reachable"].includes(
    ack.result,
  );
  await db
    .prepare(
      "UPDATE commands SET status=?,result=?,finished_at=? WHERE id=? AND status IN ('dispatched','uncertain') AND ((action='wake' AND ?!='mode_persisted') OR (action IN ('auto','manual') AND ? NOT IN ('packet_sent','already_reachable')))",
    )
    .bind(
      ok ? "confirmed" : "failed",
      ack.result,
      now,
      ack.id,
      ack.result,
      ack.result,
    )
    .run();
}
export async function claim(db, now) {
  // At-most-once delivery. A lost response is uncertain, never automatically replayed.
  return db
    .prepare(
      "UPDATE commands SET status='dispatched' WHERE id=(SELECT id FROM commands WHERE status='queued' AND expires_at>? ORDER BY created_at LIMIT 1) AND status='queued' RETURNING id,action,expires_at",
    )
    .bind(now)
    .first();
}
export async function enqueue(db, action, now) {
  if (!ACTIONS.has(action)) return { error: "invalid_action", status: 400 };
  await expireCommands(db, now);
  const id = crypto.randomUUID().replaceAll("-", "");
  // Insertion and freshness / capability / concurrency checks are one SQL statement.
  const row = await db
    .prepare(
      "INSERT OR IGNORE INTO commands(id,action,created_at,expires_at,status) SELECT ?,?,?,?,'queued' WHERE EXISTS(SELECT 1 FROM snapshot WHERE id=1 AND observed_at>=? AND json_extract(payload,'$.control')=1) AND NOT EXISTS(SELECT 1 FROM commands WHERE status IN ('queued','dispatched')) RETURNING id,action,status,expires_at",
    )
    .bind(id, action, now, now + TTL, now - STALE)
    .first();
  return row
    ? { command: row, status: 202 }
    : { error: "offline_unsupported_or_busy", status: 409 };
}
export async function recentCommands(db, now) {
  await expireCommands(db, now);
  const result = await db
    .prepare(
      "SELECT id,action,status,result,created_at,expires_at,finished_at FROM commands ORDER BY created_at DESC LIMIT 15",
    )
    .all();
  return result.results;
}
