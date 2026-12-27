//! Files, saves, logs and records.
use super::*;

impl Driver {
    pub(super) fn files(&mut self, name: &str, a: &[Value], f: &Frame) -> Found {
        let this = &f.this;
        Ok(Some(match name {
            "log_file" => {
                let asked = string(a, 0)?;
                if !good_name(&asked, 40) {
                    return Err("log file names are lower case letters, digits and _.-".into());
                }
                // what a wizard's code writes goes to that wizard's own log, whatever name it asks for
                let file = if this.uid == "root" { asked.to_string() } else { format!("wizard-{}.log", this.uid) };
                // one entry is one line: nobody writes a second one that looks like someone else's
                let mut line: String = string(a, 1)?.trim_end().chars().map(|c| if c.is_control() { ' ' } else { c }).collect();
                while line.len() > 2000 {
                    line.pop();
                }
                let path = self.resolve(&format!("/data/log/{file}"))?;
                // past 1 MB the log moves to <name>.old (replacing the one before) and a new one starts
                if std::fs::metadata(&path).is_ok_and(|m| m.len() > 1024 * 1024) {
                    let old = path.with_file_name(format!("{file}.old"));
                    if std::fs::rename(&path, &old).is_err() {
                        return Ok(Some(Value::Int(0)));
                    }
                }
                let now = crate::driver::store::now_ms() / 1000;
                let who = this.name.split('#').next().unwrap_or("").to_string();
                let _ = std::fs::create_dir_all(path.parent().ok_or("bad path")?);
                use std::io::Write;
                let wrote = std::fs::OpenOptions::new().append(true).create(true).open(path)
                    .and_then(|mut f| writeln!(f, "[{}] {who}: {}", stamp(now), line.trim_end()));
                Value::Int(wrote.is_ok() as i64)
            }
            // Each object saves and loads in the area of its own uid: a wizard's code reaches
            // that wizard's data and nothing else's.
            // store_sync(name, mapping [, touched keys]) and store_load(name): see store.rs
            "store_sync" | "store_load" => {
                let store_name = string(a, 0)?;
                if !good_name(&store_name, 40) || !good_name(&this.uid, 40) {
                    return Err("store names are lower case letters, digits and _.-".into());
                }
                let full = format!("{}/{}", this.uid, store_name);
                self.records()?;
                if name == "store_load" {
                    let mut rows: std::collections::HashMap<String, (u64, String)> = std::collections::HashMap::new();
                    for (k, v, at) in self.store.as_mut().unwrap().load(&full)? {
                        rows.insert(k, (at, v));
                    }
                    // the Redis copy of a record wins when it is newer, or when the file has lost it
                    let mut newer = vec![];
                    let gone = self.records()?.gone(&full);
                    if let Some(kv) = self.kv.as_mut().filter(|k| k.saves) {
                        for (k, text) in kv.store_all(&full) {
                            if let Some((at, v)) = crate::driver::store::unwrap(&text) {
                                // (not one that was removed here while Redis was away)
                                if gone.get(&k).is_none_or(|then| at > *then) && rows.get(&k).is_none_or(|(had, _)| at > *had) {
                                    rows.insert(k.clone(), (at, v.clone()));
                                    newer.push((k, v));
                                }
                            }
                        }
                    }
                    self.charge(rows.len() * 4)?;
                    let mut m = Mapping::new();
                    for (k, (_, v)) in &rows {
                        let (Ok(kj), Ok(vj)) = (serde_json::from_str::<serde_json::Value>(k), serde_json::from_str::<serde_json::Value>(v)) else { continue };
                        let key = Value::from_json(&kj);
                        if let Ok(hk) = key.key() {
                            m.insert(hk, (key, Value::from_json(&vj)));
                        }
                    }
                    // what Redis had that the file did not is written back to the file
                    if !newer.is_empty() {
                        self.store.as_mut().unwrap().sync(&full, newer, Some(vec![]))?;
                    }
                    return Ok(Some(Value::mapping(m)));
                }
                let Value::Map(map) = arg(a, 1) else { return Err("store_sync needs a mapping".into()) };
                let only = match a.get(2) {
                    Some(Value::Array(list)) => Some(list.borrow().iter().map(|v| v.to_json(0).map(|j| j.to_string())).collect::<Result<Vec<_>, _>>()?),
                    _ => None,
                };
                let mut records = vec![];
                let wanted: Option<std::collections::HashSet<&String>> = only.as_ref().map(|o| o.iter().collect());
                {
                    let map = map.borrow();
                    self.charge(map.len() * 4)?;
                    for (k, v) in map.values() {
                        let kj = k.to_json(0)?.to_string();
                        if wanted.as_ref().is_some_and(|o| !o.contains(&kj)) {
                            continue;
                        }
                        records.push((kj, v.to_json(0)?.to_string()));
                    }
                }
                if this.uid != "root" {
                    self.room_to_write(records.iter().map(|(k, v)| k.len() + v.len()).sum())?;
                }
                let began = std::time::Instant::now();
                let done = self.store.as_mut().unwrap().sync(&full, records, only);
                self.waited_disk += began.elapsed();
                let (written, gone) = match done {
                    Ok(done) => done,
                    Err(e) => {
                        self.save_error = Some(e.clone());
                        return Err(e);
                    }
                };
                if let Some(kv) = self.kv.as_mut().filter(|k| k.saves) {
                    let at = crate::driver::store::now_ms();
                    for (k, v) in &written {
                        kv.store_put(&full, k, &crate::driver::store::wrap(v, at));
                    }
                    for k in &gone {
                        kv.store_remove(&full, k);
                    }
                }
                Value::Int((written.len() + gone.len()) as i64)
            }
            "save_data" | "load_data" | "delete_data" | "data_keys" => {
                let dir = self.data_dir(&this.uid.clone())?;
                let uid = this.uid.clone();
                // kept in a file and, when Redis is on, there too; the newer copy wins
                let redis_key = |key: &str| format!("data/store/{uid}/{key}");
                if name == "data_keys" {
                    let mut keys: Vec<String> = std::fs::read_dir(&dir).into_iter().flatten().flatten()
                        .filter_map(|e| e.file_name().to_str().and_then(|n| n.strip_suffix(".json")).map(str::to_string)).collect();
                    if let Some(kv) = self.kv.as_mut().filter(|k| k.saves) {
                        let prefix = redis_key("");
                        let there: Vec<String> = kv.keys_with(&prefix).into_iter().filter_map(|k| k.strip_prefix(&prefix).map(str::to_string)).collect();
                        let gone = self.records()?.gone(&format!("{}{uid}", crate::driver::store::TEXT));
                        keys.extend(there.into_iter().filter(|k| !gone.contains_key(&redis_key(k))));
                    }
                    keys.sort();
                    keys.dedup();
                    let list = keys.into_iter().map(Value::str).collect();
                    return Ok(Some(self.new_array(list)?));
                }
                let key = string(a, 0)?;
                if !good_name(&key, 40) {
                    return Err("data keys are lower case letters, digits and _.-, up to 40 long".into());
                }
                let path = dir.join(format!("{key}.json"));
                match name {
                    "load_data" => {
                        // a saved value is {"__saved": milliseconds, "value": ...}; older files hold the value alone
                        let parse = |t: String| -> Option<(u64, serde_json::Value)> {
                            let j = serde_json::from_str::<serde_json::Value>(&t).ok()?;
                            match (j.get("__saved").and_then(|s| s.as_u64()), j.get("value")) {
                                (Some(at), Some(v)) => Some((at, v.clone())),
                                _ => Some((0, j)),
                            }
                        };
                        let from_file = std::fs::read_to_string(&path).ok().and_then(parse);
                        let from_redis = match self.kv.as_mut().filter(|k| k.saves) {
                            Some(kv) => kv.get_text(&redis_key(&key)).and_then(parse),
                            None => None,
                        };
                        let gone = self.records()?.text_gone(&uid, &redis_key(&key));
                        let from_redis = from_redis.filter(|r| gone == 0 || r.0 > gone);
                        let best = match (from_file, from_redis) {
                            (Some(f), Some(r)) => Some(if r.0 > f.0 { r } else { f }),
                            (f, r) => f.or(r),
                        };
                        match best {
                            Some((_, j)) => Value::from_json(&j),
                            None => Value::Int(0),
                        }
                    }
                    "delete_data" => {
                        if let Some(kv) = self.kv.as_mut().filter(|k| k.saves) {
                            kv.delete_text(&redis_key(&key));
                        }
                        self.records()?.text_removed(&uid, &redis_key(&key));
                        Value::Int(std::fs::remove_file(path).is_ok() as i64)
                    }
                    _ => {
                        let at = crate::driver::store::now_ms();
                        let wrapped = serde_json::json!({ "__saved": at, "value": arg(a, 1).to_json(0)? });
                        let text = serde_json::to_string(&wrapped).map_err(|e| e.to_string())?;
                        if text.len() > MAX_STR + 64 {
                            return Err("that is too much data for one key".into());
                        }
                        std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
                        let have = std::fs::read_dir(&dir).map_or(0, |d| d.count());
                        if !path.exists() && have >= MAX_DATA_KEYS {
                            return Err("too many data keys".into());
                        }
                        if let Some(kv) = self.kv.as_mut().filter(|k| k.saves) {
                            kv.set_text(&redis_key(&key), &text);
                        }
                        let tmp = dir.join(format!("{key}.tmp"));
                        let ok = std::fs::write(&tmp, text).and_then(|_| std::fs::rename(&tmp, &path));
                        Value::Int(ok.is_ok() as i64)
                    }
                }
            }
            // takes a name out of the logs, for someone who is erased: erase_from_logs(name, what comes in its place)
            "erase_from_logs" => {
                if !self.authority().is_empty() || this.uid != "root" {
                    return Err("permission denied: erase_from_logs".into());
                }
                let (who, instead) = (string(a, 0)?.to_lowercase(), string(a, 1)?);
                if !good_name(&who, 40) {
                    return Err("not a name".into());
                }
                let mut changed = 0;
                for entry in std::fs::read_dir(self.lib.join("data/log")).into_iter().flatten().flatten() {
                    let Ok(bytes) = std::fs::read(entry.path()) else { continue };
                    let text = String::from_utf8_lossy(&bytes);
                    let (mut out, mut word) = (String::with_capacity(text.len()), String::new());
                    let mut found = false;
                    // word by word, so that Ann is not found in Hannah
                    for c in text.chars().chain(std::iter::once('\0')) {
                        if c.is_alphanumeric() {
                            word.push(c);
                            continue;
                        }
                        if word.to_lowercase() == who {
                            out.push_str(&instead);
                            found = true;
                        } else {
                            out.push_str(&word);
                        }
                        word.clear();
                        if c != '\0' {
                            out.push(c);
                        }
                    }
                    if found && std::fs::write(entry.path(), out).is_ok() {
                        changed += 1;
                    }
                }
                if let Some(store) = &self.store {
                    store.tidy();
                }
                Value::Int(changed)
            }
            "save_object" => {
                let path = self.data_path(&string(a, 0)?, "write", "save_object")?;
                self.save_object(this, &path)?;
                Value::Int(1)
            }
            "restore_object" => {
                let path = self.data_path(&string(a, 0)?, "read", "restore_object")?;
                return Ok(Some(flag(self.restore_object(this, &path)?)));
            }
            "read_file" => {
                let asked = self.own_page(&string(a, 0)?);
                let path = self.file_path(&asked, "read", "read_file")?;
                if std::fs::metadata(&path).is_ok_and(|m| m.len() > MAX_STR as u64) {
                    return Err("file too large".into());
                }
                match crate::words::read_text(&path) {
                    Ok(s) => self.new_string(s)?,
                    Err(_) => Value::Int(0),
                }
            }
            "write_file" => {
                let path = self.file_path(&string(a, 0)?, "write", "write_file")?;
                let text = string(a, 1)?;
                if std::fs::metadata(&path).is_ok_and(|m| m.len() > 1024 * 1024) {
                    return Err("file too large".into());
                }
                self.room_to_write(text.len())?;
                use std::io::Write;
                // a third argument of 1 replaces the file instead of appending
                let replace = number(a, 2)? == 1;
                let file = std::fs::OpenOptions::new()
                    .append(!replace).write(true).truncate(replace).create(true).open(path);
                return Ok(Some(flag(file.and_then(|mut f| f.write_all(text.as_bytes())).is_ok())));
            }
            // the lines of a file of any size a table may have (read_file stops at the longest string), or 0 when it is not there
            "file_lines" => {
                let path = self.file_path(&self.own_page(&string(a, 0)?), "read", name)?;
                if std::fs::metadata(&path).is_ok_and(|m| m.len() > 4 * 1024 * 1024) {
                    return Err("file too large".into());
                }
                match crate::words::read_text(&path) {
                    Ok(s) => self.new_array(s.lines().map(Value::str).collect())?,
                    Err(_) => Value::Int(0),
                }
            }
            "file_exists" => {
                let path = self.file_path(&self.own_page(&string(a, 0)?), "read", name)?;
                return Ok(Some(flag(path.is_file())));
            }
            "get_dir" => {
                let path = self.dir_path(&string(a, 0)?, "read", name)?;
                let mut names: Vec<String> = std::fs::read_dir(path).map_err(|_| "no such directory".to_string())?
                    .flatten()
                    .map(|e| {
                        let dir = e.path().is_dir();
                        format!("{}{}", e.file_name().to_string_lossy(), if dir { "/" } else { "" })
                    })
                    .collect();
                names.sort();
                names.truncate(MAX_LEN);
                self.new_array(names.into_iter().map(Value::str).collect())?
            }
            "mkdir" => {
                let path = self.dir_path(&string(a, 0)?, "write", name)?;
                self.room_to_write(0)?;
                return Ok(Some(flag(std::fs::create_dir(path).is_ok())));
            }
            "rm" => {
                let path = self.file_path(&string(a, 0)?, "write", name)?;
                // a save has a copy in Redis, which would bring it back
                let key = self.save_key(&path);
                if let (Some(kv), Some(key)) = (self.kv.as_mut().filter(|k| k.saves), key) {
                    kv.delete_text(&key);
                }
                if let Some(key) = self.save_key(&path).filter(|k| k.ends_with(".o")) {
                    self.records()?.text_removed("save", &key);
                }
                return Ok(Some(flag(std::fs::remove_file(path).is_ok())));
            }
            _ => return Ok(None),
        }))
    }

    fn data_dir(&self, uid: &str) -> Result<std::path::PathBuf, String> {
        if !good_name(uid, 40) {
            return Err("this object has no data area".into());
        }
        self.resolve(&format!("/data/store/{uid}"))
    }
}

const MAX_DATA_KEYS: usize = 100;
