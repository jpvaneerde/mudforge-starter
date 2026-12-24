//! Leak detection. Reference counting cannot free data that points back to itself, so every
//! array and mapping is tracked, and those nothing can reach any more are emptied.
use super::value::*;
use super::Driver;
use std::cell::{Cell, RefCell};
use std::collections::{BTreeMap, BTreeSet, HashSet};
use std::rc::{Rc, Weak};

enum Tracked {
    Array(Weak<List>),
    Map(Weak<Map>),
}

impl Tracked {
    fn alive(&self) -> bool {
        match self {
            Tracked::Array(w) => w.strong_count() > 0,
            Tracked::Map(w) => w.strong_count() > 0,
        }
    }
}

thread_local! {
    static HEAP: RefCell<Vec<(Tracked, u64)>> = const { RefCell::new(Vec::new()) };
    static LIMIT: Cell<usize> = const { Cell::new(10_000) };
    /// id of the object whose code is running, to say where a leak came from
    pub static RUNNING: Cell<u64> = const { Cell::new(0) };
}

fn track(t: Tracked) {
    HEAP.with(|h| {
        let mut heap = h.borrow_mut();
        heap.push((t, RUNNING.get()));
        if heap.len() > LIMIT.get() {
            heap.retain(|(t, _)| t.alive());
            LIMIT.set((heap.len() * 2).max(10_000));
        }
    });
}

pub fn track_array(a: &Rc<List>) {
    track(Tracked::Array(Rc::downgrade(a)));
}

pub fn track_map(m: &Rc<Map>) {
    track(Tracked::Map(Rc::downgrade(m)));
}

fn address(v: &Value) -> Option<usize> {
    match v {
        Value::Array(a) => Some(Rc::as_ptr(a) as *const u8 as usize),
        Value::Map(m) => Some(Rc::as_ptr(m) as *const u8 as usize),
        _ => None,
    }
}

impl Driver {
    /// Run only between executions, when no values live on the interpreter's stack.
    pub fn collect(&mut self) -> usize {
        // Everything reachable from an object's variables or a pending call_out is in use.
        let mut work: Vec<Value> = vec![];
        for ob in self.objects.values() {
            work.extend(ob.vars.borrow().values().cloned());
        }
        for c in &self.callouts {
            work.extend(c.args.iter().cloned());
            if let super::efun::Callback::Closure(f) = &c.func {
                work.push(Value::Closure(f.clone()));
            }
        }
        self.thrown = None;
        // what was measured before this is old
        self.held.borrow_mut().values_mut().for_each(|h| h.1 = 0);
        let mut seen: HashSet<usize> = HashSet::new();
        let mut closures: HashSet<usize> = HashSet::new();
        while let Some(v) = work.pop() {
            if let Some(at) = address(&v) {
                if !seen.insert(at) {
                    continue;
                }
            }
            match &v {
                Value::Array(a) => work.extend(a.borrow().iter().cloned()),
                Value::Map(m) => {
                    for (k, val) in m.borrow().values() {
                        work.push(k.clone());
                        work.push(val.clone());
                    }
                }
                Value::Closure(c) if closures.insert(Rc::as_ptr(c) as usize) => match &c.callee {
                    Callee::Named(_, bound) => work.extend(bound.iter().cloned()),
                    Callee::Lambda(_, captured, _) => work.extend(captured.iter().map(|p| p.1.clone())),
                },
                _ => {}
            }
        }
        // Whatever is still alive but was not reached is a leak.
        let mut leaked: Vec<Value> = vec![];
        let mut sources: BTreeMap<u64, usize> = BTreeMap::new();
        HEAP.with(|h| {
            h.borrow_mut().retain(|(t, by)| {
                let found = match t {
                    Tracked::Array(w) => w.upgrade().map(Value::Array),
                    Tracked::Map(w) => w.upgrade().map(Value::Map),
                };
                let Some(v) = found else { return false };
                if address(&v).is_some_and(|at| seen.contains(&at)) {
                    return true;
                }
                *sources.entry(*by).or_default() += 1;
                leaked.push(v);
                false
            });
        });
        for v in &leaked {
            match v {
                Value::Array(a) => drop(std::mem::take(&mut *a.borrow_mut())),
                Value::Map(m) => drop(std::mem::take(&mut *m.borrow_mut())),
                _ => {}
            }
        }
        let count = leaked.len();
        if count > 0 {
            let from: Vec<String> = sources.iter()
                .map(|(id, n)| format!("{n} from {}", self.objects.get(id).map_or("a destructed object", |o| &o.name)))
                .collect();
            eprintln!("memory leak: freed {count} unreachable arrays/mappings ({})", from.join(", "));
            self.leaks_freed += count;
        }
        count
    }

    /// For the admin's "memory" command.
    pub fn memory_report(&mut self) -> String {
        let mut kinds: BTreeMap<&str, usize> = BTreeMap::new();
        let mut orphans: BTreeMap<&str, usize> = BTreeMap::new();
        let waiting: HashSet<u64> = self.callouts.iter().map(|c| c.ob.id).collect();
        for ob in self.objects.values() {
            let Some((blueprint, _)) = ob.name.split_once('#') else { continue };
            *kinds.entry(blueprint).or_default() += 1;
            // a clone that is nowhere and does nothing has probably been forgotten
            let lost = ob.env.borrow().is_none() && ob.inv.borrow().is_empty() && ob.conn.get().is_none()
                && !ob.heart.get() && !waiting.contains(&ob.id);
            if lost {
                *orphans.entry(blueprint).or_default() += 1;
            }
        }
        let list = |m: &BTreeMap<&str, usize>| {
            let mut all: Vec<_> = m.iter().collect();
            all.sort_by(|a, b| b.1.cmp(a.1));
            all.iter().take(8).map(|(k, n)| format!("  {n:>5}  {k}\n")).collect::<String>()
        };
        let mb = |bytes: usize| bytes as f64 / 1_048_576.0;
        format!(
            "Memory: {:.1} MB of {:.0} MB. Objects: {}. Leaked data freed since start: {}.\nClones:\n{}Possibly forgotten clones (nowhere, not active):\n{}",
            mb(crate::memory::used()), mb(self.memory_limit), self.objects.len(), self.leaks_freed,
            list(&kinds), if orphans.is_empty() { "  none\n".into() } else { list(&orphans) },
        ) + &self.report_of_wizards()
    }

    /// Refuses further allocation by scripts once the cap is reached; and by a wizard's code once it holds its share.
    pub fn check_memory(&self) -> Result<(), String> {
        if self.exempt {
            return Ok(());
        }
        let used = crate::memory::used();
        if used > self.memory_limit {
            return Err("memory limit reached".into());
        }
        if self.met.is_empty() && self.inherited.is_empty() {
            return Ok(());
        }
        // what this run has taken so far, on top of what was held before it
        let now = used.saturating_sub(self.used_before);
        // The admin's own commands (a look, an update to put it right) do not suffer from what is held already. Those of others may go a
        // little over it, so that nobody is stuck in the room of a wizard whose code is full; its timers may not.
        let command = self.player.is_some() && self.inherited.is_empty();
        let by_admin = command && self.player.as_ref().is_some_and(|p| self.living_names.get(&self.admin).is_some_and(|a| a.id == p.id));
        let over = |held: usize, most: usize| {
            if by_admin { now > most } else if command && now < 256 * 1024 { held > most / 4 * 5 } else { held + now > most }
        };
        let held = |who: &str| self.held.borrow().get(who).map_or(0, |h| h.0);
        for who in self.inherited.iter().chain(&self.met) {
            // (the game's own code goes on, also where it meets that wizard's things)
            if over(held(who), self.wizard_memory) && self.authority().contains(who) {
                self.measure_now_and_then(who, now);
                if over(held(who), self.wizard_memory) {
                    return Err(format!("the code of {who} holds all the memory it may have ({} MB)", self.wizard_memory >> 20));
                }
            }
        }
        // all of them together leave half to the game
        if over(self.held_by_all.get(), self.memory_limit / 2) && !self.authority().is_empty() {
            let all: Vec<String> = self.held.borrow().keys().cloned().collect();
            for who in &all {
                self.measure_now_and_then(who, if self.met.contains(who) || self.inherited.contains(who) { now } else { 0 });
            }
            if over(self.held_by_all.get(), self.memory_limit / 2) {
                return Err("the code of the wizards together holds all the memory it may have".into());
            }
        }
        Ok(())
    }

    /// Books what a run has taken, or given back, on the wizards whose code was in it. That is a guess: measuring puts it right.
    pub fn book_memory(&self, who: &BTreeSet<String>) {
        let used = crate::memory::used();
        let mut held = self.held.borrow_mut();
        for name in who {
            let h = held.entry(name.clone()).or_default();
            h.0 = (h.0 + used).saturating_sub(self.used_before);
        }
        self.held_by_all.set(held.values().map(|h| h.0).sum());
    }

    fn measure_now_and_then(&self, who: &str, now: usize) {
        let at = self.held.borrow().get(who).map_or(0, |h| h.1);
        if at != 0 && self.now < at + 5000 {
            return;
        }
        // what this run took is counted beside it
        let found = self.held_by(who).saturating_sub(now);
        let mut held = self.held.borrow_mut();
        // much is missing: thrown away, and still taking room (things that hold each other), so a collection comes right after this run
        if found + self.wizard_memory / 4 < held.get(who).map_or(0, |h| h.0) {
            self.collect_soon.set(true);
        }
        held.insert(who.to_string(), (found, self.now.max(1)));
        self.held_by_all.set(held.values().map(|h| h.0).sum());
    }

    /// How many bytes the things of a wizard hold: his objects and what he made, their programs and variables, and what waits in timers.
    fn held_by(&self, who: &str) -> usize {
        const EACH: usize = std::mem::size_of::<Value>();
        let (mut sum, mut work, mut seen) = (0, Vec::<Value>::new(), HashSet::<usize>::new());
        for ob in self.objects.values() {
            if ob.uid != who && *ob.maker.borrow() != who {
                continue;
            }
            sum += 1000;
            if ob.uid == who && seen.insert(Rc::as_ptr(&ob.program) as usize) {
                sum += ob.program.bytes.get();
            }
            if let Ok(vars) = ob.vars.try_borrow() {
                work.extend(vars.values().cloned());
            }
        }
        for c in self.callouts.iter().filter(|c| c.auth.contains(who) || c.ob.uid == who) {
            sum += 200;
            work.extend(c.args.iter().cloned());
            if let super::efun::Callback::Closure(f) = &c.func {
                work.push(Value::Closure(f.clone()));
            }
        }
        while let Some(v) = work.pop() {
            let at = match &v {
                Value::Str(s) => s.as_ptr() as usize,
                Value::Closure(c) => Rc::as_ptr(c) as usize,
                v => match address(v) {
                    Some(at) => at,
                    None => continue,
                },
            };
            if !seen.insert(at) {
                continue;
            }
            // (what is being changed at this moment cannot be looked into)
            match &v {
                Value::Str(s) => sum += s.len() + 16,
                Value::Array(a) => if let Ok(a) = a.try_borrow() {
                    sum += 90 + a.capacity() * EACH;
                    work.extend(a.iter().cloned());
                },
                Value::Map(m) => if let Ok(m) = m.try_borrow() {
                    // (a tree of blocks with room for eleven, about seven of them used)
                    sum += 90 + m.len().div_ceil(7) * 11 * (std::mem::size_of::<Key>() + 2 * EACH);
                    for (k, val) in m.values() {
                        work.push(k.clone());
                        work.push(val.clone());
                    }
                },
                Value::Closure(c) => {
                    sum += 150;
                    match &c.callee {
                        Callee::Named(_, bound) => work.extend(bound.iter().cloned()),
                        Callee::Lambda(_, captured, _) => {
                            sum += captured.len() * 2 * EACH;
                            work.extend(captured.iter().map(|p| p.1.clone()));
                        }
                    }
                }
                _ => {}
            }
        }
        sum
    }

    /// The part of the "memory" command about wizards.
    fn report_of_wizards(&self) -> String {
        let mut names: BTreeSet<String> = BTreeSet::new();
        for ob in self.objects.values() {
            names.insert(ob.uid.clone());
            names.insert(ob.maker.borrow().clone());
        }
        names.extend(self.callouts.iter().flat_map(|c| c.auth.iter().cloned()));
        names.remove("root");
        let mut all: Vec<(usize, String)> = names.into_iter().map(|n| (self.held_by(&n), n)).collect();
        all.sort_by(|a, b| b.cmp(a));
        let lines: String = all.iter().take(8).map(|(n, who)| format!("  {:>7.1} MB  {who}\n", *n as f64 / 1_048_576.0)).collect();
        format!("Held by the code of wizards (each may have {} MB):\n{}", self.wizard_memory >> 20, if lines.is_empty() { "  none\n".into() } else { lines })
    }
}
