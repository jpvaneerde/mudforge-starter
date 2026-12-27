//! The interpreter. Every execution has an evaluation budget so no script can hang the game.
use super::compile::{Expr, Func, Program, Stmt};
use super::value::*;
use super::Driver;
use std::rc::Rc;

pub const MAX_COST: u64 = 1_000_000;
const MAX_DEPTH: usize = 48;

pub struct Frame {
    pub this: Ob,
    pub previous: Option<Ob>,
    pub parents: Rc<Vec<(String, Rc<Program>)>>,
    locals: Vec<(String, Value)>,
    /// where an error happened (0: nowhere yet)
    line: u32,
}

enum Flow {
    Normal,
    Break,
    Continue,
    Return(Value),
}

type R = Result<Value, String>;

impl Driver {
    /// For evaluating a variable initialiser outside any function.
    pub fn frame_for(&self, ob: &Ob) -> Frame {
        Frame { this: ob.clone(), previous: None, parents: Default::default(), locals: vec![], line: 0 }
    }

    pub fn charge(&mut self, n: usize) -> Result<(), String> {
        self.cost += n as u64;
        if self.cost > self.most(self.most_cost) {
            return Err("evaluation cost exceeded".into());
        }
        // The clock is read now and then: cost does not count slow efuns, such as big sorts or file reads.
        self.clock_ticks += 1;
        if self.clock_ticks >= 256 {
            self.clock_ticks = 0;
            if self.over_time() {
                self.timed_out = true;
                return Err("time limit exceeded".into());
            }
        }
        Ok(())
    }

    /// call_other: a missing function or destructed object gives 0.
    pub fn call(&mut self, ob: &Ob, name: &str, args: Vec<Value>) -> R {
        if ob.dead.get() {
            return Ok(Value::Int(0));
        }
        // A shadow that has the function answers instead, unless it is the one asking.
        let caller = self.stack.last().map(|(o, _)| o.id);
        let shadow = ob.shadows.borrow().iter().rev()
            .take_while(|s| Some(s.id) != caller)
            .find(|s| !s.dead.get() && s.program.funcs.get(name).is_some_and(|f| !f.private))
            .cloned();
        let target = match shadow {
            Some(s) if ob.program.funcs.get(name).is_none_or(|f| !f.private) => s,
            _ => ob.clone(),
        };
        match target.program.funcs.get(name).cloned() {
            Some(f) => {
                target.last_used.set(self.now);
                self.invoke(target, &f, name, args)
            }
            None => Ok(Value::Int(0)),
        }
    }

    /// A call coming from another object: private functions are hidden.
    pub fn call_from(&mut self, caller: &Ob, ob: &Ob, name: &str, args: Vec<Value>) -> R {
        if caller.id != ob.id && ob.program.funcs.get(name).is_some_and(|f| f.private) {
            return Ok(Value::Int(0));
        }
        self.sandbox_call(caller, ob, name)?;
        if caller.uid == ob.uid {
            return self.call(ob, name, args);
        }
        // a wizard's mistake is found here, in the wizard's own file, not later in the game's
        if caller.uid != "root" && ob.uid == "root" {
            if let Some(f) = ob.program.funcs.get(name) {
                if let Some((i, kind)) = f.kinds.iter().enumerate().find(|(i, k)| args.get(*i).is_some_and(|v| !k.fits(v))) {
                    return Err(format!("argument {} of {name}() should be {}", i + 1, kind.called()));
                }
            }
        }
        // between the game and a wizard's code, and between two wizards, arrays and mappings are handed over as copies:
        // nobody gets hold of another's own tables by asking for them
        let args = self.copies(args)?;
        let result = self.call(ob, name, args)?;
        self.copy(&result, 0)
    }

    fn copies(&mut self, list: Vec<Value>) -> Result<Vec<Value>, String> {
        list.iter().map(|v| self.copy(v, 0)).collect()
    }

    /// A value with arrays and mappings of its own, all the way down.
    fn copy(&mut self, v: &Value, depth: usize) -> R {
        if depth > 40 {
            return Err("that is nested too deep to hand over".into());
        }
        Ok(match v {
            Value::Array(list) => {
                let list = list.borrow().clone();
                let out = list.iter().map(|v| self.copy(v, depth + 1)).collect::<Result<Vec<_>, _>>()?;
                self.new_array(out)?
            }
            Value::Map(m) => {
                let entries: Vec<(Key, Value, Value)> = m.borrow().iter().map(|(k, (key, v))| (k.clone(), key.clone(), v.clone())).collect();
                self.charge(entries.len())?;
                self.check_memory()?;
                let mut out = Mapping::new();
                for (k, key, v) in entries {
                    let v = self.copy(&v, depth + 1)?;
                    out.insert(k, (key, v));
                }
                Value::mapping(out)
            }
            other => other.clone(),
        })
    }

    pub fn run_closure(&mut self, c: &Closure, mut args: Vec<Value>) -> R {
        if c.owner.dead.get() {
            return Ok(Value::Int(0));
        }
        // a function of someone else's code gets copies too, and gives one back (see call_from)
        let foreign = self.stack.last().is_some_and(|(o, _)| o.uid != c.owner.uid);
        if foreign {
            args = self.copies(args)?;
        }
        // Whoever made the closure still limits what it may do.
        let before = self.inherited.clone();
        if !c.auth.is_subset(&before) {
            self.inherited = Rc::new(before.union(&c.auth).cloned().collect());
        }
        let result = match &c.callee {
            Callee::Named(name, bound) => {
                let mut all = bound.clone();
                all.append(&mut args);
                let owner = c.owner.clone();
                match owner.program.funcs.get(name).cloned() {
                    Some(f) => self.invoke(owner, &f, name, all),
                    None => {
                        // (: capitalize :) refers to a built-in function
                        let mut frame = self.frame_for(&owner);
                        self.stack.push((owner, None));
                        let r = self.efun(name, all, &mut frame);
                        self.stack.pop();
                        r
                    }
                }
            }
            Callee::Lambda(f, captured, parents) => {
                self.invoke_with(c.owner.clone(), f, "closure", args, captured, parents.clone())
            }
        };
        self.inherited = before;
        if foreign { let value = result?; self.copy(&value, 0) } else { result }
    }

    fn invoke(&mut self, this: Ob, f: &Func, name: &str, args: Vec<Value>) -> R {
        self.invoke_with(this, f, name, args, &[], f.parents.clone())
    }

    fn invoke_with(
        &mut self,
        this: Ob,
        f: &Func,
        name: &str,
        args: Vec<Value>,
        captured: &[(String, Value)],
        parents: Rc<Vec<(String, Rc<Program>)>>,
    ) -> R {
        if self.stack.len() >= MAX_DEPTH {
            return Err("recursion too deep".into());
        }
        // A call within one object does not change previous_object().
        let previous = match self.stack.last() {
            Some((o, p)) if o.id == this.id => p.clone(),
            Some((o, _)) => Some(o.clone()),
            None => None,
        };
        let mut args = args.into_iter();
        let mut frame = Frame {
            this: this.clone(),
            previous: previous.clone(),
            parents,
            locals: captured.to_vec(),
            line: 0,
        };
        for (i, p) in f.params.iter().enumerate() {
            let value = match args.next() {
                Some(v) => v,
                None => match f.defaults.get(i).and_then(|d| d.as_ref()) {
                    Some(expr) => self.eval(expr, &mut frame)?,
                    None => Value::Int(0),
                },
            };
            frame.locals.push((p.clone(), value));
        }
        if let Some(name) = &f.rest {
            let extra: Vec<Value> = args.collect();
            let list = self.new_array(extra)?;
            frame.locals.push((name.clone(), list));
        }
        if this.uid != "root" && !self.met.contains(&this.uid) {
            self.met.push(this.uid.clone());
        }
        self.stack.push((this.clone(), previous));
        let outer = super::gc::RUNNING.replace(this.id);
        let mut result = Ok(Value::Int(0));
        for s in &f.body {
            match self.exec(s, &mut frame) {
                Ok(Flow::Return(v)) => {
                    result = Ok(v);
                    break;
                }
                Ok(_) => {}
                Err(e) => {
                    // Name the innermost function only, with the line, and the file when that is one it inherits.
                    result = Err(if e.contains(" in /") {
                        e
                    } else {
                        let own = this.name.split('#').next() == Some(&*f.file);
                        let file = if own { String::new() } else { format!("{}.c ", f.file) };
                        format!("{e} in {}->{name}() ({file}line {})", this.name, frame.line)
                    });
                    break;
                }
            }
        }
        self.stack.pop();
        super::gc::RUNNING.set(outer);
        result
    }

    /// eval, noting the line when it fails (the innermost statement knows best)
    #[inline]
    fn eval_at(&mut self, e: &Expr, f: &mut Frame, line: u32) -> R {
        let r = self.eval(e, f);
        if r.is_err() && f.line == 0 {
            f.line = line;
        }
        r
    }

    fn exec(&mut self, s: &Stmt, f: &mut Frame) -> Result<Flow, String> {
        self.charge(1)?;
        Ok(match s {
            Stmt::Expr(e, line) => {
                self.eval_at(e, f, *line)?;
                Flow::Normal
            }
            Stmt::Declare(vars, line) => {
                for (name, init) in vars {
                    let v = match init {
                        Some(e) => self.eval_at(e, f, *line)?,
                        None => Value::Int(0),
                    };
                    f.locals.push((name.clone(), v));
                }
                Flow::Normal
            }
            Stmt::Block(list) => {
                let mark = f.locals.len();
                let mut flow = Flow::Normal;
                for s in list {
                    flow = self.exec(s, f)?;
                    if !matches!(flow, Flow::Normal) {
                        break;
                    }
                }
                f.locals.truncate(mark);
                flow
            }
            Stmt::If(c, then, other, line) => {
                if self.eval_at(c, f, *line)?.truthy() {
                    self.exec(then, f)?
                } else if let Some(o) = other {
                    self.exec(o, f)?
                } else {
                    Flow::Normal
                }
            }
            Stmt::For(init, rest) => {
                let mark = f.locals.len();
                self.exec(init, f)?;
                let flow = self.exec(rest, f)?;
                f.locals.truncate(mark);
                flow
            }
            Stmt::DoWhile(body, cond, line) => loop {
                self.charge(1)?;
                let mark = f.locals.len();
                let flow = self.exec(body, f)?;
                f.locals.truncate(mark);
                match flow {
                    Flow::Break => break Flow::Normal,
                    Flow::Return(v) => break Flow::Return(v),
                    _ => {}
                }
                if !self.eval_at(cond, f, *line)?.truthy() {
                    break Flow::Normal;
                }
            },
            Stmt::Loop(cond, step, body, line) => loop {
                self.charge(1)?;
                if let Some(c) = cond {
                    if !self.eval_at(c, f, *line)?.truthy() {
                        break Flow::Normal;
                    }
                }
                let mark = f.locals.len();
                let flow = self.exec(body, f)?;
                f.locals.truncate(mark);
                match flow {
                    Flow::Break => break Flow::Normal,
                    Flow::Return(v) => break Flow::Return(v),
                    _ => {}
                }
                if let Some(e) = step {
                    self.eval_at(e, f, *line)?;
                }
            },
            Stmt::Foreach(vars, list, body, line) => {
                // A snapshot, so the loop body may change the original.
                let items: Vec<(Value, Value)> = match self.eval_at(list, f, *line)? {
                    // with two names: the place and the thing
                    Value::Array(a) if vars.len() > 1 => a.borrow().iter().enumerate().map(|(i, v)| (Value::Int(i as i64), v.clone())).collect(),
                    Value::Array(a) => a.borrow().iter().map(|v| (v.clone(), Value::Int(0))).collect(),
                    Value::Map(m) => m.borrow().values().cloned().collect(),
                    Value::Int(0) => vec![],
                    _ => {
                        f.line = *line;
                        return Err("foreach needs an array or mapping".into());
                    }
                };
                self.charge(items.len())?;
                let mut out = Flow::Normal;
                for (a, b) in items {
                    self.charge(1)?;
                    let mark = f.locals.len();
                    f.locals.push((vars[0].clone(), a.live()));
                    if let Some(second) = vars.get(1) {
                        f.locals.push((second.clone(), b.live()));
                    }
                    let flow = self.exec(body, f)?;
                    f.locals.truncate(mark);
                    match flow {
                        Flow::Break => break,
                        Flow::Return(v) => {
                            out = Flow::Return(v);
                            break;
                        }
                        _ => {}
                    }
                }
                out
            }
            Stmt::Return(e, line) => Flow::Return(match e {
                Some(e) => self.eval_at(e, f, *line)?,
                None => Value::Int(0),
            }),
            Stmt::Switch(value, labels, body, line) => {
                let v = self.eval_at(value, f, *line)?;
                let mut start = None;
                for (label, at) in labels {
                    let Some((from, to)) = label else { continue };
                    let from = self.eval(from, f)?;
                    let hit = match to {
                        Some(to) => {
                            let to = self.eval(to, f)?;
                            matches!((&v, from, to), (Value::Int(v), Value::Int(a), Value::Int(b)) if *v >= a && *v <= b)
                        }
                        None => v.same(&from),
                    };
                    if hit {
                        start = Some(*at);
                        break;
                    }
                }
                let start = start.or_else(|| labels.iter().find(|l| l.0.is_none()).map(|l| l.1));
                let mark = f.locals.len();
                let mut out = Flow::Normal;
                for s in body.iter().skip(start.unwrap_or(body.len())) {
                    match self.exec(s, f)? {
                        Flow::Normal => {}
                        Flow::Break => break,
                        other => {
                            out = other;
                            break;
                        }
                    }
                }
                f.locals.truncate(mark);
                out
            }
            Stmt::Break => Flow::Break,
            Stmt::Continue => Flow::Continue,
        })
    }

    fn assign(&mut self, target: &Expr, value: Value, f: &mut Frame) -> Result<(), String> {
        match target {
            Expr::Var(name) => {
                if let Some(slot) = f.locals.iter_mut().rev().find(|(n, _)| n == name) {
                    slot.1 = value;
                } else if let Some(slot) = f.this.vars.borrow_mut().get_mut(name) {
                    *slot = value;
                } else {
                    return Err(format!("unknown variable {name}"));
                }
                Ok(())
            }
            Expr::Index(base, index, from_end) => {
                let container = self.eval(base, f)?;
                let key = self.eval(index, f)?;
                match container {
                    Value::Map(m) => {
                        let k = key.key()?;
                        let mut m = m.borrow_mut();
                        if m.len() >= MAX_LEN && !m.contains_key(&k) && self.too_long(m.len() + 1) {
                            return Err("mapping too large".into());
                        }
                        self.check_memory()?;
                        m.insert(k, (key, value));
                    }
                    Value::Array(a) => {
                        let mut a = a.borrow_mut();
                        let i = position(&key, a.len(), *from_end)?;
                        *a.get_mut(i).ok_or("array index out of range")? = value;
                    }
                    _ => return Err("cannot assign into that".into()),
                }
                Ok(())
            }
            Expr::Member(base, field) => {
                let Value::Map(m) = self.eval(base, f)? else { return Err(format!("->{field} on something that is not a class")) };
                let key = Key::Str(field.as_str().into());
                let mut m = m.borrow_mut();
                let slot = m.get_mut(&key).ok_or_else(|| format!("no field {field}"))?;
                slot.1 = value;
                Ok(())
            }
            _ => Err("cannot assign to that".into()),
        }
    }

    fn closure(&mut self, f: &Frame, callee: Callee) -> Value {
        let auth = self.authority();
        Value::Closure(Rc::new(Closure { owner: f.this.clone(), callee, auth }))
    }

    /// Returns 0, or what was thrown. Running out of evaluation cost cannot be caught.
    fn catch(&mut self, f: &mut Frame, body: impl FnOnce(&mut Self, &mut Frame) -> Result<(), String>) -> R {
        let (locals, stack) = (f.locals.len(), self.stack.len());
        self.thrown = None;
        let result = body(self, f);
        f.line = 0;
        f.locals.truncate(locals);
        self.stack.truncate(stack);
        match result {
            Ok(()) => Ok(Value::Int(0)),
            Err(e) if self.cost > self.most(self.most_cost) || self.timed_out => Err(e),
            Err(e) if e.starts_with("memory limit") => Err(e),
            Err(e) => Ok(self.thrown.take().unwrap_or_else(|| Value::str(format!("*{e}")))),
        }
    }

    fn all(&mut self, list: &[Expr], f: &mut Frame) -> Result<Vec<Value>, String> {
        list.iter().map(|e| self.eval(e, f)).collect()
    }

    pub fn eval(&mut self, e: &Expr, f: &mut Frame) -> R {
        self.charge(1)?;
        Ok(match e {
            Expr::Int(n) => Value::Int(*n),
            Expr::Float(x) => Value::Float(*x),
            Expr::Catch(e) => self.catch(f, |d, f| d.eval(e, f).map(|_| ()))?,
            Expr::CatchBlock(body) => self.catch(f, |d, f| {
                for s in body {
                    if !matches!(d.exec(s, f)?, Flow::Normal) {
                        break;
                    }
                }
                Ok(())
            })?,
            Expr::Bind(name, args) => {
                let bound = self.all(args, f)?;
                self.closure(f, Callee::Named(name.clone(), bound))
            }
            Expr::Lambda(func) => {
                self.charge(f.locals.len())?;
                let callee = Callee::Lambda(func.clone(), f.locals.clone(), f.parents.clone());
                self.closure(f, callee)
            }
            Expr::Apply(target, args) => {
                let target = self.eval(target, f)?;
                let args = self.all(args, f)?;
                match target {
                    Value::Closure(c) => self.run_closure(&c, args)?,
                    _ => return Err("that is not a function".into()),
                }
            }
            Expr::New(name, inits) => {
                let fields = f.this.program.classes.get(name).cloned().ok_or_else(|| format!("unknown class {name}"))?;
                let mut m = Mapping::new();
                for field in fields.iter() {
                    m.insert(Key::Str(field.as_str().into()), (Value::str(field.as_str()), Value::Int(0)));
                }
                for (field, e) in inits {
                    let v = self.eval(e, f)?;
                    let slot = m.get_mut(&Key::Str(field.as_str().into())).ok_or_else(|| format!("no field {field}"))?;
                    slot.1 = v;
                }
                Value::mapping(m)
            }
            Expr::Member(base, field) => match self.eval(base, f)? {
                Value::Map(m) => {
                    let found = m.borrow().get(&Key::Str(field.as_str().into())).map(|p| p.1.clone());
                    found.ok_or_else(|| format!("no field {field}"))?.live()
                }
                _ => return Err(format!("->{field} on something that is not a class")),
            },
            Expr::Str(s) => Value::Str(s.clone()),
            Expr::Var(n) => {
                let local = f.locals.iter().rev().find(|(x, _)| x == n).map(|(_, v)| v.clone());
                let v = local.or_else(|| f.this.vars.borrow().get(n).cloned());
                v.ok_or_else(|| format!("unknown variable {n}"))?.live()
            }
            Expr::Array(items) => {
                let v = self.all(items, f)?;
                self.new_array(v)?
            }
            Expr::Map(pairs) => {
                self.check_memory()?;
                let mut m = Mapping::new();
                for (k, v) in pairs {
                    let k = self.eval(k, f)?;
                    let v = self.eval(v, f)?;
                    m.insert(k.key()?, (k, v));
                }
                Value::mapping(m)
            }
            Expr::Comma(all) => {
                let mut last = Value::Int(0);
                for e in all {
                    last = self.eval(e, f)?;
                }
                last
            }
            Expr::Unary(op, a) => match (*op, self.eval(a, f)?) {
                ("!", v) => Value::Int(!v.truthy() as i64),
                ("-", Value::Int(n)) => Value::Int(n.wrapping_neg()),
                ("-", Value::Float(x)) => Value::Float(-x),
                ("~", Value::Int(n)) => Value::Int(!n),
                _ => return Err("bad operand".into()),
            },
            Expr::Binary("&&", a, b) => {
                let a = self.eval(a, f)?;
                if a.truthy() { self.eval(b, f)? } else { Value::Int(0) }
            }
            Expr::Binary("||", a, b) => {
                let a = self.eval(a, f)?;
                if a.truthy() { a } else { self.eval(b, f)? }
            }
            Expr::Binary(op, a, b) => {
                let a = self.eval(a, f)?;
                let b = self.eval(b, f)?;
                self.binary(op, a, b)?
            }
            Expr::Cond(c, a, b) => {
                if self.eval(c, f)?.truthy() { self.eval(a, f)? } else { self.eval(b, f)? }
            }
            Expr::Index(base, index, from_end) => {
                let base = self.eval(base, f)?;
                let key = self.eval(index, f)?;
                match base {
                    Value::Map(m) => m.borrow().get(&key.key()?).map_or(Value::Int(0), |p| p.1.clone()).live(),
                    Value::Array(a) => {
                        let a = a.borrow();
                        let i = position(&key, a.len(), *from_end)?;
                        a.get(i).cloned().ok_or("array index out of range")?.live()
                    }
                    Value::Str(s) => {
                        let i = position(&key, s.chars().count(), *from_end)?;
                        Value::Int(s.chars().nth(i).ok_or("string index out of range")? as i64)
                    }
                    _ => return Err("cannot index that".into()),
                }
            }
            Expr::Slice(base, from, to) => {
                let base = self.eval(base, f)?;
                // plain letters and arrays are cut at once; other text has to be read from the beginning
                let (len, plain) = match &base {
                    Value::Array(a) => (a.borrow().len(), true),
                    Value::Str(s) if s.is_ascii() => (s.len(), true),
                    Value::Str(s) => (s.chars().count(), false),
                    _ => return Err("cannot slice that".into()),
                };
                let bound = |v: Value, from_end: bool| match v {
                    Value::Int(n) => Ok(if from_end { (len as i64).saturating_sub(n) } else { n }),
                    _ => Err("range bounds must be numbers".to_string()),
                };
                let a = self.eval(&from.0, f)?;
                let start = bound(a, from.1)?.clamp(0, len as i64) as usize;
                let end = match to {
                    Some(t) => {
                        let v = self.eval(&t.0, f)?;
                        bound(v, t.1)?.saturating_add(1).clamp(0, len as i64) as usize
                    }
                    None => len,
                };
                let count = end.saturating_sub(start);
                self.charge(if plain { count + len / 64 } else { len })?;
                match base {
                    Value::Str(s) if plain => Value::str(&s[start..start + count]),
                    Value::Array(a) => Value::array(a.borrow().iter().skip(start).take(count).cloned().collect()),
                    Value::Str(s) => Value::str(s.chars().skip(start).take(count).collect::<String>()),
                    _ => unreachable!(),
                }
            }
            Expr::Assign(target, op, value, keep_old) => {
                let mut v = self.eval(value, f)?;
                let mut old = Value::Int(0);
                if let Some(op) = op {
                    old = self.eval(target, f)?;
                    v = self.binary(op, old.clone(), v)?;
                }
                self.assign(target, v.clone(), f)?;
                if *keep_old { old } else { v }
            }
            Expr::Call(name, args) => {
                let args = self.all(args, f)?;
                match f.this.program.funcs.get(name).cloned() {
                    Some(func) => self.invoke(f.this.clone(), &func, name, args)?,
                    None => self.efun(name, args, f)?,
                }
            }
            Expr::Parent(label, name, args) => {
                let args = self.all(args, f)?;
                // Without a label, the last inherited file that has the function wins.
                let func = f.parents.iter().rev()
                    .filter(|(l, _)| label.as_ref().is_none_or(|want| want == l))
                    .find_map(|(_, p)| p.funcs.get(name).cloned());
                // "::create();" may stand in any file: what it inherits need not have one
                if func.is_none() && &**name == "create" && !f.parents.is_empty() {
                    return Ok(Value::Int(0));
                }
                let func = func.ok_or_else(|| format!("no inherited function {name}"))?;
                self.invoke(f.this.clone(), &func, name, args)?
            }
            Expr::CallOther(target, name, args) => {
                let target = self.eval(target, f)?;
                let args = self.all(args, f)?;
                match target {
                    Value::Object(o) => self.call_from(&f.this, &o, name, args)?,
                    Value::Str(path) => {
                        let o = self.load_object(&path)?;
                        self.call_from(&f.this, &o, name, args)?
                    }
                    // a call on every object of an array gives an array of the answers
                    Value::Array(list) => {
                        let list = list.borrow().clone();
                        let mut out = vec![];
                        for v in list {
                            self.charge(1)?;
                            let o = match v {
                                Value::Object(o) if !o.dead.get() => Some(o),
                                Value::Str(path) => Some(self.load_object(&path)?),
                                _ => None,
                            };
                            out.push(match o {
                                Some(o) => self.call_from(&f.this, &o, name, args.clone())?,
                                None => Value::Int(0),
                            });
                        }
                        self.new_array(out)?
                    }
                    Value::Int(0) => Value::Int(0),
                    _ => return Err(format!("->{name}() on something that is not an object")),
                }
            }
            Expr::Sscanf(input, format, targets) => {
                let (Value::Str(input), Value::Str(format)) = (self.eval(input, f)?, self.eval(format, f)?) else {
                    return Ok(Value::Int(0));
                };
                self.charge(input.len() / 8)?;
                let found = scan(&input, &format);
                let n = found.len();
                for (target, v) in targets.iter().zip(found) {
                    self.assign(target, v, f)?;
                }
                Value::Int(n as i64)
            }
        })
    }

    /// Has this run worked for longer than it may? Waiting for Redis or the disk is not work: something of the game's own that is cut off
    /// halfway for it (a sale, a trade) would leave a thing in two places. A wizard's code has no such grace.
    fn over_time(&self) -> bool {
        let most = self.most(self.time_limit as u64) as u128;
        let took = self.began.elapsed().as_millis();
        took > most && (took - self.waited().as_millis().min(most * 10) > most || !self.authority().is_empty())
    }

    /// How long this run has waited for Redis and the disk.
    pub(crate) fn waited(&self) -> std::time::Duration {
        self.waited_disk + self.kv.as_ref().map_or(std::time::Duration::ZERO, |k| k.waited)
    }

    /// A limit of one run. Starting up and saving go over every record there is: they may take twenty times as much.
    fn most(&self, usual: u64) -> u64 {
        if self.exempt { usual * 20 } else { usual }
    }

    /// Is this too many for one array or mapping? A wizard's code gets by with less than the game's own.
    fn too_long(&self, len: usize) -> bool {
        len > MAX_LEN && (len > super::value::MAX_LEN_GAME || !self.authority().is_empty())
    }

    pub fn new_array(&mut self, v: Vec<Value>) -> R {
        self.charge(v.len())?;
        self.check_memory()?;
        if self.too_long(v.len()) { Err("array too large".into()) } else { Ok(Value::array(v)) }
    }

    pub fn new_string(&mut self, s: String) -> R {
        self.charge(s.len() / 16)?;
        self.check_memory()?;
        if s.len() > MAX_STR { Err("string too long".into()) } else { Ok(Value::str(s)) }
    }

    fn binary(&mut self, op: &str, a: Value, b: Value) -> R {
        use Value::{Array, Int, Map, Str};
        let flag = |b: bool| Int(b as i64);
        Ok(match (op, a, b) {
            ("==", a, b) => flag(a.same(&b)),
            ("!=", a, b) => flag(!a.same(&b)),
            ("+", Str(a), b) => {
                let s = format!("{a}{}", b.text());
                self.new_string(s)?
            }
            ("+", a, Str(b)) => {
                let s = format!("{}{b}", a.text());
                self.new_string(s)?
            }
            (op @ ("+" | "-" | "&" | "|"), Array(a), Array(b)) => {
                let (a, b) = (a.borrow().clone(), b.borrow().clone());
                self.charge(a.len() + b.len() + if op == "+" { 0 } else { a.len() * b.len() / 8 })?;
                let has = |list: &[Value], v: &Value| list.iter().any(|x| x.same(v));
                let out = match op {
                    "+" => a.into_iter().chain(b).collect(),
                    "-" => a.into_iter().filter(|x| !has(&b, x)).collect(),
                    "&" => a.into_iter().filter(|x| has(&b, x)).collect(),
                    _ => {
                        let extra: Vec<Value> = b.into_iter().filter(|x| !has(&a, x)).collect();
                        a.into_iter().chain(extra).collect()
                    }
                };
                self.new_array(out)?
            }
            (op @ ("+" | "-"), Map(a), Map(b)) => {
                let mut out = a.borrow().clone();
                let b = b.borrow().clone();
                self.charge(out.len() + b.len())?;
                if op == "+" {
                    out.extend(b);
                } else {
                    out.retain(|k, _| !b.contains_key(k));
                }
                if self.too_long(out.len()) {
                    return Err("mapping too large".into());
                }
                Value::mapping(out)
            }
            (op, Value::Float(a), Value::Float(b)) => float_op(op, a, b)?,
            (op, Value::Float(a), Int(b)) => float_op(op, a, b as f64)?,
            (op, Int(a), Value::Float(b)) => float_op(op, a as f64, b)?,
            ("<", Str(a), Str(b)) => flag(a < b),
            (">", Str(a), Str(b)) => flag(a > b),
            ("<", Int(a), Int(b)) => flag(a < b),
            (">", Int(a), Int(b)) => flag(a > b),
            ("<=", Int(a), Int(b)) => flag(a <= b),
            (">=", Int(a), Int(b)) => flag(a >= b),
            ("+", Int(a), Int(b)) => Int(a.wrapping_add(b)),
            ("-", Int(a), Int(b)) => Int(a.wrapping_sub(b)),
            ("*", Int(a), Int(b)) => Int(a.wrapping_mul(b)),
            ("/", Int(a), Int(b)) => Int(a.checked_div(b).ok_or("division by zero")?),
            ("%", Int(a), Int(b)) => Int(a.checked_rem(b).ok_or("division by zero")?),
            ("&", Int(a), Int(b)) => Int(a & b),
            ("<<", Int(a), Int(b)) => Int(a.wrapping_shl(b as u32)),
            (">>", Int(a), Int(b)) => Int(a.wrapping_shr(b as u32)),
            ("|", Int(a), Int(b)) => Int(a | b),
            ("^", Int(a), Int(b)) => Int(a ^ b),
            (op, a, b) => return Err(format!("cannot do {} {op} {}", a.text(), b.text())),
        })
    }
}

fn float_op(op: &str, a: f64, b: f64) -> R {
    let flag = |b: bool| Ok(Value::Int(b as i64));
    let x = match op {
        "<" => return flag(a < b),
        ">" => return flag(a > b),
        "<=" => return flag(a <= b),
        ">=" => return flag(a >= b),
        "+" => a + b,
        "-" => a - b,
        "*" => a * b,
        "/" => a / b,
        _ => return Err(format!("cannot use {op} on floats")),
    };
    if x.is_finite() { Ok(Value::Float(x)) } else { Err("division by zero or number too big".into()) }
}

fn position(key: &Value, len: usize, from_end: bool) -> Result<usize, String> {
    let Value::Int(i) = key else { return Err("index must be a number".into()) };
    let i = if from_end { (len as i64).saturating_sub(*i) } else { *i };
    usize::try_from(i).map_err(|_| "index out of range".into())
}

/// sscanf with %s, %d and %*s / %*d. Stops at the first mismatch.
fn scan(mut input: &str, format: &str) -> Vec<Value> {
    let mut out = vec![];
    let mut rest = format;
    while !rest.is_empty() {
        let Some(at) = rest.find('%') else {
            break;
        };
        let Some(after) = input.strip_prefix(&rest[..at]) else { break };
        input = after;
        rest = &rest[at + 1..];
        let skip = rest.starts_with('*');
        if skip {
            rest = &rest[1..];
        }
        let Some(kind) = rest.chars().next() else { break };
        rest = &rest[kind.len_utf8()..];
        let literal = &rest[..rest.find('%').unwrap_or(rest.len())];
        let value = match kind {
            'd' => {
                let n = input.char_indices()
                    .take_while(|(i, c)| c.is_ascii_digit() || (*i == 0 && *c == '-'))
                    .count();
                let Ok(v) = input[..n].parse() else { break };
                input = &input[n..];
                Value::Int(v)
            }
            's' => {
                let end = if literal.is_empty() {
                    if rest.is_empty() { input.len() } else { break }
                } else {
                    let Some(end) = input.find(literal) else { break };
                    end
                };
                let v = Value::str(&input[..end]);
                input = &input[end..];
                v
            }
            _ => break,
        };
        if !skip {
            out.push(value);
        }
    }
    out
}
