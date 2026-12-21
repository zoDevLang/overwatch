-- SQLite schema. Run with PRAGMA foreign_keys = ON. Timestamps are UTC ISO-8601 text.

CREATE TABLE users (
  id TEXT PRIMARY KEY,
  username TEXT NOT NULL UNIQUE,
  password_hash TEXT NOT NULL,
  disabled INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL
);

CREATE TABLE roles (
  id TEXT PRIMARY KEY,
  name TEXT NOT NULL UNIQUE
);

CREATE TABLE workspaces (
  id TEXT PRIMARY KEY,
  name TEXT NOT NULL UNIQUE
);

CREATE TABLE workspace_members (
  workspace_id TEXT NOT NULL REFERENCES workspaces(id) ON DELETE CASCADE,
  user_id TEXT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  role_id TEXT NOT NULL REFERENCES roles(id),
  PRIMARY KEY (workspace_id, user_id)
);

CREATE TABLE device_groups (
  id TEXT PRIMARY KEY,
  workspace_id TEXT NOT NULL REFERENCES workspaces(id) ON DELETE CASCADE,
  name TEXT NOT NULL,
  UNIQUE (workspace_id, name),
  UNIQUE (id, workspace_id)
);

CREATE TABLE devices (
  id TEXT PRIMARY KEY,
  workspace_id TEXT NOT NULL REFERENCES workspaces(id),
  group_id TEXT,
  display_name TEXT NOT NULL,
  device_type TEXT NOT NULL,
  fingerprint TEXT NOT NULL,
  os_name TEXT,
  os_version TEXT,
  monitoring_permissions TEXT NOT NULL DEFAULT '{}',
  registered_at TEXT NOT NULL,
  last_seen_at TEXT,
  connection_status TEXT NOT NULL DEFAULT 'offline' CHECK (connection_status IN ('online','offline')),
  revoked_at TEXT,
  FOREIGN KEY (group_id, workspace_id) REFERENCES device_groups(id, workspace_id)
);
CREATE INDEX devices_workspace ON devices(workspace_id, display_name);

CREATE TABLE device_agents (
  device_id TEXT PRIMARY KEY REFERENCES devices(id) ON DELETE CASCADE,
  cert_fingerprint TEXT NOT NULL UNIQUE,
  agent_version TEXT NOT NULL,
  protocol_version INTEGER NOT NULL
);

CREATE TABLE device_baselines (
  id TEXT PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  snapshot TEXT NOT NULL,
  approved_by TEXT NOT NULL REFERENCES users(id),
  approved_at TEXT NOT NULL
);
CREATE INDEX baselines_device ON device_baselines(device_id, approved_at);

CREATE TABLE hardware_inventory (
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  kind TEXT NOT NULL,
  slot TEXT NOT NULL,
  properties TEXT NOT NULL,
  collected_at TEXT NOT NULL,
  PRIMARY KEY (device_id, kind, slot)
);

CREATE TABLE software_inventory (
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  name TEXT NOT NULL,
  version TEXT NOT NULL DEFAULT '',
  collected_at TEXT NOT NULL,
  PRIMARY KEY (device_id, name, version)
);

CREATE TABLE storage_inventory (
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  mount_point TEXT NOT NULL,
  filesystem TEXT,
  media_type TEXT NOT NULL DEFAULT 'unknown' CHECK (media_type IN ('ssd','hdd','unknown')),
  total_bytes INTEGER NOT NULL,
  free_bytes INTEGER NOT NULL,
  collected_at TEXT NOT NULL,
  PRIMARY KEY (device_id, mount_point)
);

CREATE TABLE file_monitoring_rules (
  id TEXT PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  directory TEXT NOT NULL,
  enabled_by TEXT NOT NULL REFERENCES users(id),
  enabled_at TEXT NOT NULL,
  UNIQUE (device_id, directory)
);

CREATE TABLE change_events (
  id TEXT PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  category TEXT NOT NULL,
  property TEXT NOT NULL,
  previous_value TEXT,
  new_value TEXT,
  detected_at TEXT NOT NULL,
  confidence REAL NOT NULL CHECK (confidence BETWEEN 0 AND 1),
  review_status TEXT NOT NULL DEFAULT 'pending'
    CHECK (review_status IN ('pending','acknowledged','expected','suspicious')),
  reviewed_by TEXT REFERENCES users(id),
  reviewed_at TEXT
);
CREATE INDEX changes_pending ON change_events(device_id, review_status);

CREATE TABLE alerts (
  id TEXT PRIMARY KEY,
  workspace_id TEXT NOT NULL REFERENCES workspaces(id) ON DELETE CASCADE,
  device_id TEXT REFERENCES devices(id) ON DELETE CASCADE,
  change_event_id TEXT REFERENCES change_events(id) ON DELETE CASCADE,
  kind TEXT NOT NULL,
  severity TEXT NOT NULL CHECK (severity IN ('info','warning','critical')),
  message TEXT NOT NULL,
  created_at TEXT NOT NULL
);
CREATE INDEX alerts_workspace ON alerts(workspace_id, created_at);

CREATE TABLE device_connections (
  id INTEGER PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  connected_at TEXT NOT NULL,
  disconnected_at TEXT
);
CREATE INDEX connections_device ON device_connections(device_id, connected_at);

CREATE TABLE audit_records (
  id INTEGER PRIMARY KEY,
  user_id TEXT REFERENCES users(id),
  action TEXT NOT NULL,
  target TEXT NOT NULL,
  at TEXT NOT NULL
);
CREATE INDEX audit_at ON audit_records(at);

CREATE TABLE remote_sessions (
  id TEXT PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id),
  requested_by TEXT NOT NULL REFERENCES users(id),
  approved_at TEXT,
  started_at TEXT,
  ended_at TEXT
);

CREATE TABLE settings (
  key TEXT PRIMARY KEY,
  value TEXT NOT NULL
);
