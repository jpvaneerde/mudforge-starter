//! What one command saves is kept in one step: all of it, or nothing.
//!
//! Selling something at the auction changes the auction's records and the seller's own save. Written one after the other, a game
//! that is killed in between has the thing twice, or not at all. So nothing is written while a command runs; it is collected here.
//! When the command is over:
//!   1. the records and the saves go into the record store in one transaction (the saves in its table `files`),
//!   2. each save is written to its own file, and the table is emptied,
//!   3. the players see what the command had to say, and then Redis gets its copies.
//!
//! Killed before the end of 1, the game knows nothing of the command; killed later, it finishes 2 when it starts again.
//! What cannot be written (a full disk) stays here and is tried again every second.
//!
//! A file of a wizard's own code is no part of this: it is written at once, within the time that code may take.

use super::{store, Driver};
use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

const AGAIN_MS: u64 = 1000;

#[derive(Default)]
pub struct Batch {
    /// (store, key) : what it is now (nothing: removed), and since when
    pub records: BTreeMap<(String, String), (Option<String>, u64)>,
    /// saves, by the path of their file
    pub files: BTreeMap<PathBuf, String>,
    /// for Redis: (store, key), or no store and the name of a save
    pub copies: BTreeMap<(String, String), Option<String>>,
    /// the wizards whose code had records of its own to write, and how many
    wizards: (BTreeSet<String>, usize),
    /// the table `files` has saves that are not in their files yet
    in_table: bool,
    /// it did not work: when to try again
    again: u64,
}

/// Flushed to disk before the rename, so a power cut leaves the old save or the new one.
fn write_whole(path: &Path, text: &str) -> std::io::Result<()> {
    use std::io::Write;
    let tmp = path.with_extension("tmp");
    let mut f = std::fs::File::create(&tmp)?;
    f.write_all(text.as_bytes())?;
    f.sync_all()?;
    std::fs::rename(&tmp, path)
}

fn saved_at(text: &str) -> u64 {
    serde_json::from_str::<serde_json::Value>(text).ok().and_then(|v| v["__saved"].as_u64()).unwrap_or(0)
}

impl Driver {
    /// A save of `uid`'s code for the file at `path`, written when the command is over; `key` is its name in Redis.
    pub(super) fn keep_file(&mut self, uid: &str, path: &Path, text: String, key: Option<String>) -> Result<(), String> {
        if uid != "root" {
            write_whole(path, &text).map_err(|e| format!("save failed: {e}"))?;
            self.batch.files.remove(path);
        }
        if self.kv.as_ref().is_some_and(|k| k.saves)
            && let Some(key) = key {
                self.batch.copies.insert((String::new(), key), Some(text.clone()));
            }
        if uid == "root" {
            self.batch.files.insert(path.to_path_buf(), text);
        }
        Ok(())
    }

    /// Changed and removed records of a store.
    pub(super) fn keep_records(&mut self, store: &str, changed: Vec<(String, Option<String>)>) {
        let at = store::now_ms();
        let mirrored = self.kv.as_ref().is_some_and(|k| k.saves);
        if let Some((uid, _)) = store.split_once('/').filter(|(uid, _)| *uid != "root") {
            self.batch.wizards.0.insert(uid.to_string());
            self.batch.wizards.1 += changed.len();
        }
        for (key, value) in changed {
            let name = (store.to_string(), key);
            if mirrored {
                self.batch.copies.insert(name.clone(), value.as_deref().map(|v| store::wrap(v, at)));
            }
            self.batch.records.insert(name, (value, at));
        }
    }

    /// A save that is removed is not written after all. Was there one?
    pub(super) fn drop_file(&mut self, path: &Path, key: Option<String>) -> bool {
        if let Some(key) = key {
            self.batch.copies.remove(&(String::new(), key));
        }
        self.batch.files.remove(path).is_some()
    }

    /// Before something reads the files under `path`: what waits for them is written first.
    pub(super) fn settle_for(&mut self, path: &Path) {
        if self.batch.files.keys().any(|p| p.starts_with(path)) {
            let began = std::time::Instant::now();
            self.settle(true);
            self.waited_disk += began.elapsed();
        }
    }

    /// Writes what was collected. Without `at_once` something that failed is left alone for a moment.
    pub(super) fn settle(&mut self, at_once: bool) {
        if self.batch.records.is_empty() && self.batch.files.is_empty() || !at_once && self.now < self.batch.again {
            return;
        }
        let began = std::time::Instant::now();
        let mut trouble = None;
        let (wizards, theirs) = std::mem::take(&mut self.batch.wizards);
        let all = (self.batch.records.len() + self.batch.files.len()).max(theirs);
        // one file on its own needs no transaction
        if !self.batch.records.is_empty() || self.batch.files.len() > 1 {
            let files: Vec<(String, String)> = self.batch.files.iter()
                .filter_map(|(p, text)| Some((p.strip_prefix(&self.lib).ok()?.to_str()?.to_string(), text.clone()))).collect();
            let records = std::mem::take(&mut self.batch.records);
            match self.records().and_then(|s| s.commit(&records, &files)) {
                Ok(()) => self.batch.in_table = !files.is_empty(),
                // (the files are written all the same: better the players without the records than neither)
                Err(e) => {
                    if !records.is_empty() {
                        trouble = Some(format!("save failed: {e}"));
                    }
                    self.batch.records = records;
                }
            }
        }
        for (path, text) in std::mem::take(&mut self.batch.files) {
            if let Err(e) = write_whole(&path, &text) {
                trouble = Some(format!("save failed: {e} ({})", path.display()));
                self.batch.files.insert(path, text);
            }
        }
        if self.batch.files.is_empty() && self.batch.in_table {
            self.batch.in_table = self.store.as_mut().is_some_and(|s| !s.files_written());
        }
        // a wizard's code pays for the part of it that was for its records
        if !wizards.is_empty() {
            self.book(wizards, began.elapsed().as_micros() as u64 * theirs as u64 / all.max(1) as u64);
        }
        // (from now on, not from when this event began: it may have taken long to fail)
        self.batch.again = if trouble.is_some() { self.started.elapsed().as_millis() as u64 + AGAIN_MS } else { 0 };
        if trouble.is_some() {
            self.save_error = trouble;
        }
        let ms = began.elapsed().as_millis();
        if ms >= self.slow_limit.max(250) {
            self.note_error(format!("slow disk: saving took {ms} ms"));
        }
    }

    /// Redis gets its copies last: it may take half a second to find out that it does not answer.
    pub(super) fn copy_to_redis(&mut self) {
        let copies = std::mem::take(&mut self.batch.copies);
        let Some(kv) = self.kv.as_mut() else { return };
        for ((store, key), text) in copies {
            match text {
                Some(text) if store.is_empty() => {
                    if !kv.set_text(&key, &text) {
                        eprintln!("Redis did not take the save of {key}; the file has it.");
                    }
                }
                Some(text) => kv.store_put(&store, &key, &text),
                None => kv.store_remove(&store, &key),
            }
        }
    }

    /// When the game starts: saves that were in the table, but not in their files yet, when it was stopped.
    pub(super) fn finish_saves(&mut self) {
        if !self.lib.join("data/db/store.sqlite").exists() {
            return;
        }
        let waiting = match self.records().and_then(|s| s.files()) {
            Ok(list) => list,
            Err(e) => {
                eprintln!("store: {e}");
                return;
            }
        };
        let (many, mut left) = (waiting.len(), false);
        for (name, text) in waiting {
            let path = self.lib.join(&name);
            // (a file that is newer was put there since)
            let newer = std::fs::read_to_string(&path).is_ok_and(|had| saved_at(&had) >= saved_at(&text));
            if !newer && let Err(e) = write_whole(&path, &text) {
                eprintln!("save failed: {e} ({})", path.display());
                left = true;
            }
        }
        if many > 0 && !left {
            println!("Finished {many} saves that were going on when the game was stopped.");
            self.store.as_mut().map(|s| s.files_written());
        }
    }
}
