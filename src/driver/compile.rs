//! Parser for the driver's LPC: turns source files into programs, resolving inheritance.
use super::value::Value;
use super::pre::preprocess;
use super::lex::Tok;
use std::collections::HashMap;
use std::rc::Rc;

#[derive(Debug)]
pub enum Expr {
    Int(i64),
    Float(f64),
    /// a, b: each in turn, keeping the last (only in for loops)
    Comma(Vec<Expr>),
    Catch(Box<Expr>),
    CatchBlock(Vec<Stmt>),
    /// (: name, args :)
    Bind(String, Vec<Expr>),
    /// function(a, b) { } or (: $1 + $2 :)
    Lambda(Rc<Func>),
    /// (*f)(args)
    Apply(Box<Expr>, Vec<Expr>),
    New(String, Vec<(String, Expr)>),
    Member(Box<Expr>, String),
    Str(Rc<str>),
    Var(String),
    Array(Vec<Expr>),
    Map(Vec<(Expr, Expr)>),
    Unary(&'static str, Box<Expr>),
    Binary(&'static str, Box<Expr>, Box<Expr>),
    Cond(Box<Expr>, Box<Expr>, Box<Expr>),
    /// base, index, counted from the end
    Index(Box<Expr>, Box<Expr>, bool),
    /// base, from (from end), to (from end)
    Slice(Box<Expr>, Box<(Expr, bool)>, Option<Box<(Expr, bool)>>),
    Assign(Box<Expr>, Option<&'static str>, Box<Expr>, bool),
    Call(String, Vec<Expr>),
    /// ::name() or label::name()
    Parent(Option<String>, String, Vec<Expr>),
    CallOther(Box<Expr>, String, Vec<Expr>),
    Sscanf(Box<Expr>, Box<Expr>, Vec<Expr>),
}

/// A label of a switch, with the end when it is a range (None: default), and which statement it leads to.
pub type Case = (Option<(Expr, Option<Expr>)>, usize);

/// The u32 is the line it stands on, for error messages.
#[derive(Debug)]
pub enum Stmt {
    Expr(Expr, u32),
    Declare(Vec<(String, Option<Expr>)>, u32),
    Block(Vec<Stmt>),
    If(Expr, Box<Stmt>, Option<Box<Stmt>>, u32),
    Loop(Option<Expr>, Option<Expr>, Box<Stmt>, u32),
    /// body first, condition afterwards
    DoWhile(Box<Stmt>, Expr, u32),
    For(Box<Stmt>, Box<Stmt>),
    Foreach(Vec<String>, Expr, Box<Stmt>, u32),
    Return(Option<Expr>, u32),
    /// value, cases, statements
    Switch(Expr, Vec<Case>, Vec<Stmt>, u32),
    Break,
    Continue,
}

/// What a parameter is declared as, as far as it can be checked.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Kind {
    Any,
    Number,
    Text,
    Object,
    Mapping,
    Array,
}

/// A function as it stands in the file, before it goes into the program.
struct Written {
    name: String,
    params: Vec<String>,
    kinds: Vec<Kind>,
    defaults: Vec<Option<Expr>>,
    rest: Option<String>,
    body: Vec<Stmt>,
    private: bool,
}

impl Kind {
    /// Would this value do? Nothing (0) does for everything.
    pub fn fits(self, v: &Value) -> bool {
        matches!(v, Value::Int(0))
            || match self {
                Kind::Any => true,
                Kind::Number => matches!(v, Value::Int(_) | Value::Float(_)),
                Kind::Text => matches!(v, Value::Str(_)),
                Kind::Object => matches!(v, Value::Object(_)),
                Kind::Mapping => matches!(v, Value::Map(_)),
                Kind::Array => matches!(v, Value::Array(_)),
            }
    }
    pub fn called(self) -> &'static str {
        match self {
            Kind::Any => "anything",
            Kind::Number => "a number",
            Kind::Text => "a text",
            Kind::Object => "an object",
            Kind::Mapping => "a mapping",
            Kind::Array => "an array",
        }
    }
}

#[derive(Debug)]
pub struct Func {
    pub params: Vec<String>,
    /// their declared types: checked when a wizard's code calls one of the game's own functions (empty for closures)
    pub kinds: Vec<Kind>,
    /// values for parameters left out of a call
    pub defaults: Vec<Option<Expr>>,
    /// collects the arguments beyond the named ones: `mixed ...rest`
    pub rest: Option<String>,
    pub body: Vec<Stmt>,
    /// the parents of the file that defined this function, for ::calls
    pub parents: Rc<Vec<(String, Rc<Program>)>>,
    /// cannot be called from another object
    pub private: bool,
    /// the file it is written in
    pub file: Rc<str>,
}

#[derive(Debug)]
pub struct Global {
    pub name: String,
    pub init: Option<Expr>,
    pub nosave: bool,
}

#[derive(Debug, Default)]
pub struct Program {
    /// every file this one inherits, directly or not
    pub inherits: Vec<String>,
    pub globals: Vec<Rc<Global>>,
    pub funcs: HashMap<String, Rc<Func>>,
    pub classes: HashMap<String, Rc<Vec<String>>>,
    /// about how much memory it takes
    pub bytes: std::cell::Cell<usize>,
}

const TYPES: [&str; 11] = ["void", "int", "string", "mixed", "mapping", "object", "status", "closure", "float", "function", "class"];
const MODIFIERS: [&str; 7] = ["nosave", "static", "private", "public", "protected", "nomask", "varargs"];

/// How the compiler reaches other files.
pub trait Source {
    fn inherit(&mut self, path: &str) -> Result<Rc<Program>, String>;
    fn include(&mut self, path: &str) -> Result<String, String>;
}

struct Parser<'a> {
    toks: Vec<(Tok, u32)>,
    pos: usize,
    depth: u32,
    source: &'a mut dyn Source,
    classes: Vec<String>,
    file: Rc<str>,
}

pub fn compile(src: &str, path: &str, source: &mut dyn Source) -> Result<Program, String> {
    let toks = preprocess(src, source)?;
    Parser { toks, pos: 0, depth: 0, source, classes: vec![], file: path.into() }.program()
}

impl Parser<'_> {
    fn peek(&self) -> &Tok {
        &self.toks[self.pos].0
    }
    fn next(&mut self) -> Tok {
        let t = self.toks[self.pos].0.clone();
        self.pos = (self.pos + 1).min(self.toks.len() - 1);
        t
    }
    fn err<T>(&self, what: &str) -> Result<T, String> {
        Err(format!("line {}: {what}, found {:?}", self.toks[self.pos].1, self.peek()))
    }
    fn is(&self, s: &str) -> bool {
        matches!(self.peek(), Tok::Sym(x) if *x == s) || matches!(self.peek(), Tok::Name(x) if x == s)
    }
    fn eat(&mut self, s: &str) -> bool {
        let hit = self.is(s);
        if hit {
            self.next();
        }
        hit
    }
    fn expect(&mut self, s: &str) -> Result<(), String> {
        if self.eat(s) { Ok(()) } else { self.err(&format!("expected '{s}'")) }
    }
    fn name(&mut self) -> Result<String, String> {
        match self.peek().clone() {
            Tok::Name(n) => {
                self.next();
                Ok(n)
            }
            _ => self.err("expected a name"),
        }
    }
    fn at_type(&self) -> bool {
        matches!(self.peek(), Tok::Name(n) if TYPES.contains(&n.as_str()))
    }
    fn skip_type(&mut self) {
        self.read_type();
    }
    fn read_type(&mut self) -> Kind {
        let mut kind = Kind::Any;
        if self.at_type() {
            let word = self.next();
            // "class Item x" has two words
            if word == Tok::Name("class".into()) {
                self.next();
            }
            if let Tok::Name(n) = word {
                kind = match &*n {
                    "int" | "float" | "status" => Kind::Number,
                    "string" => Kind::Text,
                    "object" => Kind::Object,
                    "mapping" => Kind::Mapping,
                    _ => Kind::Any,
                };
            }
        }
        while self.eat("*") {
            kind = Kind::Array;
        }
        kind
    }
    fn deeper<T>(&mut self, f: fn(&mut Self) -> Result<T, String>) -> Result<T, String> {
        self.depth += 1;
        if self.depth > 100 {
            return self.err("nested too deeply");
        }
        let r = f(self);
        self.depth -= 1;
        r
    }

    fn program(&mut self) -> Result<Program, String> {
        let mut out = Program::default();
        let mut parents: Vec<(String, Rc<Program>)> = vec![];
        let mut own: Vec<Written> = vec![];
        while *self.peek() != Tok::End {
            let mut nosave = false;
            let mut private = false;
            while let Tok::Name(n) = self.peek().clone() {
                if !MODIFIERS.contains(&n.as_str()) {
                    break;
                }
                nosave |= n == "nosave" || n == "static";
                private |= n == "private" || n == "protected" || n == "static";
                self.next();
            }
            if self.eat("inherit") {
                let Tok::Text(path) = self.next() else { return self.err("inherit needs a string") };
                self.expect(";")?;
                let p = self.source.inherit(&path)?;
                out.inherits.push(path.clone());
                out.inherits.extend(p.inherits.iter().cloned());
                out.classes.extend(p.classes.clone());
                for g in &p.globals {
                    if !out.globals.iter().any(|x| x.name == g.name) {
                        out.globals.push(g.clone());
                    }
                }
                out.funcs.extend(p.funcs.clone());
                let label = path.rsplit('/').next().unwrap_or("").to_string();
                parents.push((label, p));
                continue;
            }
            // class Name { fields }
            if self.is("class") && matches!(self.toks.get(self.pos + 2), Some((Tok::Sym("{"), _))) {
                self.next();
                let name = self.name()?;
                self.expect("{")?;
                let mut fields = vec![];
                while !self.eat("}") {
                    self.skip_type();
                    fields.push(self.name()?);
                    while self.eat(",") {
                        fields.push(self.name()?);
                    }
                    self.expect(";")?;
                }
                self.eat(";");
                out.classes.insert(name.clone(), Rc::new(fields));
                self.classes.push(name);
                continue;
            }
            if !self.at_type() {
                return self.err("expected a type");
            }
            self.skip_type();
            let name = self.name()?;
            if self.eat("(") {
                let mut params = vec![];
                let mut kinds = vec![];
                let mut defaults = vec![];
                let mut rest = None;
                while !self.eat(")") {
                    let kind = self.read_type();
                    if self.eat("...") {
                        rest = Some(self.name()?);
                    } else {
                        params.push(self.name()?);
                        kinds.push(kind);
                        defaults.push(if self.eat("=") { Some(self.expr()?) } else { None });
                    }
                    self.eat(",");
                }
                if self.eat(";") {
                    continue; // prototype
                }
                self.expect("{")?;
                own.push(Written { name, params, kinds, defaults, rest, body: self.block()?, private });
            } else {
                for (name, init) in self.declarators(name)? {
                    out.globals.retain(|g| g.name != name);
                    out.globals.push(Rc::new(Global { name, init, nosave }));
                }
            }
        }
        let parents = Rc::new(parents);
        for Written { name, params, kinds, defaults, rest, body, private } in own {
            out.funcs.insert(name, Rc::new(Func { params, kinds, defaults, rest, body, parents: parents.clone(), private, file: self.file.clone() }));
        }
        Ok(out)
    }

    fn declarators(&mut self, first: String) -> Result<Vec<(String, Option<Expr>)>, String> {
        let mut out = vec![];
        let mut name = first;
        loop {
            let init = if self.eat("=") { Some(self.expr()?) } else { None };
            out.push((name, init));
            if !self.eat(",") {
                break;
            }
            while self.eat("*") {}
            name = self.name()?;
        }
        self.expect(";")?;
        Ok(out)
    }

    fn block(&mut self) -> Result<Vec<Stmt>, String> {
        let mut out = vec![];
        while !self.eat("}") {
            out.push(self.stmt()?);
        }
        Ok(out)
    }

    fn stmt(&mut self) -> Result<Stmt, String> {
        self.deeper(Self::stmt_inner)
    }

    fn paren(&mut self) -> Result<Expr, String> {
        self.expect("(")?;
        let e = self.expr()?;
        self.expect(")")?;
        Ok(e)
    }

    fn stmt_inner(&mut self) -> Result<Stmt, String> {
        let line = self.toks[self.pos].1;
        if self.eat(";") {
            return Ok(Stmt::Block(vec![]));
        }
        if self.eat("{") {
            return Ok(Stmt::Block(self.block()?));
        }
        if self.at_type() {
            self.skip_type();
            let name = self.name()?;
            return Ok(Stmt::Declare(self.declarators(name)?, line));
        }
        if self.eat("if") {
            let c = self.paren()?;
            let then = Box::new(self.stmt()?);
            let other = if self.eat("else") { Some(Box::new(self.stmt()?)) } else { None };
            return Ok(Stmt::If(c, then, other, line));
        }
        if self.eat("while") {
            let c = self.paren()?;
            return Ok(Stmt::Loop(Some(c), None, Box::new(self.stmt()?), line));
        }
        if self.eat("do") {
            let body = Box::new(self.stmt()?);
            if !self.eat("while") {
                return self.err("expected 'while'");
            }
            let c = self.paren()?;
            self.expect(";")?;
            return Ok(Stmt::DoWhile(body, c, line));
        }
        if self.eat("for") {
            self.expect("(")?;
            let init = if self.eat(";") {
                Stmt::Block(vec![])
            } else if self.at_type() {
                self.stmt()?
            } else {
                let e = self.comma()?;
                self.expect(";")?;
                Stmt::Expr(e, line)
            };
            let cond = if self.is(";") { None } else { Some(self.expr()?) };
            self.expect(";")?;
            let step = if self.is(")") { None } else { Some(self.comma()?) };
            self.expect(")")?;
            let body = Box::new(self.stmt()?);
            return Ok(Stmt::For(Box::new(init), Box::new(Stmt::Loop(cond, step, body, line))));
        }
        if self.eat("foreach") {
            self.expect("(")?;
            let mut vars = vec![];
            loop {
                self.skip_type();
                vars.push(self.name()?);
                if !self.eat(",") {
                    break;
                }
            }
            if !self.eat("in") {
                self.expect(":")?;
            }
            let mut list = self.expr()?;
            // foreach (i in 1..10)
            if self.eat("..") {
                list = Expr::Call("range".into(), vec![list, self.expr()?]);
            }
            self.expect(")")?;
            return Ok(Stmt::Foreach(vars, list, Box::new(self.stmt()?), line));
        }
        if self.eat("return") {
            if self.eat(";") {
                return Ok(Stmt::Return(None, line));
            }
            let e = self.expr()?;
            self.expect(";")?;
            return Ok(Stmt::Return(Some(e), line));
        }
        if self.eat("switch") {
            let value = self.paren()?;
            self.expect("{")?;
            let (mut labels, mut body) = (vec![], vec![]);
            while !self.eat("}") {
                if self.eat("case") {
                    let from = self.expr()?;
                    let to = if self.eat("..") { Some(self.expr()?) } else { None };
                    self.expect(":")?;
                    labels.push((Some((from, to)), body.len()));
                } else if self.eat("default") {
                    self.expect(":")?;
                    labels.push((None, body.len()));
                } else {
                    body.push(self.stmt()?);
                }
            }
            return Ok(Stmt::Switch(value, labels, body, line));
        }
        if self.eat("break") {
            self.expect(";")?;
            return Ok(Stmt::Break);
        }
        if self.eat("continue") {
            self.expect(";")?;
            return Ok(Stmt::Continue);
        }
        let e = self.expr()?;
        self.expect(";")?;
        Ok(Stmt::Expr(e, line))
    }

    fn comma(&mut self) -> Result<Expr, String> {
        let mut all = vec![self.expr()?];
        while self.eat(",") {
            all.push(self.expr()?);
        }
        Ok(if all.len() == 1 { all.remove(0) } else { Expr::Comma(all) })
    }

    fn expr(&mut self) -> Result<Expr, String> {
        self.deeper(Self::assignment)
    }

    fn assignment(&mut self) -> Result<Expr, String> {
        let left = self.binary(0)?;
        if self.eat("?") {
            let a = self.expr()?;
            self.expect(":")?;
            let b = self.expr()?;
            return Ok(Expr::Cond(Box::new(left), Box::new(a), Box::new(b)));
        }
        let assigns = [("=", None), ("+=", Some("+")), ("-=", Some("-")), ("*=", Some("*")), ("/=", Some("/")), ("%=", Some("%")),
            ("&=", Some("&")), ("|=", Some("|")), ("^=", Some("^")), ("<<=", Some("<<")), (">>=", Some(">>"))];
        for (sym, op) in assigns {
            if self.eat(sym) {
                let right = self.expr()?;
                return Ok(Expr::Assign(Box::new(left), op, Box::new(right), false));
            }
        }
        Ok(left)
    }

    fn binary(&mut self, level: usize) -> Result<Expr, String> {
        const LEVELS: [&[&str]; 10] = [&["||"], &["&&"], &["|"], &["^"], &["&"], &["==", "!="], &["<", ">", "<=", ">="], &["<<", ">>"], &["+", "-"], &["*", "/", "%"]];
        if level == LEVELS.len() {
            return self.unary();
        }
        let mut left = self.binary(level + 1)?;
        let mut chain = 0;
        while let Some(op) = LEVELS[level].iter().copied().find(|op| self.eat(op)) {
            chain += 1;
            if chain > 100 {
                return self.err("expression too long");
            }
            left = Expr::Binary(op, Box::new(left), Box::new(self.binary(level + 1)?));
        }
        Ok(left)
    }

    fn unary(&mut self) -> Result<Expr, String> {
        if self.eat("+") {
            return self.deeper(Self::unary);
        }
        for op in ["!", "-", "~"] {
            if self.eat(op) {
                return Ok(Expr::Unary(op, Box::new(self.deeper(Self::unary)?)));
            }
        }
        for (sym, op) in [("++", "+"), ("--", "-")] {
            if self.eat(sym) {
                let e = self.deeper(Self::unary)?;
                return Ok(Expr::Assign(Box::new(e), Some(op), Box::new(Expr::Int(1)), false));
            }
        }
        self.postfix()
    }

    fn index_part(&mut self) -> Result<(Expr, bool), String> {
        let from_end = self.eat("<");
        Ok((self.expr()?, from_end))
    }

    fn postfix(&mut self) -> Result<Expr, String> {
        let mut e = self.primary()?;
        for _ in 0..100 {
            if self.eat("[") {
                let a = self.index_part()?;
                if self.eat("..") {
                    let b = if self.is("]") { None } else { Some(Box::new(self.index_part()?)) };
                    e = Expr::Slice(Box::new(e), Box::new(a), b);
                } else {
                    e = Expr::Index(Box::new(e), Box::new(a.0), a.1);
                }
                self.expect("]")?;
            } else if self.eat("->") {
                let f = self.name()?;
                e = if self.eat("(") {
                    Expr::CallOther(Box::new(e), f, self.list(")")?)
                } else {
                    Expr::Member(Box::new(e), f)
                };
            } else if self.eat("++") {
                e = Expr::Assign(Box::new(e), Some("+"), Box::new(Expr::Int(1)), true);
            } else if self.eat("--") {
                e = Expr::Assign(Box::new(e), Some("-"), Box::new(Expr::Int(1)), true);
            } else {
                return Ok(e);
            }
        }
        self.err("expression too long")
    }

    fn list(&mut self, close: &str) -> Result<Vec<Expr>, String> {
        let mut out = vec![];
        while !self.eat(close) {
            out.push(self.expr()?);
            if !self.eat(",") {
                self.expect(close)?;
                break;
            }
        }
        Ok(out)
    }

    fn parent_call(&mut self, label: Option<String>) -> Result<Expr, String> {
        let name = self.name()?;
        self.expect("(")?;
        Ok(Expr::Parent(label, name, self.list(")")?))
    }

    fn lambda(&mut self) -> Result<Expr, String> {
        let mut params = vec![];
        while !self.eat(")") {
            self.skip_type();
            params.push(self.name()?);
            self.eat(",");
        }
        self.expect("{")?;
        let body = self.block()?;
        Ok(Expr::Lambda(Rc::new(Func { params, kinds: vec![], defaults: vec![], rest: None, body, parents: Default::default(), private: false, file: self.file.clone() })))
    }

    fn closure(&mut self) -> Result<Expr, String> {
        let start = self.pos;
        // (: name :) and (: name, arg :) call a function of this object
        if let Tok::Name(n) = self.peek().clone() {
            self.next();
            if !n.starts_with('$') && (self.is(":") || self.is(",")) {
                let mut args = vec![];
                while self.eat(",") {
                    args.push(self.expr()?);
                }
                self.expect(":")?;
                self.expect(")")?;
                return Ok(Expr::Bind(n, args));
            }
            self.pos = start;
        }
        let line = self.toks[self.pos].1;
        let e = self.expr()?;
        self.expect(":")?;
        self.expect(")")?;
        let params = (1..=9).map(|i| format!("${i}")).collect();
        let body = vec![Stmt::Return(Some(e), line)];
        Ok(Expr::Lambda(Rc::new(Func { params, kinds: vec![], defaults: vec![], rest: None, body, parents: Default::default(), private: false, file: self.file.clone() })))
    }

    /// new(class Name, field: value, ...)
    fn new_class(&mut self) -> Result<Expr, String> {
        let name = self.name()?;
        let mut fields = vec![];
        while self.eat(",") {
            let field = self.name()?;
            self.expect(":")?;
            fields.push((field, self.expr()?));
        }
        self.expect(")")?;
        Ok(Expr::New(name, fields))
    }

    fn primary(&mut self) -> Result<Expr, String> {
        if self.eat("::") {
            return self.parent_call(None);
        }
        match self.next() {
            Tok::Num(n) => Ok(Expr::Int(n)),
            Tok::Real(x) => Ok(Expr::Float(x)),
            Tok::Text(mut s) => {
                while let Tok::Text(more) = self.peek().clone() {
                    self.next();
                    s += &more;
                }
                Ok(Expr::Str(s.into()))
            }
            Tok::Name(n) => {
                if self.eat("::") {
                    return self.parent_call(Some(n));
                }
                if n == "catch" && self.eat("{") {
                    return Ok(Expr::CatchBlock(self.block()?));
                }
                if !self.eat("(") {
                    return Ok(Expr::Var(n));
                }
                match n.as_str() {
                    "catch" => {
                        let e = self.expr()?;
                        self.expect(")")?;
                        return Ok(Expr::Catch(Box::new(e)));
                    }
                    "function" => return self.lambda(),
                    "new" if self.eat("class") => return self.new_class(),
                    _ => {}
                }
                let mut args = self.list(")")?;
                if n != "sscanf" {
                    return Ok(Expr::Call(n, args));
                }
                if args.len() < 2 {
                    return self.err("sscanf needs a string and a format");
                }
                let rest = args.split_off(2);
                let format = args.pop().unwrap();
                let input = args.pop().unwrap();
                Ok(Expr::Sscanf(Box::new(input), Box::new(format), rest))
            }
            Tok::Sym("(") => {
                if self.eat(":") {
                    return self.closure();
                }
                if self.eat("*") {
                    let f = self.expr()?;
                    self.expect(")")?;
                    self.expect("(")?;
                    return Ok(Expr::Apply(Box::new(f), self.list(")")?));
                }
                if self.eat("{") {
                    let items = self.list("}")?;
                    self.expect(")")?;
                    Ok(Expr::Array(items))
                } else if self.eat("[") {
                    let mut pairs = vec![];
                    while !self.eat("]") {
                        let k = self.expr()?;
                        self.expect(":")?;
                        pairs.push((k, self.expr()?));
                        if !self.eat(",") {
                            self.expect("]")?;
                            break;
                        }
                    }
                    self.expect(")")?;
                    Ok(Expr::Map(pairs))
                } else {
                    let e = self.expr()?;
                    self.expect(")")?;
                    Ok(e)
                }
            }
            _ => self.err("expected a value"),
        }
    }
}
