//! Objects: loading, moving, calling and asking them, timers, and who is behind a call.
use super::*;

impl Driver {
    pub(super) fn objects(&mut self, name: &str, a: &[Value], f: &Frame) -> Found {
        let this = &f.this;
        Ok(Some(match name {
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
            "trace" => {
                let names: Vec<Value> = self.stack.iter().rev().map(|(o, _)| Value::str(o.name.as_str())).collect();
                self.new_array(names)?
            }
            "this_object" => Value::Object(this.clone()),
            "this_player" => maybe(self.player.clone()),
            "previous_object" => maybe(f.previous.clone()),
            // previous_object() is also 0 for a destructed caller, so callbacks must ask this instead
            // true when no wizard's code is anywhere in the chain of calls
            "trusted" => flag(self.authority().is_empty()),
            // only for the test that the engine survives its own bugs
            "engine_panic" if std::env::var_os("MUD_TEST_PANIC").is_some() => panic!("test panic"),
            "called_by_driver" => flag(f.previous.is_none()),
            "load_object" => Value::Object(self.load_object(&string(a, 0)?)?),
            "find_object" => maybe(self.names.get(&*string(a, 0)?).cloned()),
            "clone_object" => Value::Object(self.clone_object(&string(a, 0)?)?),
            "functionp" => flag(matches!(arg(a, 0), Value::Closure(_))),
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

            "shadow" => {
                let target = object(a, 0)?;
                self.check("shadow", &target.name.clone(), "shadow")?;
                if target.id == this.id || this.shadowing.borrow().is_some() || target.shadowing.borrow().is_some() {
                    return Ok(Some(Value::Int(0)));
                }
                target.shadows.borrow_mut().push(this.clone());
                *this.shadowing.borrow_mut() = Some(target.clone());
                Value::Object(target)
            }
            "unshadow" => {
                self.unshadow(this);
                Value::Int(1)
            }
            "query_shadowing" => maybe(object(a, 0)?.shadowing.borrow().clone()),

            "destruct" => {
                let target = if a.is_empty() { this.clone() } else { object(a, 0)? };
                // what a wizard's code made is that wizard's to remove; anything else goes to the master
                let maker = target.maker.borrow().clone();
                if maker == "root" || !self.authority().iter().all(|u| *u == maker) {
                    self.check("destruct", &target.name.clone(), "destruct")?;
                }
                self.destruct(&target);
                Value::Int(0)
            }
            "file_name" => Value::str(if a.is_empty() { this.name.clone() } else { object(a, 0)?.name.clone() }),
            "objectp" => flag(matches!(arg(a, 0).live(), Value::Object(_))),
            "move_object" => {
                // move_object(dest) moves this object; move_object(ob, dest) moves ob.
                let (ob, dest) = if a.len() < 2 { (this.clone(), arg(a, 0)) } else { (object(a, 0)?, arg(a, 1)) };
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
                let ob = if a.is_empty() { this.clone() } else { object(a, 0)? };
                maybe(ob.env.borrow().clone())
            }
            "all_inventory" => {
                let ob = if a.is_empty() { this.clone() } else { object(a, 0)? };
                let inv = ob.inv.borrow().iter().cloned().map(Value::Object).collect();
                self.new_array(inv)?
            }
            "first_inventory" => {
                let ob = if a.is_empty() { this.clone() } else { object(a, 0)? };
                maybe(ob.inv.borrow().first().cloned())
            }
            "present" => {
                // in what something holds, in a list of things, or in and around whoever asks
                let among: Vec<Ob> = match a.get(1) {
                    Some(Value::Array(l)) => l.borrow().iter().filter_map(|v| match v { Value::Object(o) if !o.dead.get() => Some(o.clone()), _ => None }).collect(),
                    Some(_) => object(a, 1)?.inv.borrow().clone(),
                    None => {
                        let env = this.env.borrow().clone();
                        std::iter::once(this.clone()).chain(env).flat_map(|c| c.inv.borrow().clone()).collect()
                    }
                };
                let name = match arg(a, 0) {
                    Value::Object(o) => return Ok(Some(among.into_iter().find(|i| i.id == o.id).map_or(Value::Int(0), Value::Object))),
                    Value::Str(s) => s,
                    _ => return Ok(Some(Value::Int(0))),
                };
                for item in &among {
                    if !item.dead.get() && self.call(item, "id", vec![Value::Str(name.clone())])?.truthy() {
                        return Ok(Some(Value::Object(item.clone())));
                    }
                }
                // "goblin 2", "2.goblin"
                if let Some((what, mut n)) = crate::words::numbered(&name) {
                    let what = Value::str(what);
                    for item in among {
                        if !item.dead.get() && self.call(&item, "id", vec![what.clone()])?.truthy() {
                            n -= 1;
                            if n == 0 {
                                return Ok(Some(Value::Object(item)));
                            }
                        }
                    }
                }
                Value::Int(0)
            }

            "living" => flag(object(a, 0).is_ok_and(|o| o.living.get())),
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
            "call_out" => {
                let delay = number(a, 1)?.clamp(0, 86_400) as u64;
                let func = self.callback(this, a, 0, None)?;
                let extra = a.iter().skip(2).cloned().collect();
                self.call_out(this, func, delay, extra)?;
                Value::Int(1)
            }
            "remove_call_out" => {
                let func = string(a, 0)?;
                let before = self.callouts.len();
                self.callouts.retain(|c| !(c.ob.id == this.id && c.is(&func)));
                return Ok(Some(flag(self.callouts.len() != before)));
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
                    self.hearts.insert(this.id, (this.clone(), auth));
                }
                Value::Int(1)
            }
            "eval_cost" => Value::Int(self.most_cost.saturating_sub(self.cost) as i64),

            "update" => {
                let path = string(a, 0)?;
                self.check("update", &path, "update")?;
                self.update(&path)?;
                Value::Int(1)
            }
            "save_variables" => self.save_variables(this)?,
            "restore_variables" => {
                let Value::Map(m) = arg(a, 0) else { return Err("expected a mapping".into()) };
                self.restore_variables(this, &m.borrow());
                Value::Int(1)
            }
            _ => return Ok(None),
        }))
    }
}
