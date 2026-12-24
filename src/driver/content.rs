//! Areas, rooms and rules can change while the game runs. A tarball of them is mounted
//! next to the game (MUD_CONTENT); when it changes, the files are copied into the mudlib
//! and whatever was loaded from them is loaded afresh.

use super::Driver;
use std::collections::{BTreeSet, hash_map::DefaultHasher};
use std::hash::{Hash, Hasher};
use std::path::{Path, PathBuf};

pub struct Content {
    archive: PathBuf,
    every: u64,
    next: u64,
    last: u64,
    /// the files the previous version brought, so that removed ones can be deleted
    files: BTreeSet<String>,
}

/// The numbers of the game (etc/rules.txt) and of its systems, the starter's and its own.
fn is_numbers(path: &str) -> bool {
    let path = path.strip_prefix("game/").unwrap_or(path);
    path == "etc/rules.txt" || path.strip_prefix("systems/").and_then(|p| p.strip_suffix("/rules.txt")).is_some_and(|p| !p.contains('/'))
}

/// What may be replaced in a running game. The rest of the mudlib needs a restart.
fn live(path: &str, built: &str, dirs: &[String]) -> bool {
    // what was made in the game (medit, oedit, qedit) is kept with the saves: no archive brings it, and none takes it away
    if path.strip_prefix(built).is_some_and(|p| p.starts_with('/')) {
        return false;
    }
    dirs.iter().any(|d| path.strip_prefix(&d[1..]).is_some_and(|p| p.starts_with('/')))
        || path == "obj/rules.c"
        || is_numbers(path)
        || path.strip_prefix("room/").is_some_and(|p| !p.contains('/') && p.ends_with(".c"))
}

/// Where the game writes what is built in it: built_dir in game.txt, as a path without its first slash.
fn built_dir(lib: &Path) -> String {
    Driver::setting(lib, "built_dir").unwrap_or_else(|| "/area/built".into()).trim_matches('/').to_string()
}

fn walk(root: &Path, dir: &Path, built: &str, dirs: &[String], out: &mut BTreeSet<String>) {
    for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
        let path = entry.path();
        // links are not followed: nothing in the content needs them
        let Ok(kind) = entry.file_type() else { continue };
        if kind.is_dir() {
            walk(root, &path, built, dirs, out);
        } else if kind.is_file()
            && let Some(name) = path.strip_prefix(root).ok().and_then(|p| p.to_str())
            && live(name, built, dirs)
        {
            out.insert(name.to_string());
        }
    }
}

fn files_in(root: &Path, built: &str, dirs: &[String]) -> BTreeSet<String> {
    let mut out = BTreeSet::new();
    walk(root, root, built, dirs, &mut out);
    out
}

impl Content {
    pub fn from_env(lib: &Path) -> Option<Content> {
        let archive = std::env::var_os("MUD_CONTENT").filter(|v| !v.is_empty())?;
        let every = crate::number("MUD_CONTENT_EVERY", 10).max(1) * 1000;
        Some(Content { archive: archive.into(), every, next: every, last: 0, files: files_in(lib, &built_dir(lib), &Driver::content_dirs(lib)) })
    }

    /// Brings the mudlib up to date and returns the paths that changed.
    fn apply(&mut self, lib: &Path) -> Result<Vec<String>, String> {
        let bytes = std::fs::read(&self.archive).map_err(|e| e.to_string())?;
        let mut hasher = DefaultHasher::new();
        bytes.hash(&mut hasher);
        if hasher.finish() == self.last {
            return Ok(vec![]);
        }
        let staging = std::env::temp_dir().join(format!("mudforge-content-{}", std::process::id()));
        std::fs::remove_dir_all(&staging).ok();
        std::fs::create_dir_all(&staging).map_err(|e| e.to_string())?;
        let status = std::process::Command::new("tar").arg("-xzf").arg(&self.archive).arg("-C").arg(&staging).status().map_err(|e| e.to_string())?;
        let new = files_in(&staging, &built_dir(lib), &Driver::content_dirs(lib));
        if !status.success() || new.is_empty() {
            return Err("the content archive cannot be unpacked".into());
        }
        let mut changed = vec![];
        for name in &new {
            let data = std::fs::read(staging.join(name)).map_err(|e| e.to_string())?;
            let target = lib.join(name);
            if std::fs::read(&target).ok().as_ref() == Some(&data) {
                continue;
            }
            if let Some(dir) = target.parent() {
                std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
            }
            std::fs::write(&target, data).map_err(|e| format!("{name}: {e}"))?;
            changed.push(name.clone());
        }
        // (numbers that an archive does not bring stay as they are)
        for name in self.files.difference(&new).filter(|n| !is_numbers(n)) {
            if std::fs::remove_file(lib.join(name)).is_ok() {
                changed.push(name.clone());
            }
        }
        std::fs::remove_dir_all(&staging).ok();
        self.files = new;
        self.last = hasher.finish();
        Ok(changed)
    }
}

impl Driver {
    /// Before anything is loaded: the newest content wins over what came with the program.
    pub(super) fn content_at_start(&mut self) {
        let Some(mut content) = self.content.take() else { return };
        match content.apply(&self.lib) {
            Ok(changed) => println!("Content applied, {} files differed.", changed.len()),
            Err(e) => eprintln!("content: {e}"),
        }
        self.content = Some(content);
    }

    pub(super) fn check_content(&mut self) {
        let Some(mut content) = self.content.take() else { return };
        if self.now >= content.next {
            content.next = self.now + content.every;
            match content.apply(&self.lib) {
                Ok(changed) if !changed.is_empty() => self.reload(&changed),
                Ok(_) => {}
                Err(e) => eprintln!("content: {e}"),
            }
        }
        self.content = Some(content);
    }

    fn reload(&mut self, changed: &[String]) {
        println!("Content changed: {}", changed.join(", "));
        self.programs.clear();
        // the numbers are read by /obj/rules
        let numbers = changed.iter().any(|f| is_numbers(f)) && !changed.iter().any(|f| f == "obj/rules.c");
        for file in changed.iter().map(String::as_str).chain(numbers.then_some("obj/rules.c")) {
            let Some(path) = file.strip_suffix(".c").map(|p| format!("/{p}")) else { continue };
            let Some(ob) = self.names.get(&path).cloned() else { continue };
            self.begin(None, Default::default());
            // a file that no longer compiles leaves the running room as it was
            if let Err(e) = self.program(&path) {
                self.finish(Err(e), None);
                continue;
            }
            // a room first takes away what it put out itself; the new copy brings its own
            self.start(&ob, "clear_own", vec![], None);
            self.begin(None, Default::default());
            let result = self.update(&path).map(|()| super::Value::Int(1));
            self.finish(result, None);
        }
    }
}
