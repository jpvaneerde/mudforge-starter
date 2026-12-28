//! Players: commands, what they see, and their connections.
use super::*;

impl Driver {
    pub(super) fn players(&mut self, name: &str, a: &[Value], f: &Frame) -> Found {
        let this = &f.this;
        Ok(Some(match name {
            // the driver saves this player once the command is over, whoever started it
            "save_soon" => {
                if this.conn.get().is_some() && !self.save_later.iter().any(|o| o.id == this.id) {
                    self.save_later.push(this.clone());
                }
                Value::Int(1)
            }
            "enable_commands" => {
                this.living.set(true);
                Value::Int(1)
            }
            "disable_commands" => {
                this.living.set(false);
                this.actions.borrow_mut().clear();
                Value::Int(1)
            }
            // the address a player connects from, or 0
            "query_ip" => {
                self.check("ip", "", "query_ip")?;
                let ip = object(a, 0).ok().and_then(|o| o.conn.get()).and_then(|id| self.conns.get(&id)).map(|c| c.ip.to_string());
                return Ok(Some(ip.map_or(Value::Int(0), Value::str)));
            }
            // what a player's client told us: width, height, terminal, and from the MTTS flags
            // ansi, utf8, colours256, truecolour, screen_reader; empty when it said nothing
            "query_client" => {
                let ob = object(a, 0)?;
                let mut m = Mapping::new();
                if let Some(c) = ob.conn.get().and_then(|id| self.conns.get(&id)) {
                    let mut put = |k: &str, v: Value| {
                        let key = Value::str(k);
                        if let Ok(hk) = key.key() {
                            m.insert(hk, (key, v));
                        }
                    };
                    for (k, v) in &c.client {
                        match k.as_str() {
                            "width" | "height" | "mtts" => put(k, Value::Int(v.parse().unwrap_or(0))),
                            "eor" => put(k, Value::Int(1)),
                            _ => put(k, Value::str(v.as_str())),
                        }
                    }
                    if let Some(f) = c.client.get("mtts").and_then(|v| v.parse::<i64>().ok()) {
                        for (bit, name) in [(1, "ansi"), (4, "utf8"), (8, "colours256"), (64, "screen_reader"), (256, "truecolour")] {
                            put(name, Value::Int((f & bit != 0) as i64));
                        }
                    }
                }
                Value::mapping(m)
            }
            "interactive" => flag(object(a, 0).is_ok_and(|o| o.conn.get().is_some())),
            "set_living_name" => {
                self.check("living_name", &string(a, 0)?, "set_living_name")?;
                self.living_names.insert(string(a, 0)?.to_string(), this.clone());
                Value::Int(1)
            }
            // (names are kept in small letters, whatever was typed)
            "find_player" => {
                let name = string(a, 0)?;
                maybe(self.living_names.get(&*name).or_else(|| self.living_names.get(&*name.to_lowercase())).cloned())
            }
            "users" => {
                let users = self.conns.values().map(|c| Value::Object(c.ob.clone())).collect();
                self.new_array(users)?
            }
            "add_action" => {
                let player = self.me()?;
                self.add_action(&player, this, &string(a, 1)?, &string(a, 0)?)?;
                Value::Int(1)
            }
            "notify_fail" => {
                self.notify_fail = Some(string(a, 0)?.to_string());
                Value::Int(0)
            }
            // for "Drink what?": said only when no other thing with this command had a reason of its own
            "notify_fail_mild" => {
                if self.notify_fail.is_none() {
                    self.notify_fail = Some(string(a, 0)?.to_string());
                }
                Value::Int(0)
            }
            "query_verb" => Value::str(self.verb.as_str()),

            // style("text", "bold red"): ANSI colour and emphasis
            // style(text, "bold red") or style(text, "bold red", "danger"): a colour of the game, which a player may have changed
            "style" => {
                let codes = style_codes(&string(a, 1)?)?;
                let text = arg(a, 0).text();
                if let Some(Value::Str(name)) = a.get(2) {
                    let at = self.style_names.iter().position(|n| **n == **name);
                    if at.is_some() || self.style_names.len() < 500 {
                        let at = at.unwrap_or_else(|| {
                            self.style_names.push(name.to_string());
                            self.style_names.len() - 1
                        });
                        return Ok(Some(Value::str(format!("\x1b[#{at}:{}m{text}\x1b[0m", codes.join(";")))));
                    }
                }
                if codes.is_empty() { Value::str(text) } else { Value::str(format!("\x1b[{}m{text}\x1b[0m", codes.join(";"))) }
            }
            // whether this player's connection gets styles
            // sends structured data to clients that understand it, when it differs from last time
            // custom_prompt(1): this player's prompt is made by its query_prompt() function
            "custom_prompt" => {
                let on = arg(a, 0).truthy();
                if let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) {
                    c.custom_prompt = on;
                }
                Value::Int(1)
            }
            "gmcp" => {
                let package = string(a, 0)?;
                let data = json(&arg(a, 1), 0, &mut (MAX_STR * 40)).ok_or("GMCP message too long")?;
                let payload = format!("{package} {data}");
                if payload.len() > MAX_STR {
                    return Err("GMCP message too long".into());
                }
                self.charge(payload.len() / 16)?;
                let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) else { return Ok(Some(Value::Int(0))) };
                if !c.gmcp || c.sent.get(&*package) == Some(&payload) {
                    return Ok(Some(Value::Int(0)));
                }
                super::super::flush_conn(c);
                let mut bytes = vec![255, 250, super::super::GMCP];
                bytes.extend_from_slice(payload.as_bytes());
                bytes.extend_from_slice(&[255, 240]);
                if c.out.try_send(bytes).is_ok() {
                    c.sent.insert(package.to_string(), payload);
                }
                Value::Int(1)
            }
            // a number that stays the same for a path, for map drawing
            "room_id" => {
                let hash = string(a, 0)?.bytes().fold(0x811c9dc5u32, |h, b| (h ^ b as u32).wrapping_mul(0x01000193));
                Value::Int((hash & 0x3fff_ffff).max(1) as i64)
            }
            // own_colours((["danger": "bold blue"])): how this player sees the game's colours; an empty style is plain text
            "own_colours" => {
                let Value::Map(m) = arg(a, 0) else { return Err("expected a mapping".into()) };
                let mut own = std::collections::HashMap::new();
                for (k, v) in m.borrow().values() {
                    let name = k.text();
                    let codes = style_codes(&v.text())?.join(";");
                    if !self.style_names.contains(&name) && self.style_names.len() < 500 {
                        self.style_names.push(name.clone());
                    }
                    if let Some(at) = self.style_names.iter().position(|n| *n == name) {
                        own.insert(at, codes);
                    }
                }
                if let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) {
                    c.own_colours = own;
                }
                Value::Int(1)
            }
            // set_wrap(n): lines longer than n letters are broken between words; 0 not; -1 as wide as the window of a plain telnet
            // client, -2 as the window of any
            "set_wrap" => {
                let n = number(a, 0)?.clamp(-2, 500);
                if let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) {
                    c.wrap = if (1..20).contains(&n) { 20 } else { n };
                }
                Value::Int(1)
            }
            "set_colour" => {
                let on = arg(a, 0).truthy();
                if let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) {
                    c.colour = on;
                }
                Value::Int(1)
            }
            "write" => {
                let text = arg(a, 0).text();
                match self.player.clone() {
                    Some(p) => self.tell_from(this, &p, &text)?,
                    None => print!("{text}"),
                }
                Value::Int(1)
            }
            "tell_object" => {
                let ob = object(a, 0)?;
                self.tell_from(this, &ob, &arg(a, 1).text())?;
                Value::Int(1)
            }
            "tell_room" | "say" => {
                let (room, text, skip) = if name == "say" {
                    let speaker = self.player.clone().unwrap_or_else(|| this.clone());
                    let room = speaker.env.borrow().clone();
                    let mut skip = vec![speaker];
                    skip.extend(match arg(a, 1) { Value::Object(o) => Some(o), _ => None });
                    (room, arg(a, 0).text(), skip)
                } else {
                    let skip = match arg(a, 2) {
                        Value::Object(o) => vec![o],
                        Value::Array(list) => list.borrow().iter()
                            .filter_map(|v| match v { Value::Object(o) => Some(o.clone()), _ => None })
                            .collect(),
                        _ => vec![],
                    };
                    (Some(self.object_or_path(&arg(a, 0))?), arg(a, 1).text(), skip)
                };
                if let Some(room) = room {
                    let mut inv = room.inv.borrow().clone();
                    // say() is also heard by living things the speaker carries.
                    if name == "say" {
                        let speaker = self.player.clone().unwrap_or_else(|| f.this.clone());
                        inv.extend(speaker.inv.borrow().iter().cloned());
                    }
                    for item in inv {
                        if item.living.get() && !skip.iter().any(|s| s.id == item.id) {
                            self.tell_from(&f.this, &item, &text)?;
                        }
                    }
                }
                Value::Int(1)
            }
            "input_to" => {
                let noecho = number(a, 1)? != 0;
                let player = self.me()?;
                // wizard code may only ask its own wizard for input: no false prompts to players
                let auth = self.authority();
                if !auth.iter().all(|uid| self.living_names.get(uid).is_some_and(|me| me.id == player.id)) {
                    return Err("permission denied: wizard code may only use input_to on its own wizard".into());
                }
                self.input_to(&player, this, &string(a, 0)?, noecho)?;
                Value::Int(1)
            }
            // seconds since a player last typed something; -1 for whoever has no connection
            "query_idle" => {
                let idle = object(a, 0)?.conn.get().and_then(|id| self.conns.get(&id)).map(|c| self.now.saturating_sub(c.heard) / 1000);
                Value::Int(idle.map_or(-1, |s| s as i64))
            }
            // the places that are left, of all the connections the game takes (MUD_CONNECTIONS); who has not signed in yet does not count
            "free_places" => {
                let played = self.conns.values().filter(|c| c.place.signed_in.load(std::sync::atomic::Ordering::Relaxed)).count();
                Value::Int(crate::most_connections() as i64 - played as i64)
            }
            "all_places" => Value::Int(crate::most_connections() as i64),
            // cuts a connection off; the character stays as when the line drops (net_dead is called in it)
            "remove_interactive" => {
                let ob = object(a, 0)?;
                self.check("exec", &ob.name.clone(), "remove_interactive")?;
                return Ok(Some(flag(self.cut(&ob))));
            }
            "exec" => {
                // exec(new_object, old_object) hands a connection from one object to another.
                let (to, from) = (object(a, 0)?, object(a, 1)?);
                self.check("exec", &to.name.clone(), "exec")?;
                return Ok(Some(flag(self.exec_conn(&to, &from))));
            }
            _ => return Ok(None),
        }))
    }
}

/// "bold red" as terminal codes
fn style_codes(words: &str) -> Result<Vec<&'static str>, String> {
    words.split_whitespace().map(|word| Ok(match word {
        "bold" => "1", "italic" => "3", "underline" => "4",
        "red" => "31", "green" => "32", "yellow" => "33", "blue" => "34",
        "magenta" => "35", "cyan" => "36", "white" => "37", "grey" => "90",
        other => return Err(format!("unknown style '{other}'")),
    })).collect()
}

/// Numbers, strings, arrays and mappings; anything else becomes null. Nothing when it takes more memory than is `left`.
fn json(value: &Value, depth: usize, left: &mut usize) -> Option<serde_json::Value> {
    use serde_json::Value as Json;
    *left = left.checked_sub(64 + if let Value::Str(s) = value { s.len() } else { 0 })?;
    Some(match value {
        Value::Int(n) => Json::from(*n),
        Value::Float(x) => Json::from(*x),
        Value::Str(s) => Json::from(s.to_string()),
        Value::Array(a) if depth < 4 => Json::Array(a.borrow().iter().take(200).map(|v| json(v, depth + 1, left)).collect::<Option<_>>()?),
        Value::Map(m) if depth < 4 => {
            let mut out = serde_json::Map::new();
            for (k, v) in m.borrow().values().take(200) {
                let name = k.text().to_string();
                *left = left.checked_sub(name.len())?;
                out.insert(name, json(v, depth + 1, left)?);
            }
            Json::Object(out)
        }
        _ => Json::Null,
    })
}
