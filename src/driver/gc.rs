//! Leak detection. Reference counting cannot free data that points back to itself, so every
//! array and mapping is tracked, and those nothing can reach any more are emptied.
use super::value::*;
use super::Driver;
use std::cell::{Cell, RefCell};
use std::collections::{BTreeMap, HashSet};
use std::rc::{Rc, Weak};

enum Tracked {
    Array(Weak<RefCell<Vec<Value>>>),
    Map(Weak<RefCell<Mapping>>),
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

pub fn track_array(a: &Rc<RefCell<Vec<Value>>>) {
    track(Tracked::Array(Rc::downgrade(a)));
}

pub fn track_map(m: &Rc<RefCell<Mapping>>) {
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
        )
    }

    /// Refuses further allocation by scripts once the cap is reached.
    pub fn check_memory(&self) -> Result<(), String> {
        if !self.exempt && crate::memory::used() > self.memory_limit {
            return Err("memory limit reached".into());
        }
        Ok(())
    }
}
