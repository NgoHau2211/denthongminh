CREATE TABLE IF NOT EXISTS sensor_readings (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL,
  timestamp INTEGER NOT NULL,
  brightness_pct REAL NOT NULL,
  presence INTEGER NOT NULL,
  moving_energy INTEGER,
  static_energy INTEGER,
  moving_distance_cm INTEGER,
  static_distance_cm INTEGER,
  lamp_state INTEGER NOT NULL,
  mode TEXT NOT NULL,
  radar_online INTEGER NOT NULL,
  rssi INTEGER,
  payload TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_sensor_device_time
  ON sensor_readings(device_id, timestamp);

CREATE TABLE IF NOT EXISTS lamp_events (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL,
  timestamp INTEGER NOT NULL,
  old_state INTEGER NOT NULL,
  new_state INTEGER NOT NULL,
  reason TEXT NOT NULL,
  mode TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS settings (
  key TEXT PRIMARY KEY,
  value TEXT NOT NULL,
  updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS baseline_sessions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL,
  start_time INTEGER NOT NULL,
  end_time INTEGER,
  status TEXT NOT NULL,
  sample_count INTEGER NOT NULL DEFAULT 0,
  mean_value REAL,
  deviation REAL
);

CREATE TABLE IF NOT EXISTS system_logs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  timestamp INTEGER NOT NULL,
  severity TEXT NOT NULL,
  source TEXT NOT NULL,
  message TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS users (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  username TEXT NOT NULL UNIQUE COLLATE NOCASE,
  password_hash TEXT NOT NULL,
  password_salt TEXT NOT NULL,
  role TEXT NOT NULL CHECK(role IN ('admin', 'user')),
  created_at INTEGER NOT NULL,
  last_login_at INTEGER
);

CREATE TABLE IF NOT EXISTS auth_events (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  username TEXT NOT NULL,
  event TEXT NOT NULL,
  timestamp INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_auth_events_time
  ON auth_events(timestamp);

CREATE TABLE IF NOT EXISTS activity_events (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL DEFAULT '',
  username TEXT NOT NULL DEFAULT '',
  timestamp INTEGER NOT NULL,
  event_type TEXT NOT NULL,
  description TEXT NOT NULL,
  mode TEXT NOT NULL DEFAULT ''
);

CREATE INDEX IF NOT EXISTS idx_activity_device_time
  ON activity_events(device_id, timestamp);

CREATE TABLE IF NOT EXISTS devices (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  owner_username TEXT NOT NULL COLLATE NOCASE,
  device_id TEXT NOT NULL UNIQUE COLLATE NOCASE,
  name TEXT NOT NULL,
  location TEXT NOT NULL DEFAULT '',
  created_at INTEGER NOT NULL,
  updated_at INTEGER NOT NULL,
  product_code TEXT NOT NULL DEFAULT 'ESP32_SMARTLIGHT',
  FOREIGN KEY(owner_username) REFERENCES users(username) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_devices_owner
  ON devices(owner_username);

CREATE TABLE IF NOT EXISTS products (
  product_code TEXT PRIMARY KEY,
  name TEXT NOT NULL,
  description TEXT NOT NULL,
  enabled INTEGER NOT NULL DEFAULT 1
);

INSERT OR IGNORE INTO products(product_code,name,description,enabled)
VALUES ('ESP32_SMARTLIGHT','ESP32 Smart Light',
        'Bộ điều khiển đèn, cảm biến ánh sáng và radar hiện diện',1);
