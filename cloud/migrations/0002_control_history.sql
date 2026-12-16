CREATE TABLE IF NOT EXISTS sessions (
 digest TEXT PRIMARY KEY, expires_at INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS sessions_expiry ON sessions(expires_at);
CREATE TABLE IF NOT EXISTS commands (
 id TEXT PRIMARY KEY, action TEXT NOT NULL CHECK(action IN ('wake','auto','manual')),
 created_at INTEGER NOT NULL, expires_at INTEGER NOT NULL,
 status TEXT NOT NULL CHECK(status IN ('queued','dispatched','confirmed','failed','expired','uncertain')),
 result TEXT, finished_at INTEGER
);
CREATE UNIQUE INDEX IF NOT EXISTS one_active_command ON commands((1)) WHERE status IN ('queued','dispatched');
CREATE INDEX IF NOT EXISTS commands_created ON commands(created_at);
CREATE INDEX IF NOT EXISTS commands_expiry ON commands(status,expires_at);
CREATE TABLE IF NOT EXISTS minute_samples (
 minute INTEGER PRIMARY KEY, pc TEXT NOT NULL, gateway TEXT NOT NULL,
 internet TEXT NOT NULL, uptime_ms INTEGER NOT NULL, reboot INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE IF NOT EXISTS power_events (
 id TEXT PRIMARY KEY, start_ms INTEGER NOT NULL, end_ms INTEGER NOT NULL,
 CHECK(end_ms > start_ms)
);
CREATE INDEX IF NOT EXISTS power_events_start ON power_events(start_ms);
