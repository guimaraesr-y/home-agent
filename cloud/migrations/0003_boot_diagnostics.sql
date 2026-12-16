CREATE TABLE IF NOT EXISTS boot_events (
 boot_id TEXT PRIMARY KEY,
 observed_at INTEGER NOT NULL,
 estimated_start_ms INTEGER,
 reason TEXT NOT NULL,
 previous_seen_ms INTEGER,
 previous_boot_id TEXT
);
CREATE INDEX IF NOT EXISTS boot_events_observed ON boot_events(observed_at);
