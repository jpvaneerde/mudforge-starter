//! Runtime values and objects. Arrays and mappings are shared by reference, as in LPC.
use super::compile::{Func, Program};
use serde_json::{json, Value as Json};
use std::cell::{Cell, RefCell};
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::rc::Rc;

pub const MAX_LEN: usize = 10_000;
/// The game's own code may keep more: a record of every character there ever was.
pub const MAX_LEN_GAME: usize = 200_000;
pub const MAX_STR: usize = 64 * 1024;

pub type Ob = Rc<Object>;
/// The wizard uids whose code led to something; permissions follow it into delayed calls.
pub type Auth = Rc<BTreeSet<String>>;
pub type Mapping = BTreeMap<Key, (Value, Value)>;

#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord)]
pub enum Key {
    Int(i64),
    Str(Rc<str>),
    Obj(u64),
}

#[derive(Debug, Clone)]
pub enum Value {
    Int(i64),
    Str(Rc<str>),
    Array(Rc<List>),
    Map(Rc<Map>),
    Object(Ob),
    Float(f64),
    Closure(Rc<Closure>),
}

/// What an array and a mapping hold. They clean up after themselves one thing at a time: a list in a list in a list, a million deep,
/// would otherwise need a stack a million deep to let go of.
#[derive(Debug)]
pub struct List(RefCell<Vec<Value>>);
#[derive(Debug)]
pub struct Map(RefCell<Mapping>);

impl std::ops::Deref for List {
    type Target = RefCell<Vec<Value>>;
    fn deref(&self) -> &Self::Target { &self.0 }
}
impl std::ops::Deref for Map {
    type Target = RefCell<Mapping>;
    fn deref(&self) -> &Self::Target { &self.0 }
}

thread_local! {
    /// what still has to be let go of, and whether someone is at it
    static GRAVE: RefCell<Vec<Value>> = const { RefCell::new(Vec::new()) };
    static DIGGING: Cell<bool> = const { Cell::new(false) };
}

fn bury(values: impl Iterator<Item = Value>) {
    for v in values {
        if matches!(v, Value::Array(_) | Value::Map(_) | Value::Closure(_)) {
            // (at the very end of the thread there is no grave any more: then it goes the usual way)
            let mut left = Some(v);
            GRAVE.try_with(|g| g.borrow_mut().extend(left.take())).ok();
        }
    }
    if DIGGING.try_with(|d| d.replace(true)).unwrap_or(true) {
        return;
    }
    // what is dropped here puts its own contents in the grave, and does not go deeper
    while let Some(v) = GRAVE.with(|g| g.borrow_mut().pop()) {
        drop(v);
    }
    // a large one is not kept for the next time
    GRAVE.with(|g| g.borrow_mut().shrink_to(1024));
    DIGGING.set(false);
}

impl Drop for List {
    fn drop(&mut self) { bury(std::mem::take(self.0.get_mut()).into_iter()); }
}
impl Drop for Map {
    fn drop(&mut self) { bury(std::mem::take(self.0.get_mut()).into_values().flat_map(|(k, v)| [k, v])); }
}
impl Drop for Closure {
    fn drop(&mut self) {
        match &mut self.callee {
            Callee::Named(_, bound) => bury(std::mem::take(bound).into_iter()),
            Callee::Lambda(_, captured, _) => bury(std::mem::take(captured).into_iter().map(|(_, v)| v)),
        }
    }
}

#[derive(Debug)]
pub enum Callee {
    Named(String, Vec<Value>),
    /// code, captured local variables, parents for ::calls
    Lambda(Rc<Func>, Vec<(String, Value)>, Rc<Vec<(String, Rc<Program>)>>),
}

#[derive(Debug)]
pub struct Closure {
    pub owner: Ob,
    pub callee: Callee,
    pub auth: Auth,
}

#[derive(Debug)]
pub struct Action {
    pub auth: Auth,
    pub verb: String,
    pub func: String,
    pub owner: Ob,
}

#[derive(Debug)]
pub struct Object {
    pub id: u64,
    /// "/obj/goblin" for a blueprint, "/obj/goblin#7" for a clone
    pub name: String,
    pub uid: String,
    /// the wizard whose code made it, or "root"; counts against that wizard's quota, and the game
    /// won't buy it, trade it or pay for killing it
    pub maker: RefCell<String>,
    /// the wizard whose code was the first to need this place or service of the game; empty for the game itself
    pub brought_by: String,
    pub program: Rc<Program>,
    pub vars: RefCell<HashMap<String, Value>>,
    pub env: RefCell<Option<Ob>>,
    pub inv: RefCell<Vec<Ob>>,
    pub actions: RefCell<Vec<Rc<Action>>>,
    pub living: Cell<bool>,
    pub heart: Cell<bool>,
    pub dead: Cell<bool>,
    /// objects overriding this one's functions, newest last
    pub shadows: RefCell<Vec<Ob>>,
    pub shadowing: RefCell<Option<Ob>>,
    pub last_used: Cell<u64>,
    pub conn: Cell<Option<u64>>,
}

impl Value {
    pub fn str(s: impl Into<Rc<str>>) -> Value {
        Value::Str(s.into())
    }
    pub fn array(v: Vec<Value>) -> Value {
        let a = Rc::new(List(RefCell::new(v)));
        super::gc::track_array(&a);
        Value::Array(a)
    }
    pub fn mapping(m: Mapping) -> Value {
        let m = Rc::new(Map(RefCell::new(m)));
        super::gc::track_map(&m);
        Value::Map(m)
    }
    /// A destructed object counts as 0, as in LPC.
    pub fn live(self) -> Value {
        match self {
            Value::Object(o) if o.dead.get() => Value::Int(0),
            v => v,
        }
    }
    pub fn truthy(&self) -> bool {
        match self {
            Value::Int(n) => *n != 0,
            Value::Object(o) => !o.dead.get(),
            Value::Float(x) => *x != 0.0,
            _ => true,
        }
    }
    pub fn same(&self, other: &Value) -> bool {
        match (self, other) {
            (Value::Int(a), Value::Int(b)) => a == b,
            (Value::Float(a), Value::Float(b)) => a == b,
            (Value::Int(a), Value::Float(b)) | (Value::Float(b), Value::Int(a)) => *a as f64 == *b,
            (Value::Closure(a), Value::Closure(b)) => Rc::ptr_eq(a, b),
            (Value::Str(a), Value::Str(b)) => a == b,
            (Value::Array(a), Value::Array(b)) => Rc::ptr_eq(a, b),
            (Value::Map(a), Value::Map(b)) => Rc::ptr_eq(a, b),
            (Value::Object(a), Value::Object(b)) => a.id == b.id,
            (Value::Object(a), Value::Int(0)) | (Value::Int(0), Value::Object(a)) => a.dead.get(),
            _ => false,
        }
    }
    pub fn key(&self) -> Result<Key, String> {
        match self {
            Value::Int(n) => Ok(Key::Int(*n)),
            Value::Str(s) => Ok(Key::Str(s.clone())),
            Value::Object(o) => Ok(Key::Obj(o.id)),
            _ => Err("mapping keys must be numbers, strings or objects".into()),
        }
    }
    pub fn text(&self) -> String {
        let mut out = String::new();
        self.print(&mut out, 0);
        out
    }
    fn print(&self, out: &mut String, depth: u32) {
        if depth > 8 || out.len() > MAX_STR {
            out.push_str("...");
            return;
        }
        match self {
            Value::Int(n) => *out += &n.to_string(),
            Value::Float(x) => *out += &format!("{x:?}"),
            Value::Closure(_) => *out += "(: closure :)",
            Value::Str(s) => *out += s,
            Value::Object(o) => *out += if o.dead.get() { "0" } else { &o.name },
            Value::Array(a) => {
                *out += "({ ";
                for v in a.borrow().iter().take(100) {
                    v.print(out, depth + 1);
                    *out += ", ";
                }
                *out += "})";
            }
            Value::Map(m) => {
                *out += "([ ";
                for (k, v) in m.borrow().values().take(100) {
                    k.print(out, depth + 1);
                    *out += ": ";
                    v.print(out, depth + 1);
                    *out += ", ";
                }
                *out += "])";
            }
        }
    }
    /// For save_object. Object references cannot be saved and become 0. `left` is how much memory (about, in bytes) it may still take:
    /// a list that holds the same list ten times, a few levels deep, is small in the game and endless when it is written out.
    pub fn to_json(&self, left: &mut usize) -> Result<Json, String> {
        self.json_at(0, left)
    }
    fn json_at(&self, depth: u32, left: &mut usize) -> Result<Json, String> {
        if depth > 16 {
            return Err("data nested too deeply to save".into());
        }
        let size = 64 + if let Value::Str(s) = self { s.len() } else { 0 };
        *left = left.checked_sub(size).ok_or("that is too much data to save")?;
        Ok(match self {
            Value::Int(n) => json!(n),
            Value::Str(s) => json!(s.to_string()),
            Value::Object(_) | Value::Closure(_) => json!(0),
            Value::Float(x) => json!(x),
            Value::Array(a) => Json::Array(a.borrow().iter().map(|v| v.json_at(depth + 1, left)).collect::<Result<_, _>>()?),
            Value::Map(m) => {
                let mut pairs = vec![];
                for (k, v) in m.borrow().values() {
                    pairs.push(Json::Array(vec![k.json_at(depth + 1, left)?, v.json_at(depth + 1, left)?]));
                }
                json!({ "map": pairs })
            }
        })
    }
    pub fn from_json(j: &Json) -> Value {
        match j {
            Json::Number(n) => match n.as_i64() {
                Some(i) => Value::Int(i),
                None => Value::Float(n.as_f64().unwrap_or(0.0)),
            },
            Json::String(s) => Value::str(s.as_str()),
            Json::Array(a) => Value::array(a.iter().map(Value::from_json).collect()),
            Json::Object(o) => {
                let mut m = Mapping::new();
                for pair in o.get("map").and_then(Json::as_array).into_iter().flatten() {
                    let k = Value::from_json(&pair[0]);
                    if let Ok(key) = k.key() {
                        m.insert(key, (k, Value::from_json(&pair[1])));
                    }
                }
                Value::mapping(m)
            }
            _ => Value::Int(0),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Lists and mappings in each other, far deeper than the stack is: letting go of them must not need it.
    #[test]
    fn deep_things_come_apart() {
        std::thread::Builder::new().stack_size(256 * 1024).spawn(|| {
            for kind in 0..3 {
                let mut v = Value::Int(0);
                for i in 0..100_000 {
                    v = match if kind == 2 { i % 2 } else { kind } {
                        0 => Value::array(vec![v, Value::Int(1)]),
                        _ => Value::mapping(Mapping::from([(Key::Int(1), (Value::Int(1), v))])),
                    };
                }
                drop(v);
            }
        }).unwrap().join().unwrap();
    }
}
