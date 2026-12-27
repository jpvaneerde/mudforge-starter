//! Numbers, arrays and mappings.
use super::*;

impl Driver {
    pub(super) fn values(&mut self, name: &str, a: &[Value], f: &Frame) -> Found {
        let this = &f.this;
        Ok(Some(match name {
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
            "floatp" => flag(matches!(arg(a, 0), Value::Float(_))),
            "classp" => flag(matches!(arg(a, 0), Value::Map(_))),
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

            "stringp" => flag(matches!(arg(a, 0), Value::Str(_))),
            "intp" => flag(matches!(arg(a, 0), Value::Int(_))),
            "arrayp" | "pointerp" => flag(matches!(arg(a, 0), Value::Array(_))),
            "mapp" => flag(matches!(arg(a, 0), Value::Map(_))),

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
                    return Ok(Some(Value::Int(board.borrow().values().fold(0i64, |sum, (_, v)| sum.saturating_add(of(v))))));
                }
                let mut all: Vec<(i64, Value)> = board.borrow().values().map(|(k, v)| (of(v), k.clone())).collect();
                all.sort_by_key(|(n, _)| std::cmp::Reverse(*n));
                all.truncate(number(a, 2)?.clamp(0, MAX_LEN as i64) as usize);
                self.new_array(all.into_iter().map(|(_, k)| k).collect())?
            }
            "time" => Value::Int(std::time::UNIX_EPOCH.elapsed().map_or(0, |d| d.as_secs() as i64)),
            "random" => {
                let n = number(a, 0)?;
                let r = std::hash::BuildHasher::hash_one(&std::hash::RandomState::new(), self.now);
                Value::Int(if n > 0 { (r % n as u64) as i64 } else { 0 })
            }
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
                    Value::Map(m) => flag(m.borrow().contains_key(&v.key()?)),
                    Value::Str(s) => Value::Int(super::text::place_in(&s, &v)?),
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
            // for an array, or for a mapping: then the function gets the key and the value
            "filter" | "filter_array" | "map" | "map_array" => {
                let func = self.callback(this, a, 1, a.get(2))?;
                let extra = extras(a);
                if let Value::Map(m) = arg(a, 0) {
                    let entries: Vec<(Key, Value, Value)> = m.borrow().iter().map(|(k, (key, v))| (k.clone(), key.clone(), v.clone())).collect();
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
                    return Ok(Some(Value::mapping(out)));
                }
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let list = list.borrow().clone();
                let mut out = vec![];
                for v in list {
                    self.charge(1 + extra.len())?;
                    let mut args = vec![v.clone()];
                    args.extend(extra.iter().cloned());
                    let r = self.callback_run(this, &func, args)?;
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
                let list = match a {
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
                let func = self.callback(this, a, 1, a.get(2))?;
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let list = list.borrow().clone();
                let sorted = self.merge_sort(list, this, &func)?;
                self.new_array(sorted)?
            }
            "to_int" => Value::Int(match arg(a, 0) {
                Value::Int(n) => n,
                Value::Float(x) => x as i64,
                Value::Str(s) => s.trim().parse().unwrap_or(0),
                _ => 0,
            }),
            _ => return Ok(None),
        }))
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

fn as_float(v: &Value) -> Result<f64, String> {
    match v {
        Value::Int(n) => Ok(*n as f64),
        Value::Float(x) => Ok(*x),
        _ => Err("only numbers can be compared".into()),
    }
}
