CREATE TABLE IF NOT EXISTS inventory_devices (
 network INTEGER NOT NULL, ip INTEGER NOT NULL, mac TEXT NOT NULL,
 first_seen INTEGER NOT NULL, last_seen INTEGER NOT NULL,
 last_response INTEGER, evidence INTEGER NOT NULL,
 role TEXT NOT NULL, alias TEXT NOT NULL DEFAULT '',
 PRIMARY KEY(network,ip,mac)
);
CREATE INDEX IF NOT EXISTS inventory_seen ON inventory_devices(last_seen);
CREATE TABLE IF NOT EXISTS inventory_scope (
 id INTEGER PRIMARY KEY CHECK(id=1), supported INTEGER NOT NULL,
 network INTEGER, mask INTEGER, observed_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS router_inventory (
 ip INTEGER NOT NULL, mac TEXT NOT NULL, name TEXT NOT NULL, vendor TEXT NOT NULL,
 connection TEXT NOT NULL, segment TEXT NOT NULL, observed_at INTEGER NOT NULL,
 PRIMARY KEY(ip,mac)
);
