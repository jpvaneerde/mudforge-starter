//! Looks after the saves: one game at a time on a folder of saves, and a copy of them every day.
use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant};

/// held for as long as the game runs; the system lets go of it when the process ends, however it ends
static LOCK: OnceLock<std::fs::File> = OnceLock::new();
/// what went wrong with a copy, for the game to tell the administrator
pub static TROUBLE: Mutex<Option<String>> = Mutex::new(None);

/// Makes sure that no other game uses these saves. One that is just stopping gets a moment to finish (MUD_LOCK_WAIT, seconds).
pub fn lock(lib: &Path) -> Result<(), String> {
    let data = lib.join("data");
    std::fs::create_dir_all(&data).map_err(|e| format!("cannot make {}: {e}", data.display()))?;
    let file = std::fs::File::create(data.join(".lock")).map_err(|e| format!("cannot write in {}: {e}", data.display()))?;
    let (began, wait) = (Instant::now(), Duration::from_secs(crate::number("MUD_LOCK_WAIT", 30)));
    let mut told = false;
    loop {
        match file.try_lock() {
            Ok(()) => break,
            Err(std::fs::TryLockError::WouldBlock) if began.elapsed() < wait => {
                if !told {
                    eprintln!("another copy of the game uses the saves in {}: waiting for it to stop", data.display());
                    told = true;
                }
                std::thread::sleep(Duration::from_millis(200));
            }
            Err(std::fs::TryLockError::WouldBlock) => {
                return Err(format!("another copy of the game uses the saves in {}. Two would write over each other's: stop that one first", data.display()));
            }
            // some network disks know no locks
            Err(std::fs::TryLockError::Error(e)) => {
                eprintln!("the saves cannot be locked here ({e}): take care that only one copy of the game runs");
                break;
            }
        }
    }
    LOCK.set(file).ok();
    Ok(())
}

fn copy(from: &Path, to: &Path) -> Result<(), String> {
    let bad = |e: std::io::Error| format!("{}: {e}", from.display());
    std::fs::create_dir_all(to).map_err(bad)?;
    for entry in std::fs::read_dir(from).map_err(bad)?.flatten() {
        let (path, name) = (entry.path(), entry.file_name().to_string_lossy().to_string());
        let Ok(kind) = entry.file_type() else { continue };
        if kind.is_dir() {
            copy(&path, &to.join(&name))?;
        } else if kind.is_file() && !name.ends_with(".tmp") && !name.ends_with("-wal") && !name.ends_with("-shm") {
            if name.ends_with(".sqlite") {
                // a database that is in use is copied by the database itself, as it is at one moment
                rusqlite::Connection::open_with_flags(&path, rusqlite::OpenFlags::SQLITE_OPEN_READ_ONLY)
                    .and_then(|db| db.execute("VACUUM INTO ?1", [to.join(&name).to_string_lossy()]))
                    .map_err(|e| format!("{}: {e}", path.display()))?;
            } else if let Err(e) = std::fs::copy(&path, to.join(&name))
                && e.kind() != std::io::ErrorKind::NotFound
            {
                return Err(format!("{}: {e}", path.display()));
            }
        }
    }
    Ok(())
}

fn is_date(name: &str) -> bool {
    name.len() == 10 && name.bytes().enumerate().all(|(i, b)| if i == 4 || i == 7 { b == b'-' } else { b.is_ascii_digit() })
}

/// Today's copy, unless it is there already: data (without the logs), wizards and what was built in the game go to
/// data/backup/<date>/, and the oldest copies past MUD_BACKUPS go away.
pub fn daily(lib: &Path, date: &str, built: &str) {
    let keep = crate::number("MUD_BACKUPS", 7) as usize;
    let all = lib.join("data/backup");
    if keep == 0 || all.join(date).exists() || !lib.join("data").is_dir() {
        return;
    }
    let made = (|| {
        let new: PathBuf = all.join(".new");
        if new.exists() {
            std::fs::remove_dir_all(&new).map_err(|e| e.to_string())?;
        }
        for entry in std::fs::read_dir(lib.join("data")).map_err(|e| e.to_string())?.flatten() {
            let name = entry.file_name().to_string_lossy().to_string();
            if entry.path().is_dir() && name != "backup" && name != "log" {
                copy(&entry.path(), &new.join("data").join(&name))?;
            } else if entry.path().is_file() && name.ends_with(".o") {
                std::fs::create_dir_all(new.join("data")).and_then(|_| std::fs::copy(entry.path(), new.join("data").join(&name))).map_err(|e| format!("{name}: {e}"))?;
            }
        }
        // nothing saved yet: nothing to keep
        if !new.exists() {
            return Ok(());
        }
        for folder in ["wizards", "room/built", built] {
            if lib.join(folder).is_dir() {
                copy(&lib.join(folder), &new.join(folder))?;
            }
        }
        std::fs::rename(&new, all.join(date)).map_err(|e| e.to_string())?;
        let mut old: Vec<String> = std::fs::read_dir(&all).map_err(|e| e.to_string())?.flatten().map(|e| e.file_name().to_string_lossy().to_string()).filter(|n| is_date(n)).collect();
        old.sort();
        for name in old.iter().take(old.len().saturating_sub(keep)) {
            std::fs::remove_dir_all(all.join(name)).ok();
        }
        Ok::<(), String>(())
    })();
    if let Err(e) = made {
        eprintln!("the daily copy of the saves failed: {e}");
        std::fs::remove_dir_all(all.join(".new")).ok();
        if let Ok(mut t) = TROUBLE.lock() {
            *t = Some(format!("the daily copy of the saves failed: {e}"));
        }
    }
}
