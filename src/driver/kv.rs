//! Redis: a fast shared store for scripts, and a second home for saves.
//!
//! The game thread talks to Redis directly, with short timeouts. When Redis is down the
//! game does not wait for it again for a few seconds, and saves still reach the files.

use std::time::{Duration, Instant};

const TIMEOUT: Duration = Duration::from_millis(500);
const RETRY_AFTER: Duration = Duration::from_secs(5);

pub struct Kv {
    client: redis::Client,
    conn: Option<redis::Connection>,
    down_until: Option<Instant>,
    /// it did not answer the last time it was asked
    out: bool,
    /// that it stopped answering, or answers again, for the administrator ('errors'); once each time
    pub news: Option<&'static str>,
    /// saves go here too (MUD_REDIS_SAVES=0 keeps Redis for scripts only)
    pub saves: bool,
}

/// What scripts may do. The first argument is always a key, and the driver puts "mud:app:" in
/// front of it, so a script can only touch its own keys, never the saves.
const COMMANDS: &[&str] = &[
    "GET", "SET", "DEL", "EXISTS", "INCR", "INCRBY", "DECR", "DECRBY", "EXPIRE", "TTL", "HGET", "HSET", "HDEL", "HGETALL",
    "HINCRBY", "HLEN", "LPUSH", "RPUSH", "LPOP", "RPOP", "LRANGE", "LTRIM", "LLEN", "SADD", "SREM", "SMEMBERS", "SISMEMBER",
    "SCARD", "ZADD", "ZINCRBY", "ZRANGE", "ZREVRANGE", "ZSCORE", "ZREM", "ZCARD", "ZRANK", "ZREVRANK",
];

impl Kv {
    pub fn from_env() -> Option<Kv> {
        let url = std::env::var("MUD_REDIS_URL").ok().filter(|u| !u.is_empty())?;
        let client = match redis::Client::open(url.as_str()) {
            Ok(c) => c,
            Err(e) => {
                eprintln!("MUD_REDIS_URL: {e}");
                return None;
            }
        };
        let saves = crate::number("MUD_REDIS_SAVES", 1) != 0;
        let mut kv = Kv { client, conn: None, down_until: None, out: false, news: None, saves };
        match kv.connection() {
            Some(_) => println!("Redis connected{}.", if saves { ", saves are kept there too" } else { "" }),
            None => eprintln!("Redis is not answering yet; the game carries on with files and retries."),
        }
        Some(kv)
    }

    fn lost(&mut self) {
        self.conn = None;
        self.down_until = Some(Instant::now() + RETRY_AFTER);
        if !self.out {
            self.out = true;
            self.news = Some("Redis does not answer. The game goes on, and saves to its files; it keeps trying.");
        }
    }

    fn connection(&mut self) -> Option<&mut redis::Connection> {
        if self.conn.is_none() {
            if self.down_until.is_some_and(|t| Instant::now() < t) {
                return None;
            }
            let made = self.client.get_connection_with_timeout(TIMEOUT).and_then(|c| {
                c.set_read_timeout(Some(TIMEOUT))?;
                c.set_write_timeout(Some(TIMEOUT))?;
                Ok(c)
            });
            match made {
                Ok(c) => {
                    self.conn = Some(c);
                    self.down_until = None;
                    if self.out {
                        self.out = false;
                        self.news = Some("Redis answers again.");
                    }
                }
                Err(_) => self.lost(),
            }
        }
        self.conn.as_mut()
    }

    fn run(&mut self, command: &mut redis::Cmd) -> Result<redis::Value, String> {
        let conn = self.connection().ok_or("Redis is not available")?;
        match command.query::<redis::Value>(conn) {
            Ok(v) => Ok(v),
            Err(e) => {
                // a broken connection is dropped; an error from Redis itself is kept as it is
                if e.is_io_error() || e.is_connection_dropped() || e.is_timeout() {
                    eprintln!("Redis connection: {e:?}");
                    self.lost();
                    return Err("Redis is not available".into());
                }
                Err(format!("Redis: {e}"))
            }
        }
    }

    pub fn get_text(&mut self, key: &str) -> Option<String> {
        match self.run(redis::cmd("GET").arg(format!("mud:save:{key}"))) {
            Ok(redis::Value::BulkString(b)) => String::from_utf8(b).ok(),
            _ => None,
        }
    }

    pub fn set_text(&mut self, key: &str, text: &str) -> bool {
        match self.run(redis::cmd("SET").arg(format!("mud:save:{key}")).arg(text)) {
            Ok(_) => true,
            Err(e) => {
                eprintln!("{e}");
                false
            }
        }
    }

    /// A record store's mirror: one Redis hash per store.
    pub fn store_put(&mut self, store: &str, field: &str, text: &str) {
        let _ = self.run(redis::cmd("HSET").arg(format!("mud:store:{store}")).arg(field).arg(text));
    }

    pub fn store_remove(&mut self, store: &str, field: &str) {
        let _ = self.run(redis::cmd("HDEL").arg(format!("mud:store:{store}")).arg(field));
    }

    pub fn store_all(&mut self, store: &str) -> Vec<(String, String)> {
        match self.run(redis::cmd("HGETALL").arg(format!("mud:store:{store}"))) {
            Ok(redis::Value::Array(list)) => {
                let texts: Vec<String> = list.into_iter().filter_map(|v| match v {
                    redis::Value::BulkString(b) => String::from_utf8(b).ok(),
                    _ => None,
                }).collect();
                texts.chunks(2).filter(|c| c.len() == 2).map(|c| (c[0].clone(), c[1].clone())).collect()
            }
            Ok(redis::Value::Map(pairs)) => pairs.into_iter().filter_map(|(a, b)| match (a, b) {
                (redis::Value::BulkString(a), redis::Value::BulkString(b)) => Some((String::from_utf8(a).ok()?, String::from_utf8(b).ok()?)),
                _ => None,
            }).collect(),
            _ => vec![],
        }
    }

    pub fn delete_text(&mut self, key: &str) {
        let _ = self.run(redis::cmd("DEL").arg(format!("mud:save:{key}")));
    }

    /// The saved keys that start with a prefix, without the "mud:save:" in front.
    pub fn keys_with(&mut self, prefix: &str) -> Vec<String> {
        match self.run(redis::cmd("KEYS").arg(format!("mud:save:{prefix}*"))) {
            Ok(redis::Value::Array(list)) => list.into_iter().filter_map(|v| match v {
                redis::Value::BulkString(b) => String::from_utf8(b).ok().and_then(|k| k.strip_prefix("mud:save:").map(str::to_string)),
                _ => None,
            }).collect(),
            _ => vec![],
        }
    }

    /// For a script: the command is checked against the list and the key gets its prefix.
    pub fn script(&mut self, words: &[String]) -> Result<redis::Value, String> {
        let name = words.first().ok_or("no command")?.to_ascii_uppercase();
        if !COMMANDS.contains(&name.as_str()) {
            return Err(format!("the command {name} is not available"));
        }
        let key = words.get(1).ok_or("a key is needed")?;
        if key.is_empty() || key.len() > 200 {
            return Err("bad key".into());
        }
        // DEL and EXISTS take one key, so the prefix cannot be skipped by adding more
        if matches!(name.as_str(), "DEL" | "EXISTS") && words.len() != 2 {
            return Err(format!("{name} takes one key"));
        }
        let mut cmd = redis::cmd(&name);
        cmd.arg(format!("mud:app:{key}"));
        for w in &words[2..] {
            cmd.arg(w.as_str());
        }
        self.run(&mut cmd)
    }
}
