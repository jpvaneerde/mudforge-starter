//! Functions the driver provides to LPC code.
use super::eval::Frame;
use super::value::*;
use super::Driver;
use std::rc::Rc;

type R = Result<Value, String>;

/// A callback given as a closure or as a function name in some object.
pub enum Callback {
    Closure(Rc<Closure>),
    Named(Ob, Rc<str>),
}

fn arg(args: &[Value], i: usize) -> Value {
    args.get(i).cloned().unwrap_or(Value::Int(0))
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

fn string(args: &[Value], i: usize) -> Result<Rc<str>, String> {
    match args.get(i) {
        Some(Value::Str(s)) => Ok(s.clone()),
        _ => Err(format!("argument {} must be a string", i + 1)),
    }
}
fn as_float(v: &Value) -> Result<f64, String> {
    match v {
        Value::Int(n) => Ok(*n as f64),
        Value::Float(x) => Ok(*x),
        _ => Err("only numbers can be compared".into()),
    }
}
/// where a text, or a letter ('b'), first stands in a text: -1 when it does not
fn place_in(s: &str, what: &Value) -> Result<i64, String> {
    let at = match what {
        Value::Str(t) => s.find(&**t),
        Value::Int(n) => u32::try_from(*n).ok().and_then(char::from_u32).and_then(|c| s.find(c)),
        _ => return Err("argument 2 must be a string or a letter".into()),
    };
    Ok(at.map_or(-1, |i| s[..i].chars().count() as i64))
}
/// What filter and map were given besides the list and the function: it goes to the function after the element.
/// (a function given by name has the object it is in before them)
fn extras(args: &[Value]) -> &[Value] {
    let from = if matches!(args.get(1), Some(Value::Closure(_))) { 2 } else { 3 };
    args.get(from..).unwrap_or(&[])
}
fn number(args: &[Value], i: usize) -> Result<i64, String> {
    match args.get(i) {
        Some(Value::Int(n)) => Ok(*n),
        None => Ok(0),
        _ => Err(format!("argument {} must be a number", i + 1)),
    }
}
fn object(args: &[Value], i: usize) -> Result<Ob, String> {
    match args.get(i) {
        Some(Value::Object(o)) if !o.dead.get() => Ok(o.clone()),
        _ => Err(format!("argument {} must be an object", i + 1)),
    }
}
fn flag(b: bool) -> R {
    Ok(Value::Int(b as i64))
}
fn maybe(o: Option<Ob>) -> Value {
    o.map_or(Value::Int(0), Value::Object).live()
}

impl Driver {
    fn object_or_path(&mut self, v: &Value) -> Result<Ob, String> {
        match v {
            Value::Object(o) if !o.dead.get() => Ok(o.clone()),
            Value::Str(s) => self.load_object(s),
            _ => Err("expected an object or a path".into()),
        }
    }

    fn me(&self) -> Result<Ob, String> {
        self.player.clone().filter(|p| !p.dead.get()).ok_or_else(|| "there is no this_player()".into())
    }

    pub fn efun(&mut self, name: &str, args: Vec<Value>, f: &mut Frame) -> R {
        let this = f.this.clone();
        let a = &args;
        if let Some(done) = self.extra(name, a, &this) {
            return done;
        }
        Ok(match name {
            // ----- objects -----
            "this_object" => Value::Object(this),
            "this_player" => maybe(self.player.clone()),
            "previous_object" => maybe(f.previous.clone()),
            // previous_object() is also 0 for a destructed caller, so callbacks must ask this instead
            // true when no wizard's code is anywhere in the chain of calls
            "trusted" => return flag(self.authority().is_empty()),
            // the driver saves this player once the command is over, whoever started it
            "save_soon" => {
                if this.conn.get().is_some() && !self.save_later.iter().any(|o| o.id == this.id) {
                    self.save_later.push(this.clone());
                }
                Value::Int(1)
            }
            // only for the test that the engine survives its own bugs
            "engine_panic" if std::env::var_os("MUD_TEST_PANIC").is_some() => panic!("test panic"),
            "called_by_driver" => return flag(f.previous.is_none()),
            "load_object" => Value::Object(self.load_object(&string(a, 0)?)?),
            "find_object" => maybe(self.names.get(&*string(a, 0)?).cloned()),
            "clone_object" => Value::Object(self.clone_object(&string(a, 0)?)?),
            "functionp" => return flag(matches!(arg(a, 0), Value::Closure(_))),
            "floatp" => return flag(matches!(arg(a, 0), Value::Float(_))),
            "classp" => return flag(matches!(arg(a, 0), Value::Map(_))),
            "evaluate" => match arg(a, 0) {
                Value::Closure(c) => self.run_closure(&c, a[1..].to_vec())?,
                v => v,
            },
            "new" => Value::Object(self.clone_object(&string(a, 0)?)?),
            "throw" => {
                self.thrown = Some(arg(a, 0));
                return Err(format!("uncaught throw: {}", arg(a, 0).text()));
            }
            "error" => return Err(string(a, 0)?.to_string()),

            // ----- shadows -----
            "shadow" => {
                let target = object(a, 0)?;
                self.check("shadow", &target.name.clone(), "shadow")?;
                if target.id == this.id || this.shadowing.borrow().is_some() || target.shadowing.borrow().is_some() {
                    return Ok(Value::Int(0));
                }
                target.shadows.borrow_mut().push(this.clone());
                *this.shadowing.borrow_mut() = Some(target.clone());
                Value::Object(target)
            }
            "unshadow" => {
                self.unshadow(&this);
                Value::Int(1)
            }
            "query_shadowing" => maybe(object(a, 0)?.shadowing.borrow().clone()),

            // ----- floats -----
            "to_float" => Value::Float(match arg(a, 0) {
                Value::Int(n) => n as f64,
                Value::Float(x) => x,
                Value::Str(s) => s.trim().parse().ok().filter(|x: &f64| x.is_finite()).unwrap_or(0.0),
                _ => 0.0,
            }),
            "floor" | "ceil" | "sqrt" | "pow" => {
                let real = |v: Value| match v {
                    Value::Int(n) => Ok(n as f64),
                    Value::Float(x) => Ok(x),
                    _ => Err("expected a number".to_string()),
                };
                let x = real(arg(a, 0))?;
                let y = match name {
                    "floor" => x.floor(),
                    "ceil" => x.ceil(),
                    "sqrt" => x.sqrt(),
                    _ => x.powf(real(arg(a, 1))?),
                };
                if !y.is_finite() {
                    return Err("not a number".into());
                }
                Value::Float(y)
            }

            "destruct" => {
                let target = if a.is_empty() { this } else { object(a, 0)? };
                // what a wizard's code made is that wizard's to remove; anything else goes to the master
                let maker = target.maker.borrow().clone();
                if maker == "root" || !self.authority().iter().all(|u| *u == maker) {
                    self.check("destruct", &target.name.clone(), "destruct")?;
                }
                self.destruct(&target);
                Value::Int(0)
            }
            "file_name" => Value::str(if a.is_empty() { this.name.clone() } else { object(a, 0)?.name.clone() }),
            "objectp" => return flag(matches!(arg(a, 0).live(), Value::Object(_))),
            "stringp" => return flag(matches!(arg(a, 0), Value::Str(_))),
            "intp" => return flag(matches!(arg(a, 0), Value::Int(_))),
            "arrayp" | "pointerp" => return flag(matches!(arg(a, 0), Value::Array(_))),
            "mapp" => return flag(matches!(arg(a, 0), Value::Map(_))),

            // ----- containment -----
            "move_object" => {
                // move_object(dest) moves this object; move_object(ob, dest) moves ob.
                let (ob, dest) = if a.len() < 2 { (this, arg(a, 0)) } else { (object(a, 0)?, arg(a, 1)) };
                let dest = self.object_or_path(&dest)?;
                if !self.may_touch(&ob) || !self.may_touch(&dest) {
                    return Err(format!("permission denied: wizard code may not move {} into {}", ob.name, dest.name));
                }
                if self.takes_from_player(&ob) {
                    return Err(format!("permission denied: wizard code may not take {} from a player", ob.name));
                }
                self.move_object(&ob, &dest)?;
                Value::Int(1)
            }
            "environment" => {
                let ob = if a.is_empty() { this } else { object(a, 0)? };
                maybe(ob.env.borrow().clone())
            }
            "all_inventory" => {
                let ob = if a.is_empty() { this } else { object(a, 0)? };
                let inv = ob.inv.borrow().iter().cloned().map(Value::Object).collect();
                self.new_array(inv)?
            }
            "first_inventory" => {
                let ob = if a.is_empty() { this } else { object(a, 0)? };
                maybe(ob.inv.borrow().first().cloned())
            }
            "present" => {
                // in what something holds, in a list of things, or in and around whoever asks
                let among: Vec<Ob> = match a.get(1) {
                    Some(Value::Array(l)) => l.borrow().iter().filter_map(|v| match v { Value::Object(o) if !o.dead.get() => Some(o.clone()), _ => None }).collect(),
                    Some(_) => object(a, 1)?.inv.borrow().clone(),
                    None => {
                        let env = this.env.borrow().clone();
                        std::iter::once(this).chain(env).flat_map(|c| c.inv.borrow().clone()).collect()
                    }
                };
                let name = match arg(a, 0) {
                    Value::Object(o) => return Ok(among.into_iter().find(|i| i.id == o.id).map_or(Value::Int(0), Value::Object)),
                    Value::Str(s) => s,
                    _ => return Ok(Value::Int(0)),
                };
                for item in &among {
                    if !item.dead.get() && self.call(item, "id", vec![Value::Str(name.clone())])?.truthy() {
                        return Ok(Value::Object(item.clone()));
                    }
                }
                // "goblin 2", "2.goblin"
                if let Some((what, mut n)) = crate::words::numbered(&name) {
                    let what = Value::str(what);
                    for item in among {
                        if !item.dead.get() && self.call(&item, "id", vec![what.clone()])?.truthy() {
                            n -= 1;
                            if n == 0 {
                                return Ok(Value::Object(item));
                            }
                        }
                    }
                }
                Value::Int(0)
            }

            // ----- living things and commands -----
            "enable_commands" => {
                this.living.set(true);
                Value::Int(1)
            }
            "disable_commands" => {
                this.living.set(false);
                this.actions.borrow_mut().clear();
                Value::Int(1)
            }
            "living" => return flag(object(a, 0).is_ok_and(|o| o.living.get())),
            // the address a player connects from, or 0
            "query_ip" => {
                self.check("ip", "", "query_ip")?;
                let ip = object(a, 0).ok().and_then(|o| o.conn.get()).and_then(|id| self.conns.get(&id)).map(|c| c.ip.to_string());
                return Ok(ip.map_or(Value::Int(0), Value::str));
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
            // For lists of everyone, however many they are: board is a mapping of mappings, name : ([ field : number ]).
            // top_by(board, field, n): the n names with the highest number. sum_by(board, field): all of them together.
            "top_by" | "sum_by" => {
                let Value::Map(board) = arg(a, 0) else { return Err("expected a mapping of mappings".into()) };
                let field = arg(a, 1).key()?;
                let of = |v: &Value| match v {
                    Value::Map(m) => m.borrow().get(&field).map_or(0, |(_, v)| if let Value::Int(n) = v { *n } else { 0 }),
                    _ => 0,
                };
                self.charge(board.borrow().len() / 10)?;
                if name == "sum_by" {
                    return Ok(Value::Int(board.borrow().values().fold(0i64, |sum, (_, v)| sum.saturating_add(of(v)))));
                }
                let mut all: Vec<(i64, Value)> = board.borrow().values().map(|(k, v)| (of(v), k.clone())).collect();
                all.sort_by_key(|(n, _)| std::cmp::Reverse(*n));
                all.truncate(number(a, 2)?.clamp(0, MAX_LEN as i64) as usize);
                self.new_array(all.into_iter().map(|(_, k)| k).collect())?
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
            // which wizard made an object ("root" for the game itself)
            "query_maker" => Value::str(object(a, 0)?.maker.borrow().as_str()),
            // the game's own code puts back the maker of an item it rebuilds from a save
            "set_maker" => {
                let (ob, uid) = (object(a, 0)?, string(a, 1)?);
                if !self.authority().is_empty() || !(uid.as_ref() == "root" || good_name(&uid, 40)) {
                    return Err("permission denied: set_maker".into());
                }
                *ob.maker.borrow_mut() = uid.to_string();
                Value::Int(1)
            }
            // the latest problems the engine noted, newest last, each "<seconds ago>s <text>"
            // puts a line among those of recent_errors(): for the game's own code, about an error that it caught
            "note_error" => {
                if this.uid != "root" {
                    return Err("permission denied: note_error is for the game's own code".into());
                }
                let text = string(a, 0)?;
                self.note_error(text.trim_end().to_string());
                Value::Int(1)
            }
            "recent_errors" => {
                self.check("errors", "", "recent_errors")?;
                let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs());
                let lines: Vec<Value> = self.recent_errors.iter().map(|(at, t, n)| Value::str(format!("{} {}{t}", now.saturating_sub(*at), if *n > 1 { format!("{n}x ") } else { String::new() }))).collect();
                self.new_array(lines)?
            }
            "interactive" => return flag(object(a, 0).is_ok_and(|o| o.conn.get().is_some())),
            "set_living_name" => {
                self.check("living_name", &string(a, 0)?, "set_living_name")?;
                self.living_names.insert(string(a, 0)?.to_string(), this);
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
                self.add_action(&player, &this, &string(a, 1)?, &string(a, 0)?)?;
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

            // ----- messages -----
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
                        return Ok(Value::str(format!("\x1b[#{at}:{}m{text}\x1b[0m", codes.join(";"))));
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
                let data = json(&arg(a, 1), 0);
                let payload = format!("{package} {data}");
                if payload.len() > MAX_STR {
                    return Err("GMCP message too long".into());
                }
                self.charge(payload.len() / 16)?;
                let Some(c) = this.conn.get().and_then(|id| self.conns.get_mut(&id)) else { return Ok(Value::Int(0)) };
                if !c.gmcp || c.sent.get(&*package) == Some(&payload) {
                    return Ok(Value::Int(0));
                }
                super::flush_conn(c);
                let mut bytes = vec![255, 250, super::GMCP];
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
                    Some(p) => self.tell_from(&this, &p, &text)?,
                    None => print!("{text}"),
                }
                Value::Int(1)
            }
            "tell_object" => {
                let ob = object(a, 0)?;
                self.tell_from(&this, &ob, &arg(a, 1).text())?;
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
                self.input_to(&player, &this, &string(a, 0)?, noecho)?;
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
                return flag(self.cut(&ob));
            }
            "exec" => {
                // exec(new_object, old_object) hands a connection from one object to another.
                let (to, from) = (object(a, 0)?, object(a, 1)?);
                self.check("exec", &to.name.clone(), "exec")?;
                return flag(self.exec_conn(&to, &from));
            }

            // ----- time -----
            "call_out" => {
                let delay = number(a, 1)?.clamp(0, 86_400) as u64;
                let func = self.callback(&this, a, 0, None)?;
                let extra = a.iter().skip(2).cloned().collect();
                self.call_out(&this, func, delay, extra)?;
                Value::Int(1)
            }
            "remove_call_out" => {
                let func = string(a, 0)?;
                let before = self.callouts.len();
                self.callouts.retain(|c| !(c.ob.id == this.id && c.is(&func)));
                return flag(self.callouts.len() != before);
            }
            "find_call_out" => {
                let func = string(a, 0)?;
                let next = self.callouts.iter().filter(|c| c.ob.id == this.id && c.is(&func)).map(|c| c.due).min();
                Value::Int(next.map_or(-1, |due| (due.saturating_sub(self.now) / 1000) as i64))
            }
            "set_heart_beat" => {
                this.heart.set(number(a, 0)? != 0);
                if this.heart.get() {
                    // the game's own things live by the game's own code, whoever set them going
                    let auth = if this.uid == "root" && *this.maker.borrow() == "root" { Default::default() } else { self.authority() };
                    self.hearts.insert(this.id, (this, auth));
                }
                Value::Int(1)
            }
            "time" => Value::Int(std::time::UNIX_EPOCH.elapsed().map_or(0, |d| d.as_secs() as i64)),
            "random" => {
                let n = number(a, 0)?;
                let r = std::hash::BuildHasher::hash_one(&std::hash::RandomState::new(), self.now);
                Value::Int(if n > 0 { (r % n as u64) as i64 } else { 0 })
            }
            "eval_cost" => Value::Int(self.most_cost.saturating_sub(self.cost) as i64),

            // ----- data -----
            "sizeof" | "strlen" => Value::Int(match arg(a, 0) {
                Value::Array(v) => v.borrow().len(),
                Value::Map(m) => m.borrow().len(),
                Value::Str(s) => s.chars().count(),
                _ => 0,
            } as i64),
            "allocate" => {
                let n = number(a, 0)?.clamp(0, MAX_LEN as i64 + 1) as usize;
                self.new_array(vec![Value::Int(0); n])?
            }
            "member" | "member_array" => {
                // member(array, value) or member_array(value, array)
                let (list, v) = if name == "member" { (arg(a, 0), arg(a, 1)) } else { (arg(a, 1), arg(a, 0)) };
                match list {
                    Value::Array(l) => Value::Int(l.borrow().iter().position(|x| x.same(&v)).map_or(-1, |i| i as i64)),
                    Value::Map(m) => return flag(m.borrow().contains_key(&v.key()?)),
                    Value::Str(s) => Value::Int(place_in(&s, &v)?),
                    _ => Value::Int(-1),
                }
            }
            "m_indices" | "keys" | "m_values" | "values" => {
                let Value::Map(m) = arg(a, 0) else { return Err("expected a mapping".into()) };
                let keys = matches!(name, "m_indices" | "keys");
                let out = m.borrow().values().map(|(k, v)| if keys { k.clone() } else { v.clone() }).collect();
                self.new_array(out)?
            }
            "m_delete" | "map_delete" => {
                let Value::Map(m) = arg(a, 0) else { return Err("expected a mapping".into()) };
                m.borrow_mut().remove(&arg(a, 1).key()?);
                arg(a, 0)
            }
            "filter" | "filter_array" | "map" | "map_array" => {
                let func = self.callback(&this, a, 1, a.get(2))?;
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let list = list.borrow().clone();
                let extra = extras(a);
                let mut out = vec![];
                for v in list {
                    self.charge(1 + extra.len())?;
                    let mut args = vec![v.clone()];
                    args.extend(extra.iter().cloned());
                    let r = self.callback_run(&this, &func, args)?;
                    if name.starts_with("map") {
                        out.push(r);
                    } else if r.truthy() {
                        out.push(v);
                    }
                }
                self.new_array(out)?
            }
            "range" => {
                let (from, to) = (number(a, 0)?, number(a, 1)?);
                let len = to.checked_sub(from).map_or(i64::MAX, |d| d.saturating_add(1)).max(0) as u64;
                if len > MAX_LEN as u64 {
                    return Err("range too large".into());
                }
                self.charge(len as usize)?;
                self.new_array((0..len as i64).map(|i| Value::Int(from + i)).collect())?
            }
            "min" | "max" => {
                // of any number of numbers, or of a list of them
                let list = match &a[..] {
                    [Value::Array(l)] => l.borrow().clone(),
                    _ => a.to_vec(),
                };
                self.charge(list.len())?;
                let mut best: Option<Value> = None;
                for v in list {
                    let less = match (&v, best.as_ref().unwrap_or(&v)) {
                        (Value::Int(x), Value::Int(y)) => x < y,
                        (Value::Int(_) | Value::Float(_), y) => as_float(&v)? < as_float(y)?,
                        _ => return Err(format!("{name}: only numbers can be compared")),
                    };
                    if best.is_none() || less == (name == "min") {
                        best = Some(v);
                    }
                }
                best.unwrap_or(Value::Int(0))
            }
            "abs" => Value::Int(number(a, 0)?.saturating_abs()),
            "trim" => {
                let s = string(a, 0)?;
                self.new_string(s.trim().to_string())?
            }
            "repeat_string" => {
                let (s, n) = (string(a, 0)?, number(a, 1)?.max(0) as usize);
                if s.len().saturating_mul(n) > MAX_STR {
                    return Err("string too long".into());
                }
                self.new_string(s.repeat(n))?
            }
            "sort_array" if matches!(a.get(1), Some(Value::Int(_))) => {
                // 1 sorts upwards, -1 downwards
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let mut list = list.borrow().clone();
                self.charge(list.len() * 4)?;
                // numbers first, then words, then the rest by what it looks like: one order for everything, however mixed
                fn place(v: &Value) -> (u8, f64) {
                    match v {
                        Value::Int(n) => (0, *n as f64),
                        Value::Float(n) => (0, *n),
                        Value::Str(_) => (1, 0.0),
                        _ => (2, 0.0),
                    }
                }
                list.sort_by(|x, y| {
                    let (a, b) = (place(x), place(y));
                    a.0.cmp(&b.0).then(a.1.total_cmp(&b.1)).then_with(|| match (x, y) {
                        (Value::Int(x), Value::Int(y)) => x.cmp(y),
                        (Value::Int(_), _) if a.0 == 0 => std::cmp::Ordering::Less,
                        (_, Value::Int(_)) if a.0 == 0 => std::cmp::Ordering::Greater,
                        (Value::Str(x), Value::Str(y)) => x.cmp(y),
                        _ => x.text().cmp(&y.text()),
                    })
                });
                if number(a, 1)? < 0 {
                    list.reverse();
                }
                self.new_array(list)?
            }
            "sort_array" => {
                let func = self.callback(&this, a, 1, a.get(2))?;
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let list = list.borrow().clone();
                let sorted = self.merge_sort(list, &this, &func)?;
                self.new_array(sorted)?
            }
            "explode" => {
                let (s, sep) = (string(a, 0)?, string(a, 1)?);
                let parts: Vec<Value> = if sep.is_empty() {
                    s.chars().map(|c| Value::str(c.to_string())).collect()
                } else {
                    s.split(&*sep).map(Value::str).collect()
                };
                self.new_array(parts)?
            }
            "implode" => {
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let sep = string(a, 1)?;
                let mut out = String::new();
                for (i, v) in list.borrow().iter().enumerate() {
                    if i > 0 {
                        out.push_str(&sep);
                    }
                    out.push_str(&v.text());
                    if out.len() > MAX_STR {
                        return Err("string too long".into());
                    }
                }
                self.new_string(out)?
            }
            "replace_string" => {
                let (s, from, to) = (string(a, 0)?, string(a, 1)?, string(a, 2)?);
                if from.is_empty() {
                    return Ok(Value::Str(s));
                }
                if s.matches(&*from).count().saturating_mul(to.len()) > MAX_STR {
                    return Err("string too long".into());
                }
                self.new_string(s.replace(&*from, &to))?
            }
            "strsrch" => {
                Value::Int(place_in(&string(a, 0)?, &arg(a, 1))?)
            }
            "regexp" | "regreplace" => {
                let re = regex::RegexBuilder::new(&string(a, 1)?)
                    .size_limit(1_000_000)
                    .build()
                    .map_err(|e| format!("bad regular expression: {e}"))?;
                self.charge(100)?;
                if name == "regreplace" {
                    // replaces every match; $1 refers to a group
                    let (s, to) = (string(a, 0)?, string(a, 2)?);
                    if re.find_iter(&s).count().saturating_mul(to.len() + s.len().min(1024)) > 4 * MAX_STR {
                        return Err("string too long".into());
                    }
                    self.new_string(re.replace_all(&s, &*to).into_owned())?
                } else {
                    // regexp(array, pattern) keeps matching lines; regexp(string, pattern) returns the groups
                    match arg(a, 0) {
                        Value::Array(list) => {
                            let out = list.borrow().iter()
                                .filter(|v| matches!(v, Value::Str(s) if re.is_match(s)))
                                .cloned()
                                .collect();
                            self.new_array(out)?
                        }
                        Value::Str(s) => match re.captures(&s) {
                            Some(c) => {
                                let groups = c.iter().map(|g| Value::str(g.map_or("", |g| g.as_str()))).collect();
                                self.new_array(groups)?
                            }
                            None => Value::Int(0),
                        },
                        _ => Value::Int(0),
                    }
                }
            }
            // a name as it is compared: lower case, single spaces, no "the" or "a" before it (engine_articles in messages.txt)
            "simplify" => Value::str(crate::words::simplify(&string(a, 0)?)),
            // what a name looks like: the same for two that could be taken for each other
            "looks" => Value::str(crate::words::looks(&string(a, 0)?)),
            "lower_case" => Value::str(string(a, 0)?.to_lowercase()),
            "upper_case" => Value::str(string(a, 0)?.to_uppercase()),
            "capitalize" => {
                let s = string(a, 0)?;
                let mut c = s.chars();
                Value::str(c.next().map(|x| x.to_uppercase().chain(c).collect::<String>()).unwrap_or_default())
            }
            "to_int" => Value::Int(match arg(a, 0) {
                Value::Int(n) => n,
                Value::Float(x) => x as i64,
                Value::Str(s) => s.trim().parse().unwrap_or(0),
                _ => 0,
            }),
            "to_string" => {
                let s = arg(a, 0).text();
                self.new_string(s)?
            }
            "sprintf" => {
                let s = sprintf(&string(a, 0)?, &a[1..])?;
                self.new_string(s)?
            }

            // ----- Redis, for the trusted parts of the mudlib -----
            "redis_enabled" => return flag(self.kv.is_some()),
            "redis_cmd" => {
                let Value::Array(list) = arg(a, 0) else { return Err("redis_cmd takes an array of strings".into()) };
                let words: Vec<String> = list.borrow().iter().map(|v| match v {
                    Value::Str(s) => Ok(s.to_string()),
                    Value::Int(n) => Ok(n.to_string()),
                    _ => Err("redis_cmd takes strings and numbers".to_string()),
                }).collect::<Result<_, _>>()?;
                if words.len() > 16 || words.iter().any(|w| w.len() > MAX_STR / 8) {
                    return Err("redis_cmd: too many or too long arguments".into());
                }
                self.check("redis", words.first().map_or("", |w| w.as_str()), "redis_cmd")?;
                self.charge(20)?;
                let Some(kv) = self.kv.as_mut() else { return Ok(Value::Int(0)) };
                let reply = kv.script(&words)?;
                self.from_redis(&reply, 0)?
            }
            // ----- files and persistence, all checked by the master object -----
            "save_object" => {
                let path = self.data_path(&string(a, 0)?, "write", "save_object")?;
                self.save_object(&this, &path)?;
                Value::Int(1)
            }
            "restore_object" => {
                let path = self.data_path(&string(a, 0)?, "read", "restore_object")?;
                return flag(self.restore_object(&this, &path)?);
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
                return flag(file.and_then(|mut f| f.write_all(text.as_bytes())).is_ok());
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
                return flag(path.is_file());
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
                return flag(std::fs::create_dir(path).is_ok());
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
                return flag(std::fs::remove_file(path).is_ok());
            }
            "update" => {
                let path = string(a, 0)?;
                self.check("update", &path, "update")?;
                self.update(&path)?;
                Value::Int(1)
            }
            // Hashing is slow on purpose, so it runs elsewhere and calls back with the result.
            "hash_password" => {
                self.check("password", "", name)?;
                self.password_job(&this, string(a, 0)?.to_string(), None, &string(a, 1)?)?;
                Value::Int(1)
            }
            "check_password" => {
                self.check("password", "", name)?;
                let hash = string(a, 1)?.to_string();
                self.password_job(&this, string(a, 0)?.to_string(), Some(hash), &string(a, 2)?)?;
                Value::Int(1)
            }
            "save_variables" => self.save_variables(&this)?,
            "restore_variables" => {
                let Value::Map(m) = arg(a, 0) else { return Err("expected a mapping".into()) };
                self.restore_variables(&this, &m.borrow());
                Value::Int(1)
            }
            "memory_report" => {
                self.check("memory", "", name)?;
                self.collect_later = true;
                let report = self.memory_report();
                Value::str(report)
            }
            "query_admin" => Value::str(self.admin.as_str()),
            // the wizards whose code is behind what is running now; none when it is all the game's own
            "authors" => {
                let names = self.authority().iter().map(|n| Value::str(n.as_str())).collect();
                self.new_array(names)?
            }
            // is this the code that lets someone make the administrator's character from another machine? Without one, or with a
            // wrong one, the right code is written to the server's log
            "admin_code" => {
                if !self.authority().is_empty() {
                    return Err("permission denied: admin_code".into());
                }
                let right = !self.admin_code.is_empty() && matches!(arg(a, 0), Value::Str(s) if s.eq_ignore_ascii_case(&self.admin_code));
                if !right {
                    println!("Someone asked for the administrator's name, {}. The code to make that character with is {}", self.admin, self.admin_code);
                }
                return flag(right);
            }
            // old-style characters (a login that is its own character) are off unless a test switches them on
            "legacy_login" => return flag(std::env::var("MUD_LEGACY_LOGIN").as_deref() == Ok("1")),
            "mail_enabled" => Value::Int(self.mail.is_some() as i64),
            "mail_code" => {
                self.check("mail", "", name)?;
                let (purpose, who, address) = (string(a, 0)?.to_string(), string(a, 1)?.to_string(), string(a, 2)?.to_string());
                let (subject, letter) = (string(a, 3)?.to_string(), string(a, 4)?.to_string());
                Value::Int(self.mail_code(&purpose, &who, &address, (&subject, &letter)) as i64)
            }
            // the address if the code is right, 0 if wrong, -1 if none is waiting
            "mail_check" => {
                self.check("mail", "", name)?;
                let (purpose, who, code) = (string(a, 0)?.to_string(), string(a, 1)?.to_string(), string(a, 2)?.to_string());
                match self.mail.as_ref().map(|m| m.check(&purpose, &who, &code)) {
                    Some(crate::mail::Check::Right(address)) => Value::str(address),
                    Some(crate::mail::Check::Wrong) => Value::Int(0),
                    _ => Value::Int(-1),
                }
            }
            "auth_providers" => {
                let names = self.auth.as_ref().map(|a| a.names()).unwrap_or_default();
                self.new_array(names.into_iter().map(Value::str).collect())?
            }
            // the link a player opens to sign in, or 0
            "auth_start" => {
                self.check("auth", "", name)?;
                let provider = string(a, 0)?;
                match self.auth.as_ref().and_then(|o| o.start(this.id, &provider)) {
                    Some(url) => Value::str(url),
                    None => Value::Int(0),
                }
            }
            // what came back, once the player types the code; 0 = not that code, -1 = start again
            "auth_confirm" => {
                self.check("auth", "", name)?;
                let code = string(a, 0)?;
                match self.auth.as_ref().map(|o| o.confirm(this.id, &code)) {
                    Some(crate::oidc::Confirm::Done(who)) => {
                        let mut out = Mapping::new();
                        for (k, v) in [
                            ("provider", Value::str(who.provider)),
                            ("key", Value::str(who.key.as_str())),
                            ("email", Value::str(who.email.as_str())),
                            ("verified", Value::Int(who.verified as i64)),
                        ] {
                            out.insert(Key::Str(k.into()), (Value::str(k), v));
                        }
                        Value::mapping(out)
                    }
                    Some(crate::oidc::Confirm::Waiting) => Value::Int(0),
                    _ => Value::Int(-1),
                }
            }
            "shutdown" => {
                self.check("shutdown", "", "shutdown")?;
                self.stop = true;
                Value::Int(1)
            }

            // ----- sockets and databases -----
            "socket_connect" => {
                let (host, port) = (string(a, 0)?, port(a, 1)?);
                self.check("socket", &host, name)?;
                Value::Int(self.socket_connect(&this, &string(a, 2)?, &host, port)? as i64)
            }
            "socket_listen" | "socket_udp" => {
                let port = port(a, 0)?;
                self.check("socket", &port.to_string(), name)?;
                let func = string(a, 1)?;
                Value::Int(self.socket_bind(&this, &func, port, name == "socket_udp")? as i64)
            }
            "socket_write" => return flag(self.socket_send(&this, number(a, 0)? as u64, string(a, 1)?.to_string(), None)?),
            "socket_sendto" => {
                let to = (string(a, 1)?.to_string(), port(a, 2)?);
                self.check("socket", &to.0, name)?;
                return flag(self.socket_send(&this, number(a, 0)? as u64, string(a, 3)?.to_string(), Some(to))?);
            }
            "socket_close" => return flag(self.socket_close(&this, number(a, 0)? as u64)),
            "db_open" => {
                let db = string(a, 0)?;
                self.check("database", &db, name)?;
                Value::Int(self.db_open(&this, &db)? as i64)
            }
            "db_exec" => {
                self.check("database", "", name)?;
                let params = match arg(a, 2) {
                    Value::Array(l) => l.borrow().clone(),
                    _ => vec![],
                };
                self.db_exec(&this, number(a, 0)? as u64, &string(a, 1)?, &params)?
            }
            "db_close" => return flag(self.db_close(&this, number(a, 0)? as u64)),

            _ => return Err(format!("unknown function {name}()")),
        })
    }

    fn callback(&mut self, this: &Ob, args: &[Value], i: usize, target: Option<&Value>) -> Result<Callback, String> {
        Ok(match args.get(i) {
            Some(Value::Closure(c)) => Callback::Closure(c.clone()),
            _ => {
                let target = match target {
                    Some(v) => self.object_or_path(v)?,
                    None => this.clone(),
                };
                Callback::Named(target, string(args, i)?)
            }
        })
    }

    pub fn callback_run(&mut self, caller: &Ob, f: &Callback, args: Vec<Value>) -> R {
        match f {
            Callback::Closure(c) => self.run_closure(c, args),
            Callback::Named(ob, name) => self.call_from(caller, ob, name, args),
        }
    }

    fn merge_sort(&mut self, mut list: Vec<Value>, ob: &Ob, func: &Callback) -> Result<Vec<Value>, String> {
        if list.len() < 2 {
            return Ok(list);
        }
        let right = list.split_off(list.len() / 2);
        let left = self.merge_sort(list, ob, func)?;
        let right = self.merge_sort(right, ob, func)?;
        let mut out = Vec::with_capacity(left.len() + right.len());
        let (mut l, mut r) = (left.into_iter().peekable(), right.into_iter().peekable());
        while let (Some(a), Some(b)) = (l.peek(), r.peek()) {
            self.charge(1)?;
            let after = matches!(self.callback_run(ob, func, vec![a.clone(), b.clone()])?, Value::Int(n) if n > 0);
            out.extend(if after { r.next() } else { l.next() });
        }
        out.extend(l);
        out.extend(r);
        Ok(out)
    }
}

fn port(args: &[Value], i: usize) -> Result<u16, String> {
    u16::try_from(number(args, i)?).map_err(|_| "bad port number".into())
}

/// %s %d %i %O %%, with optional width and - for left alignment.
fn sprintf(format: &str, args: &[Value]) -> Result<String, String> {
    let mut out = String::new();
    let mut chars = format.chars().peekable();
    let mut args = args.iter();
    while let Some(c) = chars.next() {
        if c != '%' {
            out.push(c);
            continue;
        }
        let left = chars.next_if_eq(&'-').is_some();
        let centre = !left && chars.next_if_eq(&'|').is_some();
        let zero = !left && !centre && chars.next_if_eq(&'0').is_some();
        let mut width = 0usize;
        while let Some(d) = chars.peek().and_then(|c| c.to_digit(10)) {
            width = (width * 10 + d as usize).min(1000);
            chars.next();
        }
        let mut precision = None;
        if chars.next_if_eq(&'.').is_some() {
            let mut p = 0usize;
            while let Some(d) = chars.peek().and_then(|c| c.to_digit(10)) {
                p = (p * 10 + d as usize).min(20);
                chars.next();
            }
            precision = Some(p);
        }
        match chars.next() {
            Some('%') => out.push('%'),
            Some('f') => {
                let x = match args.next() {
                    Some(Value::Float(x)) => *x,
                    Some(Value::Int(n)) => *n as f64,
                    _ => return Err("sprintf: %f needs a number".into()),
                };
                let text = format!("{x:.*}", precision.unwrap_or(6));
                if left {
                    out += &format!("{text:<width$}");
                } else {
                    out += &format!("{text:>width$}");
                }
            }
            Some('s' | 'd' | 'i' | 'O') => {
                let text = args.next().ok_or("sprintf: too few arguments")?.text();
                if centre {
                    out += &format!("{text:^width$}");
                } else if zero && matches!(args_prev_is_number(&text), true) {
                    out += &format!("{text:0>width$}");
                } else if left {
                    out += &format!("{text:<width$}");
                } else {
                    out += &format!("{text:>width$}");
                }
            }
            _ => return Err("sprintf: unsupported format".into()),
        }
        if out.len() > MAX_STR {
            return Err("string too long".into());
        }
    }
    Ok(out)
}

/// Numbers, strings, arrays and mappings; anything else becomes null.
fn json(value: &Value, depth: usize) -> serde_json::Value {
    use serde_json::Value as Json;
    match value {
        Value::Int(n) => Json::from(*n),
        Value::Float(x) => Json::from(*x),
        Value::Str(s) => Json::from(s.to_string()),
        Value::Array(a) if depth < 4 => Json::Array(a.borrow().iter().take(200).map(|v| json(v, depth + 1)).collect()),
        Value::Map(m) if depth < 4 => Json::Object(m.borrow().values().take(200).map(|(k, v)| (k.text().to_string(), json(v, depth + 1))).collect()),
        _ => Json::Null,
    }
}

// ---------- extra efuns: helpers, introspection, text tools, logs, wizard data ----------

fn strip_ansi(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut chars = s.chars().peekable();
    while let Some(c) = chars.next() {
        if c == '\x1b' && chars.peek() == Some(&'[') {
            for d in chars.by_ref() {
                if d.is_ascii_alphabetic() {
                    break;
                }
            }
        } else {
            out.push(c);
        }
    }
    out
}

fn visible_len(s: &str) -> usize {
    strip_ansi(s).chars().count()
}

fn pad(text: &str, width: usize, right: bool) -> String {
    let fill = " ".repeat(width.saturating_sub(visible_len(text)));
    if right { format!("{fill}{text}") } else { format!("{text}{fill}") }
}

fn good_name(s: &str, max: usize) -> bool {
    !s.is_empty() && s.len() <= max && s.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || "_.-".contains(c)) && !s.starts_with('.')
}

/// "2026-12-17 09:05:11" in UTC
pub fn stamp(secs: u64) -> String {
    let (days, rest) = (secs / 86400, secs % 86400);
    let z = days as i64 + 719468;
    let era = z.div_euclid(146097);
    let doe = z.rem_euclid(146097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let day = doy - (153 * mp + 2) / 5 + 1;
    let month = if mp < 10 { mp + 3 } else { mp - 9 };
    let year = yoe + era * 400 + (month <= 2) as i64;
    format!("{year:04}-{month:02}-{day:02} {:02}:{:02}:{:02}", rest / 3600, rest % 3600 / 60, rest % 60)
}

const MAX_DATA_KEYS: usize = 100;

impl Driver {
    fn data_dir(&self, uid: &str) -> Result<std::path::PathBuf, String> {
        if !good_name(uid, 40) {
            return Err("this object has no data area".into());
        }
        self.resolve(&format!("/data/store/{uid}"))
    }

    /// Efuns that live apart from the core set. None means "not one of mine".
    fn extra(&mut self, name: &str, a: &[Value], this: &Ob) -> Option<R> {
        Some(self.extra_run(name, a, this).map_err(|e| e)).filter(|_| {
            matches!(name, "unique" | "function_exists" | "inherit_list" | "functions" | "variables" | "ansi_strip" | "wrap_text"
                | "columns" | "format_table" | "dump_value" | "log_file" | "trace" | "save_data" | "load_data" | "delete_data"
                | "data_keys" | "store_sync" | "store_load" | "call_other" | "apply" | "map" | "filter" | "map_array" | "filter_array")
        }).and_then(|r| match r {
            Err(e) if e == "\0not mine" => None,
            other => Some(other),
        })
    }

    fn extra_run(&mut self, name: &str, a: &[Value], this: &Ob) -> R {
        Ok(match name {
            "unique" => {
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let list = list.borrow().clone();
                self.charge(list.len() * 2)?;
                let mut out: Vec<Value> = vec![];
                for v in list {
                    if !out.iter().any(|x| x.same(&v)) {
                        out.push(v);
                    }
                }
                self.new_array(out)?
            }
            "map" | "filter" | "map_array" | "filter_array" => {
                // arrays are handled in the core set; this is the version for mappings
                let Value::Map(m) = arg(a, 0) else { return Err("\0not mine".into()) };
                let func = self.callback(this, a, 1, a.get(2))?;
                let entries: Vec<(Key, Value, Value)> = m.borrow().iter().map(|(k, (key, v))| (k.clone(), key.clone(), v.clone())).collect();
                let extra = extras(a);
                let mut out = Mapping::new();
                for (k, key, v) in entries {
                    self.charge(1 + extra.len())?;
                    let mut args = vec![key.clone(), v.clone()];
                    args.extend(extra.iter().cloned());
                    let r = self.callback_run(this, &func, args)?;
                    if name.starts_with("map") {
                        out.insert(k, (key, r));
                    } else if r.truthy() {
                        out.insert(k, (key, v));
                    }
                }
                Value::mapping(out)
            }
            // call_other(ob, "fn", args...) and apply(ob, "fn", ({ args })): the function name can be a variable
            "call_other" | "apply" => {
                let target = self.object_or_path(&arg(a, 0))?;
                let func = string(a, 1)?;
                let args: Vec<Value> = if name == "apply" {
                    match arg(a, 2) {
                        Value::Array(list) => list.borrow().clone(),
                        _ => vec![],
                    }
                } else {
                    a.iter().skip(2).cloned().collect()
                };
                self.call_from(this, &target, &func, args)?
            }
            "function_exists" => {
                let target = match a.get(1) {
                    Some(v) => self.object_or_path(v)?,
                    None => this.clone(),
                };
                let found = target.program.funcs.get(&*string(a, 0)?).is_some_and(|f| !f.private);
                Value::Int(found as i64)
            }
            "inherit_list" => {
                let target = match a.first() {
                    Some(v) => self.object_or_path(v)?,
                    None => this.clone(),
                };
                let list = target.program.inherits.iter().map(|p| Value::str(p.as_str())).collect();
                self.new_array(list)?
            }
            "functions" | "variables" => {
                let target = match a.first() {
                    Some(v) => self.object_or_path(v)?,
                    None => this.clone(),
                };
                let mut names: Vec<String> = if name == "functions" {
                    target.program.funcs.iter().filter(|(_, f)| !f.private).map(|(n, _)| n.clone()).collect()
                } else {
                    target.program.globals.iter().map(|g| g.name.clone()).collect()
                };
                names.sort();
                let list = names.into_iter().map(Value::str).collect();
                self.new_array(list)?
            }
            "ansi_strip" => {
                let s = strip_ansi(&string(a, 0)?);
                self.new_string(s)?
            }
            "wrap_text" => {
                let text = string(a, 0)?;
                let width = number(a, 1)?.clamp(10, 500) as usize;
                let indent = " ".repeat(number(a, 2)?.clamp(0, 20) as usize);
                self.charge(text.len() / 8)?;
                let mut out = String::new();
                for paragraph in text.split('\n') {
                    let mut line = String::new();
                    for word in paragraph.split_whitespace() {
                        if !line.is_empty() && visible_len(&line) + 1 + visible_len(word) > width {
                            out += &line;
                            out.push('\n');
                            line = indent.clone();
                        } else if !line.is_empty() {
                            line.push(' ');
                        }
                        line += word;
                    }
                    out += &line;
                    out.push('\n');
                }
                if !text.ends_with('\n') {
                    out.pop();
                }
                self.new_string(out)?
            }
            "columns" => {
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let items: Vec<String> = list.borrow().iter().map(|v| v.text()).collect();
                let width = if a.len() > 1 { number(a, 1)?.clamp(20, 500) as usize } else { 78 };
                self.charge(items.len())?;
                let cell = items.iter().map(|s| visible_len(s)).max().unwrap_or(0) + 2;
                let cols = (width / cell).max(1);
                let rows = items.len().div_ceil(cols);
                let mut out = String::new();
                for r in 0..rows {
                    let mut line = String::new();
                    for c in 0..cols {
                        if let Some(item) = items.get(c * rows + r) {
                            line += &pad(item, cell, false);
                        }
                    }
                    out += line.trim_end();
                    out.push('\n');
                }
                self.new_string(out)?
            }
            "format_table" => {
                let Value::Array(rows) = arg(a, 0) else { return Err("expected an array of rows".into()) };
                let mut grid: Vec<Vec<Value>> = vec![];
                let headers = match arg(a, 1) {
                    Value::Array(h) => Some(h.borrow().clone()),
                    _ => None,
                };
                for r in rows.borrow().iter() {
                    let Value::Array(cells) = r else { return Err("each row must be an array".into()) };
                    grid.push(cells.borrow().clone());
                }
                self.charge(grid.iter().map(Vec::len).sum::<usize>())?;
                let columns = grid.iter().map(Vec::len).chain(headers.iter().map(Vec::len)).max().unwrap_or(0);
                let text = |v: Option<&Value>| v.map_or(String::new(), Value::text);
                let mut widths = vec![0usize; columns];
                for row in grid.iter().chain(headers.iter()) {
                    for (i, w) in widths.iter_mut().enumerate() {
                        *w = (*w).max(visible_len(&text(row.get(i))));
                    }
                }
                let line = |row: &[Value]| {
                    let cells: Vec<String> = (0..columns).map(|i| pad(&text(row.get(i)), widths[i], matches!(row.get(i), Some(Value::Int(_))))).collect();
                    format!("{}\n", cells.join("  ").trim_end())
                };
                let mut out = String::new();
                if let Some(h) = &headers {
                    out += &line(h);
                    out += &format!("{}\n", "-".repeat(widths.iter().sum::<usize>() + 2 * columns.saturating_sub(1)));
                }
                for row in &grid {
                    out += &line(row);
                }
                self.new_string(out)?
            }
            "dump_value" => {
                let mut text = arg(a, 0).text();
                if text.len() > 8192 {
                    text.truncate(8192);
                    text.push_str("...");
                }
                self.new_string(text)?
            }
            "trace" => {
                let names: Vec<Value> = self.stack.iter().rev().map(|(o, _)| Value::str(o.name.as_str())).collect();
                self.new_array(names)?
            }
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
                        return Ok(Value::Int(0));
                    }
                }
                let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs());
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
                    return Ok(Value::mapping(m));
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
                    return self.new_array(list);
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
                        let at = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_millis() as u64);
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
            _ => return Err("\0not mine".into()),
        })
    }
}

fn args_prev_is_number(text: &str) -> bool {
    !text.is_empty() && text.trim_start_matches('-').chars().all(|c| c.is_ascii_digit())
}
