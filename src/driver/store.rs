//! The record store: one SQLite row per record, for daemons whose data grows with the number of players.
//!
//! A daemon keeps its data in a mapping, as before, and calls store_sync(name, mapping) after a change.
//! The driver serialises each record, compares it with what it last wrote, and writes only the records
//! that changed (and removes the ones that are gone), in one transaction. store_load(name) gives the
//! mapping back. Each object's records live under its uid, so a wizard's code has its own stores.
//! When Redis keeps saves, every written record is mirrored there as well, and the newer copy of a
//! record wins when it is read back.
//!
//! What is removed leaves a note behind (the table `gone`): a Redis that was away at that moment still has
//! the record, and it must not come back from there. The note goes a week after Redis was told.

use rusqlite::{params, Connection};
use serde_json::Value as Json;
use std::collections::hash_map::DefaultHasher;
use std::collections::HashMap;
use std::hash::{Hash, Hasher};

/// The largest single record. A store may hold any number of them.
pub const MAX_RECORD: usize = 1024 * 1024;

/// The notes about saves and data files (which are texts of their own in Redis) are kept under this name and whose they are.
pub const TEXT: &str = "text:";

const DAY: u64 = 24 * 3600 * 1000;

pub struct Store {
    conn: Connection,
    /// Redis keeps saves for this game, or did so once: what is removed has to be remembered
    mirrored: bool,
    /// store : (record key : hash of what was last written)
    written: HashMap<String, HashMap<String, u64>>,
}

fn hash(text: &str) -> u64 {
    let mut h = DefaultHasher::new();
    text.hash(&mut h);
    h.finish()
}

pub fn now_ms() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_millis() as u64)
}

impl Store {
    pub fn open(path: &std::path::Path, mirrored: bool) -> Result<Store, String> {
        if let Some(dir) = path.parent() {
            std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
        }
        let conn = Connection::open(path).map_err(|e| e.to_string())?;
        conn.execute_batch(
            "PRAGMA journal_mode = WAL;
             PRAGMA secure_delete = ON;
             PRAGMA synchronous = FULL;
             CREATE TABLE IF NOT EXISTS records (
                 store TEXT NOT NULL, key TEXT NOT NULL, value TEXT NOT NULL, at INTEGER NOT NULL,
                 PRIMARY KEY (store, key));
             CREATE TABLE IF NOT EXISTS gone (
                 store TEXT NOT NULL, key TEXT NOT NULL, at INTEGER NOT NULL, told INTEGER NOT NULL,
                 PRIMARY KEY (store, key));",
        )
        .map_err(|e| e.to_string())?;
        // the row without a name says that there was a Redis once
        if mirrored {
            conn.execute("INSERT OR IGNORE INTO gone (store, key, at, told) VALUES ('', '', 0, 2)", []).map_err(|e| e.to_string())?;
        }
        let mirrored = conn.query_row("SELECT COUNT(*) FROM gone WHERE store = ''", [], |r| r.get::<_, i64>(0)).unwrap_or(0) > 0;
        Ok(Store { conn, mirrored, written: HashMap::new() })
    }

    /// Removed records that Redis may still have: key and when.
    pub fn gone(&self, store: &str) -> HashMap<String, u64> {
        let Ok(mut stmt) = self.conn.prepare("SELECT key, at FROM gone WHERE store = ?1") else { return HashMap::new() };
        let rows = stmt.query_map(params![store], |r| Ok((r.get::<_, String>(0)?, r.get::<_, i64>(1)? as u64)));
        rows.map(|list| list.flatten().collect()).unwrap_or_default()
    }

    /// When a save or a data file was removed; 0 when it was not.
    pub fn text_gone(&self, whose: &str, key: &str) -> u64 {
        self.conn
            .query_row("SELECT at FROM gone WHERE store = ?1 AND key = ?2", params![format!("{TEXT}{whose}"), key], |r| r.get::<_, i64>(0))
            .unwrap_or(0) as u64
    }

    /// Notes that a save or a data file was removed.
    pub fn text_removed(&mut self, whose: &str, key: &str) {
        if self.mirrored {
            let store = format!("{TEXT}{whose}");
            if let Err(e) = note(&self.conn, &store, key, now_ms()).and_then(|_| trim(&self.conn, &store)) {
                eprintln!("store: {e}");
            }
        }
    }

    /// Some of what Redis has not been told yet.
    pub fn untold(&self) -> Vec<(String, String, u64)> {
        let Ok(mut stmt) = self.conn.prepare("SELECT store, key, at FROM gone WHERE told = 0 LIMIT 200") else { return vec![] };
        let rows = stmt.query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get::<_, i64>(2)? as u64)));
        rows.map(|list| list.flatten().collect()).unwrap_or_default()
    }

    pub fn told(&mut self, list: &[(String, String, u64)]) -> Result<(), String> {
        let tx = self.conn.transaction().map_err(|e| e.to_string())?;
        for (store, key, at) in list {
            tx.execute("UPDATE gone SET told = 1 WHERE store = ?1 AND key = ?2 AND at = ?3", params![store, key, *at as i64]).map_err(|e| e.to_string())?;
        }
        let now = now_ms();
        tx.execute("DELETE FROM gone WHERE (told = 1 AND at < ?1) OR (told = 0 AND at < ?2)", params![now.saturating_sub(7 * DAY) as i64, now.saturating_sub(365 * DAY) as i64])
            .map_err(|e| e.to_string())?;
        tx.commit().map_err(|e| e.to_string())
    }

    /// What was removed is gone from the disk as well, not only from the tables.
    pub fn tidy(&self) {
        self.conn.query_row("PRAGMA wal_checkpoint(TRUNCATE)", [], |_| Ok(())).ok();
    }

    /// How many bytes the stores hold whose names begin like this.
    pub fn size(&self, prefix: &str) -> u64 {
        self.conn
            .query_row("SELECT COALESCE(SUM(LENGTH(key) + LENGTH(value)), 0) FROM records WHERE SUBSTR(store, 1, LENGTH(?1)) = ?1", params![prefix], |r| r.get::<_, i64>(0))
            .unwrap_or(0) as u64
    }

    /// Every record of a store, as (key as JSON, value as JSON, when written).
    pub fn load(&mut self, store: &str) -> Result<Vec<(String, String, u64)>, String> {
        let mut stmt = self.conn.prepare("SELECT key, value, at FROM records WHERE store = ?1").map_err(|e| e.to_string())?;
        let rows = stmt
            .query_map(params![store], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, i64>(2)? as u64)))
            .map_err(|e| e.to_string())?
            .collect::<Result<Vec<_>, _>>()
            .map_err(|e| e.to_string())?;
        let seen = self.written.entry(store.to_string()).or_default();
        seen.clear();
        for (k, v, _) in &rows {
            seen.insert(k.clone(), hash(v));
        }
        Ok(rows)
    }

    /// Writes what changed. `records` is every (key, value) the daemon has now, or with `only`, the
    /// ones it touched (a touched key that is missing from `records` is removed).
    /// Returns (written, removed) so the caller can mirror them.
    #[allow(clippy::type_complexity)]
    pub fn sync(&mut self, store: &str, records: Vec<(String, String)>, only: Option<Vec<String>>)
        -> Result<(Vec<(String, String)>, Vec<String>), String> {
        let seen = self.written.entry(store.to_string()).or_default();
        let mut write = vec![];
        let mut keep: std::collections::HashSet<String> = std::collections::HashSet::new();
        for (k, v) in records {
            if v.len() > MAX_RECORD {
                return Err(format!("record {k} of {store} is too large to save"));
            }
            keep.insert(k.clone());
            if seen.get(&k) != Some(&hash(&v)) {
                write.push((k, v));
            }
        }
        let gone: Vec<String> = match &only {
            Some(touched) => touched.iter().filter(|k| !keep.contains(*k) && seen.contains_key(*k)).cloned().collect(),
            None => seen.keys().filter(|k| !keep.contains(*k)).cloned().collect(),
        };
        if write.is_empty() && gone.is_empty() {
            return Ok((write, gone));
        }
        let at = now_ms() as i64;
        let tx = self.conn.transaction().map_err(|e| e.to_string())?;
        for (k, v) in &write {
            tx.execute(
                "INSERT INTO records (store, key, value, at) VALUES (?1, ?2, ?3, ?4)
                 ON CONFLICT (store, key) DO UPDATE SET value = excluded.value, at = excluded.at",
                params![store, k, v, at],
            )
            .map_err(|e| e.to_string())?;
        }
        for k in &gone {
            if self.mirrored {
                // (never before the record itself, also when the clock was set back)
                let made = tx.query_row("SELECT at FROM records WHERE store = ?1 AND key = ?2", params![store, k], |r| r.get::<_, i64>(0)).unwrap_or(0) as u64;
                note(&tx, store, k, now_ms().max(made + 1000)).map_err(|e| e.to_string())?;
            }
            tx.execute("DELETE FROM records WHERE store = ?1 AND key = ?2", params![store, k]).map_err(|e| e.to_string())?;
        }
        if !gone.is_empty() {
            trim(&tx, store).map_err(|e| e.to_string())?;
        }
        tx.commit().map_err(|e| format!("store {store}: {e}"))?;
        let seen = self.written.entry(store.to_string()).or_default();
        for (k, v) in &write {
            seen.insert(k.clone(), hash(v));
        }
        for k in &gone {
            seen.remove(k);
        }
        Ok((write, gone))
    }
}

fn note(conn: &Connection, store: &str, key: &str, at: u64) -> rusqlite::Result<usize> {
    conn.execute(
        "INSERT INTO gone (store, key, at, told) VALUES (?1, ?2, ?3, 0) ON CONFLICT (store, key) DO UPDATE SET at = excluded.at, told = 0",
        params![store, key, at as i64],
    )
}

/// A wizard's code may remove as much as it likes; only its last thousand are remembered.
fn trim(conn: &Connection, store: &str) -> rusqlite::Result<usize> {
    if store.starts_with("root/") || store == "text:root" || store == "text:save" {
        return Ok(0);
    }
    conn.execute("DELETE FROM gone WHERE store = ?1 AND key NOT IN (SELECT key FROM gone WHERE store = ?1 ORDER BY at DESC LIMIT 1000)", params![store])
}

/// A record as it is mirrored in Redis: {"at": ms, "value": ...}
pub fn wrap(value: &str, at: u64) -> String {
    format!("{{\"at\":{at},\"value\":{value}}}")
}

pub fn unwrap(text: &str) -> Option<(u64, String)> {
    let j: Json = serde_json::from_str(text).ok()?;
    Some((j.get("at")?.as_u64()?, j.get("value")?.to_string()))
}
