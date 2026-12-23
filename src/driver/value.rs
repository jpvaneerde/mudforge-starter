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
    Array(Rc<RefCell<Vec<Value>>>),
    Map(Rc<RefCell<Mapping>>),
    Object(Ob),
    Float(f64),
    Closure(Rc<Closure>),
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
        let a = Rc::new(RefCell::new(v));
        super::gc::track_array(&a);
        Value::Array(a)
    }
    pub fn mapping(m: Mapping) -> Value {
        let m = Rc::new(RefCell::new(m));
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
    /// For save_object. Object references cannot be saved and become 0.
    pub fn to_json(&self, depth: u32) -> Result<Json, String> {
        if depth > 16 {
            return Err("data nested too deeply to save".into());
        }
        Ok(match self {
            Value::Int(n) => json!(n),
            Value::Str(s) => json!(s.to_string()),
            Value::Object(_) | Value::Closure(_) => json!(0),
            Value::Float(x) => json!(x),
            Value::Array(a) => Json::Array(a.borrow().iter().map(|v| v.to_json(depth + 1)).collect::<Result<_, _>>()?),
            Value::Map(m) => {
                let mut pairs = vec![];
                for (k, v) in m.borrow().values() {
                    pairs.push(json!([k.to_json(depth + 1)?, v.to_json(depth + 1)?]));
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
