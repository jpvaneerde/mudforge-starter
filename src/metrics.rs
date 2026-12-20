//! Numbers for Prometheus, kept in plain atomics so the web thread can read them while the game runs.
use std::sync::atomic::{AtomicU64, Ordering::Relaxed};

pub static PLAYERS: AtomicU64 = AtomicU64::new(0);
pub static CONNECTIONS: AtomicU64 = AtomicU64::new(0);
pub static OBJECTS: AtomicU64 = AtomicU64::new(0);
pub static MEMORY: AtomicU64 = AtomicU64::new(0);
pub static COMMANDS: AtomicU64 = AtomicU64::new(0);
pub static ERRORS: AtomicU64 = AtomicU64::new(0);
pub static TIMEOUTS: AtomicU64 = AtomicU64::new(0);
pub static SLOW: AtomicU64 = AtomicU64::new(0);
pub static TICK_MS: AtomicU64 = AtomicU64::new(0);
pub static TICK_MAX_MS: AtomicU64 = AtomicU64::new(0);
pub static SLOWEST_MS: AtomicU64 = AtomicU64::new(0);
pub static UPTIME: AtomicU64 = AtomicU64::new(0);

pub fn render() -> String {
    let rows: [(&str, &str, &str, &AtomicU64); 12] = [
        ("mud_players", "gauge", "Players in the world", &PLAYERS),
        ("mud_connections", "gauge", "Open connections", &CONNECTIONS),
        ("mud_objects", "gauge", "Objects in memory", &OBJECTS),
        ("mud_memory_bytes", "gauge", "Memory used by the process", &MEMORY),
        ("mud_commands_total", "counter", "Commands and call-outs run", &COMMANDS),
        ("mud_lpc_errors_total", "counter", "LPC errors", &ERRORS),
        ("mud_lpc_timeouts_total", "counter", "LPC runs stopped by the time limit", &TIMEOUTS),
        ("mud_lpc_slow_total", "counter", "LPC runs slower than the slow limit", &SLOW),
        ("mud_tick_ms", "gauge", "Time the last tick took", &TICK_MS),
        ("mud_tick_max_ms", "gauge", "Slowest tick since start", &TICK_MAX_MS),
        ("mud_lpc_slowest_ms", "gauge", "Slowest LPC run since start", &SLOWEST_MS),
        ("mud_uptime_seconds", "gauge", "Seconds since the driver started", &UPTIME),
    ];
    let mut out = String::new();
    for (name, kind, help, v) in rows {
        out.push_str(&format!("# HELP {name} {help}\n# TYPE {name} {kind}\n{name} {}\n", v.load(Relaxed)));
    }
    out
}
