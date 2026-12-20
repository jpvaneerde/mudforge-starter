//! #include, #define, #undef, #ifdef, #ifndef, #else and #endif.
use super::compile::Source;
use super::lex::{lex, Tok};
use std::collections::HashMap;

const MAX_TOKENS: usize = 100_000;

struct Macro {
    params: Option<Vec<String>>,
    body: Vec<Tok>,
}

type Toks = Vec<(Tok, u32)>;

#[derive(Default)]
struct State {
    macros: HashMap<String, Macro>,
    out: Toks,
    pending: Toks,
}

/// Removes comments but keeps line numbers and string contents.
fn strip_comments(src: &str) -> String {
    let mut out = String::with_capacity(src.len());
    let mut c = src.chars().peekable();
    let mut in_string = false;
    while let Some(x) = c.next() {
        match x {
            '"' => in_string = !in_string,
            '\\' if in_string => {
                out.push(x);
                out.extend(c.next());
                continue;
            }
            '/' if !in_string && c.peek() == Some(&'/') => {
                while c.peek().is_some_and(|n| *n != '\n') {
                    c.next();
                }
                continue;
            }
            '/' if !in_string && c.peek() == Some(&'*') => {
                c.next();
                let mut last = ' ';
                for n in c.by_ref() {
                    if n == '\n' {
                        out.push('\n');
                    }
                    if last == '*' && n == '/' {
                        break;
                    }
                    last = n;
                }
                out.push(' ');
                continue;
            }
            _ => {}
        }
        out.push(x);
    }
    out
}

fn tokens(text: &str, line: u32) -> Result<Vec<Tok>, String> {
    let mut t: Vec<Tok> = lex(text).map_err(|e| format!("line {line}: {e}"))?.into_iter().map(|p| p.0).collect();
    t.pop(); // End
    Ok(t)
}

impl State {
    fn expand(&self, input: &[(Tok, u32)], active: &mut Vec<String>, out: &mut Toks) -> Result<(), String> {
        let mut i = 0;
        while i < input.len() {
            if out.len() > MAX_TOKENS {
                return Err("macro expansion too large".into());
            }
            let (tok, line) = input[i].clone();
            i += 1;
            let found = match &tok {
                Tok::Name(n) if !active.contains(n) && active.len() < 16 => self.macros.get(n).map(|m| (n, m)),
                _ => None,
            };
            let Some((name, m)) = found else {
                out.push((tok, line));
                continue;
            };
            let body: Toks = match &m.params {
                None => m.body.iter().map(|t| (t.clone(), line)).collect(),
                Some(params) => {
                    if input.get(i).map(|p| &p.0) != Some(&Tok::Sym("(")) {
                        out.push((tok.clone(), line));
                        continue;
                    }
                    i += 1;
                    let mut args: Vec<Toks> = vec![vec![]];
                    let mut depth = 0;
                    loop {
                        let t = input.get(i).ok_or_else(|| format!("line {line}: unfinished use of {name}"))?.clone();
                        i += 1;
                        match t.0 {
                            Tok::Sym("(" | "{" | "[") => depth += 1,
                            Tok::Sym(")") if depth == 0 => break,
                            Tok::Sym(")" | "}" | "]") => depth -= 1,
                            Tok::Sym(",") if depth == 0 => {
                                args.push(vec![]);
                                continue;
                            }
                            _ => {}
                        }
                        args.last_mut().unwrap().push(t);
                    }
                    let mut body = vec![];
                    for t in &m.body {
                        match t {
                            Tok::Name(n) if params.contains(n) => {
                                let k = params.iter().position(|p| p == n).unwrap();
                                body.extend(args.get(k).cloned().unwrap_or_default());
                            }
                            t => body.push((t.clone(), line)),
                        }
                        if body.len() > MAX_TOKENS {
                            return Err("macro expansion too large".into());
                        }
                    }
                    body
                }
            };
            active.push(name.clone());
            self.expand(&body, active, out)?;
            active.pop();
        }
        Ok(())
    }

    fn flush(&mut self) -> Result<(), String> {
        let pending = std::mem::take(&mut self.pending);
        let mut out = std::mem::take(&mut self.out);
        let result = self.expand(&pending, &mut vec![], &mut out);
        self.out = out;
        result
    }

    fn file(&mut self, src: &str, source: &mut dyn Source, depth: u32) -> Result<(), String> {
        let clean = strip_comments(src);
        // one entry per open #ifdef: are we keeping lines?
        let mut conditions: Vec<bool> = vec![];
        let mut lines = clean.lines().enumerate();
        while let Some((n, text)) = lines.next() {
            let line = n as u32 + 1;
            let keeping = conditions.iter().all(|c| *c);
            let Some(directive) = text.trim_start().strip_prefix('#') else {
                if keeping {
                    let t = tokens(text, line)?;
                    self.pending.extend(t.into_iter().map(|t| (t, line)));
                    if self.pending.len() + self.out.len() > MAX_TOKENS {
                        return Err("source file too large".into());
                    }
                }
                continue;
            };
            // a trailing backslash continues the directive
            let mut full = directive.trim().to_string();
            while full.ends_with('\\') {
                full.pop();
                full.push_str(lines.next().map_or("", |l| l.1));
            }
            let (word, rest) = full.split_once(char::is_whitespace).unwrap_or((full.as_str(), ""));
            let rest = rest.trim();
            match word {
                "ifdef" => conditions.push(self.macros.contains_key(rest)),
                "ifndef" => conditions.push(!self.macros.contains_key(rest)),
                "else" => {
                    let last = conditions.last_mut().ok_or_else(|| format!("line {line}: #else without #ifdef"))?;
                    *last = !*last;
                }
                "endif" => {
                    conditions.pop().ok_or_else(|| format!("line {line}: #endif without #ifdef"))?;
                }
                _ if !keeping => {}
                "define" => {
                    self.flush()?;
                    let end = rest.find(|c: char| !(c.is_alphanumeric() || c == '_')).unwrap_or(rest.len());
                    let (name, mut body) = rest.split_at(end);
                    let mut params = None;
                    if let Some(after) = body.strip_prefix('(') {
                        let close = after.find(')').ok_or_else(|| format!("line {line}: bad #define"))?;
                        params = Some(after[..close].split(',').map(|p| p.trim().to_string()).filter(|p| !p.is_empty()).collect());
                        body = &after[close + 1..];
                    }
                    let body = tokens(body, line)?;
                    self.macros.insert(name.to_string(), Macro { params, body });
                }
                "undef" => {
                    self.flush()?;
                    self.macros.remove(rest);
                }
                "include" => {
                    if depth >= 8 {
                        return Err(format!("line {line}: #include nested too deeply"));
                    }
                    let path = rest.trim_matches(|c| c == '"' || c == '<' || c == '>');
                    let text = source.include(path)?;
                    self.file(&text, source, depth + 1)?;
                }
                _ => return Err(format!("line {line}: unknown directive #{word}")),
            }
        }
        if !conditions.is_empty() {
            return Err("missing #endif".into());
        }
        Ok(())
    }
}

pub fn preprocess(src: &str, source: &mut dyn Source) -> Result<Toks, String> {
    let mut state = State::default();
    state.file(src, source, 0)?;
    state.flush()?;
    let last = state.out.last().map_or(1, |t| t.1);
    state.out.push((Tok::End, last));
    Ok(state.out)
}
