//! The functions that the engine gives to LPC code, by subject: a new one goes in the file it belongs to, and nowhere else.
//! docs/functions.md tells of each.
mod files;
mod objects;
mod players;
mod services;
mod text;
mod values;

use super::eval::Frame;
use super::value::*;
use super::Driver;
use std::rc::Rc;

type R = Result<Value, String>;
/// None: the function is not of this group.
type Found = Result<Option<Value>, String>;

/// A callback given as a closure or as a function name in some object.
pub enum Callback {
    Closure(Rc<Closure>),
    Named(Ob, Rc<str>),
}

fn arg(args: &[Value], i: usize) -> Value {
    args.get(i).cloned().unwrap_or(Value::Int(0))
}

fn string(args: &[Value], i: usize) -> Result<Rc<str>, String> {
    match args.get(i) {
        Some(Value::Str(s)) => Ok(s.clone()),
        _ => Err(format!("argument {} must be a string", i + 1)),
    }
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

fn flag(b: bool) -> Value {
    Value::Int(b as i64)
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
        // each group knows its own names; those that are used most come first
        for group in [Self::values, Self::objects, Self::text, Self::players, Self::files, Self::services] {
            if let Some(value) = group(self, name, &args, f)? {
                return Ok(value);
            }
        }
        Err(format!("unknown function {name}()"))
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

