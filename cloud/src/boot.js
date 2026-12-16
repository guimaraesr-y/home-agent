const reasons = new Set([
  "power_on",
  "hardware_watchdog",
  "exception",
  "software_watchdog",
  "software_restart",
  "deep_sleep",
  "external_reset",
  "unknown",
]);
export function validateBoot(input) {
  if (
    typeof input.boot_id !== "string" ||
    !/^[a-f0-9]{16}$/.test(input.boot_id) ||
    !reasons.has(input.reset_reason)
  )
    return {};
  return { boot_id: input.boot_id, reset_reason: input.reset_reason };
}
export function bootStatements(db, data, now) {
  if (!data.boot_id) return [];
  // A boot identifier is diagnostic, not authentication. Initial observation is not a reboot assertion.
  const estimated = data.uptime_ms < 86400000 ? now - data.uptime_ms : null;
  return [
    db
      .prepare(
        "INSERT OR IGNORE INTO boot_events(boot_id,observed_at,estimated_start_ms,reason,previous_seen_ms,previous_boot_id) VALUES(?,?,?,?,(SELECT observed_at FROM snapshot WHERE id=1),(SELECT json_extract(payload,'$.boot_id') FROM snapshot WHERE id=1))",
      )
      .bind(data.boot_id, now, estimated, data.reset_reason),
    db
      .prepare("DELETE FROM boot_events WHERE observed_at<? AND boot_id!=?")
      .bind(now - 90 * 86400000, data.boot_id),
  ];
}
export async function bootHistory(db, start, end) {
  const result = await db
    .prepare(
      "SELECT boot_id,observed_at,estimated_start_ms,reason,previous_seen_ms,previous_boot_id FROM boot_events WHERE observed_at>=? AND observed_at<? ORDER BY observed_at DESC LIMIT 100",
    )
    .bind(start, end)
    .all();
  return result.results;
}
