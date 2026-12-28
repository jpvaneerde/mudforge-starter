//! Texts: searching, changing and laying them out.
use super::*;

impl Driver {
    pub(super) fn text(&mut self, name: &str, a: &[Value], _f: &Frame) -> Found {
        Ok(Some(match name {
            "ansi_strip" => {
                let s = strip_ansi(&string(a, 0)?);
                self.new_string(s)?
            }
            "wrap_text" => {
                let text = string(a, 0)?;
                let width = number(a, 1)?.clamp(10, 500) as usize;
                let indent = " ".repeat(number(a, 2)?.clamp(0, 20) as usize);
                self.charge(text.len() / 8)?;
                let mut out = String::new();
                for paragraph in text.split('\n') {
                    let mut line = String::new();
                    for word in paragraph.split_whitespace() {
                        if !line.is_empty() && visible_len(&line) + 1 + visible_len(word) > width {
                            out += &line;
                            out.push('\n');
                            line = indent.clone();
                        } else if !line.is_empty() {
                            line.push(' ');
                        }
                        line += word;
                    }
                    out += &line;
                    out.push('\n');
                }
                if !text.ends_with('\n') {
                    out.pop();
                }
                self.new_string(out)?
            }
            "columns" => {
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let items: Vec<String> = list.borrow().iter().map(|v| v.text()).collect();
                let width = if a.len() > 1 { number(a, 1)?.clamp(20, 500) as usize } else { 78 };
                self.charge(items.len())?;
                let cell = items.iter().map(|s| visible_len(s)).max().unwrap_or(0) + 2;
                let cols = (width / cell).max(1);
                let rows = items.len().div_ceil(cols);
                let mut out = String::new();
                for r in 0..rows {
                    let mut line = String::new();
                    for c in 0..cols {
                        if let Some(item) = items.get(c * rows + r) {
                            line += &pad(item, cell, false);
                        }
                    }
                    out += line.trim_end();
                    out.push('\n');
                }
                self.new_string(out)?
            }
            "format_table" => {
                let Value::Array(rows) = arg(a, 0) else { return Err("expected an array of rows".into()) };
                let mut grid: Vec<Vec<Value>> = vec![];
                let headers = match arg(a, 1) {
                    Value::Array(h) => Some(h.borrow().clone()),
                    _ => None,
                };
                for r in rows.borrow().iter() {
                    let Value::Array(cells) = r else { return Err("each row must be an array".into()) };
                    grid.push(cells.borrow().clone());
                }
                self.charge(grid.iter().map(Vec::len).sum::<usize>())?;
                let columns = grid.iter().map(Vec::len).chain(headers.iter().map(Vec::len)).max().unwrap_or(0);
                let text = |v: Option<&Value>| v.map_or(String::new(), Value::text);
                let mut widths = vec![0usize; columns];
                for row in grid.iter().chain(headers.iter()) {
                    for (i, w) in widths.iter_mut().enumerate() {
                        *w = (*w).max(visible_len(&text(row.get(i))));
                    }
                }
                // a wide column makes every line of the table that wide
                if widths.iter().sum::<usize>() + 2 * columns > MAX_STR {
                    return Err("the table is too wide".into());
                }
                let line = |row: &[Value]| {
                    let cells: Vec<String> = (0..columns).map(|i| pad(&text(row.get(i)), widths[i], matches!(row.get(i), Some(Value::Int(_))))).collect();
                    format!("{}\n", cells.join("  ").trim_end())
                };
                let mut out = String::new();
                if let Some(h) = &headers {
                    out += &line(h);
                    out += &format!("{}\n", "-".repeat(widths.iter().sum::<usize>() + 2 * columns.saturating_sub(1)));
                }
                for row in &grid {
                    out += &line(row);
                    if out.len() > MAX_STR {
                        return Err("string too long".into());
                    }
                }
                self.new_string(out)?
            }
            "dump_value" => {
                let mut text = arg(a, 0).text();
                if text.len() > 8192 {
                    text.truncate(text.floor_char_boundary(8192));
                    text.push_str("...");
                }
                self.new_string(text)?
            }
            "trim" => {
                let s = string(a, 0)?;
                self.new_string(s.trim().to_string())?
            }
            "repeat_string" => {
                let (s, n) = (string(a, 0)?, number(a, 1)?.max(0) as usize);
                if s.len().saturating_mul(n) > MAX_STR {
                    return Err("string too long".into());
                }
                self.new_string(s.repeat(n))?
            }
            "explode" => {
                let (s, sep) = (string(a, 0)?, string(a, 1)?);
                let parts: Vec<Value> = if sep.is_empty() {
                    s.chars().map(|c| Value::str(c.to_string())).collect()
                } else {
                    s.split(&*sep).map(Value::str).collect()
                };
                self.new_array(parts)?
            }
            "implode" => {
                let Value::Array(list) = arg(a, 0) else { return Err("expected an array".into()) };
                let sep = string(a, 1)?;
                let mut out = String::new();
                for (i, v) in list.borrow().iter().enumerate() {
                    if i > 0 {
                        out.push_str(&sep);
                    }
                    out.push_str(&v.text());
                    if out.len() > MAX_STR {
                        return Err("string too long".into());
                    }
                }
                self.new_string(out)?
            }
            "replace_string" => {
                let (s, from, to) = (string(a, 0)?, string(a, 1)?, string(a, 2)?);
                if from.is_empty() {
                    return Ok(Some(Value::Str(s)));
                }
                if s.matches(&*from).count().saturating_mul(to.len()) > MAX_STR {
                    return Err("string too long".into());
                }
                self.new_string(s.replace(&*from, &to))?
            }
            "strsrch" => {
                Value::Int(place_in(&string(a, 0)?, &arg(a, 1))?)
            }
            "regexp" | "regreplace" => {
                let re = regex::RegexBuilder::new(&string(a, 1)?)
                    .size_limit(1_000_000)
                    .build()
                    .map_err(|e| format!("bad regular expression: {e}"))?;
                self.charge(100)?;
                if name == "regreplace" {
                    // replaces every match; $1 refers to a group
                    let (s, to) = (string(a, 0)?, string(a, 2)?);
                    // (looked at before each one is made: "$0" a thousand times over is short, and what comes of it is not)
                    let groups = to.matches('$').count();
                    let (mut out, mut from) = (String::new(), 0);
                    for c in re.captures_iter(&s) {
                        let Some(hit) = c.get(0) else { continue };
                        out.push_str(&s[from..hit.start()]);
                        if out.len() + to.len() + groups * hit.len() > 4 * MAX_STR {
                            return Err("string too long".into());
                        }
                        c.expand(&to, &mut out);
                        from = hit.end();
                    }
                    out.push_str(&s[from..]);
                    self.new_string(out)?
                } else {
                    // regexp(array, pattern) keeps matching lines; regexp(string, pattern) returns the groups
                    match arg(a, 0) {
                        Value::Array(list) => {
                            let out = list.borrow().iter()
                                .filter(|v| matches!(v, Value::Str(s) if re.is_match(s)))
                                .cloned()
                                .collect();
                            self.new_array(out)?
                        }
                        Value::Str(s) => match re.captures(&s) {
                            Some(c) => {
                                let groups = c.iter().map(|g| Value::str(g.map_or("", |g| g.as_str()))).collect();
                                self.new_array(groups)?
                            }
                            None => Value::Int(0),
                        },
                        _ => Value::Int(0),
                    }
                }
            }
            // a name as it is compared: lower case, single spaces, no "the" or "a" before it (engine_articles in messages.txt)
            "simplify" => Value::str(crate::words::simplify(&string(a, 0)?)),
            // what a name looks like: the same for two that could be taken for each other
            "looks" => Value::str(crate::words::looks(&string(a, 0)?)),
            "lower_case" => Value::str(string(a, 0)?.to_lowercase()),
            "upper_case" => Value::str(string(a, 0)?.to_uppercase()),
            "capitalize" => {
                let s = string(a, 0)?;
                let mut c = s.chars();
                Value::str(c.next().map(|x| x.to_uppercase().chain(c).collect::<String>()).unwrap_or_default())
            }
            "to_string" => {
                let s = arg(a, 0).text();
                self.new_string(s)?
            }
            "sprintf" => {
                let s = sprintf(&string(a, 0)?, &a[1..])?;
                self.new_string(s)?
            }
            _ => return Ok(None),
        }))
    }
}

/// %s %d %i %O %%, with optional width and - for left alignment.
fn sprintf(format: &str, args: &[Value]) -> Result<String, String> {
    let mut out = String::new();
    let mut chars = format.chars().peekable();
    let mut args = args.iter();
    while let Some(c) = chars.next() {
        if c != '%' {
            out.push(c);
            continue;
        }
        let left = chars.next_if_eq(&'-').is_some();
        let centre = !left && chars.next_if_eq(&'|').is_some();
        let zero = !left && !centre && chars.next_if_eq(&'0').is_some();
        let mut width = 0usize;
        while let Some(d) = chars.peek().and_then(|c| c.to_digit(10)) {
            width = (width * 10 + d as usize).min(1000);
            chars.next();
        }
        let mut precision = None;
        if chars.next_if_eq(&'.').is_some() {
            let mut p = 0usize;
            while let Some(d) = chars.peek().and_then(|c| c.to_digit(10)) {
                p = (p * 10 + d as usize).min(20);
                chars.next();
            }
            precision = Some(p);
        }
        match chars.next() {
            Some('%') => out.push('%'),
            Some('f') => {
                let x = match args.next() {
                    Some(Value::Float(x)) => *x,
                    Some(Value::Int(n)) => *n as f64,
                    _ => return Err("sprintf: %f needs a number".into()),
                };
                let text = format!("{x:.*}", precision.unwrap_or(6));
                if left {
                    out += &format!("{text:<width$}");
                } else {
                    out += &format!("{text:>width$}");
                }
            }
            Some('s' | 'd' | 'i' | 'O') => {
                let text = args.next().ok_or("sprintf: too few arguments")?.text();
                if centre {
                    out += &format!("{text:^width$}");
                } else if zero && args_prev_is_number(&text) {
                    out += &format!("{text:0>width$}");
                } else if left {
                    out += &format!("{text:<width$}");
                } else {
                    out += &format!("{text:>width$}");
                }
            }
            _ => return Err("sprintf: unsupported format".into()),
        }
        if out.len() > MAX_STR {
            return Err("string too long".into());
        }
    }
    Ok(out)
}

fn args_prev_is_number(text: &str) -> bool {
    !text.is_empty() && text.trim_start_matches('-').chars().all(|c| c.is_ascii_digit())
}

fn strip_ansi(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut chars = s.chars().peekable();
    while let Some(c) = chars.next() {
        if c == '\x1b' && chars.peek() == Some(&'[') {
            for d in chars.by_ref() {
                if d.is_ascii_alphabetic() {
                    break;
                }
            }
        } else {
            out.push(c);
        }
    }
    out
}

fn visible_len(s: &str) -> usize {
    strip_ansi(s).chars().count()
}

fn pad(text: &str, width: usize, right: bool) -> String {
    let fill = " ".repeat(width.saturating_sub(visible_len(text)));
    if right { format!("{fill}{text}") } else { format!("{text}{fill}") }
}

/// where a text, or a letter ('b'), first stands in a text: -1 when it does not
pub(super) fn place_in(s: &str, what: &Value) -> Result<i64, String> {
    let at = match what {
        Value::Str(t) => s.find(&**t),
        Value::Int(n) => u32::try_from(*n).ok().and_then(char::from_u32).and_then(|c| s.find(c)),
        _ => return Err("argument 2 must be a string or a letter".into()),
    };
    Ok(at.map_or(-1, |i| s[..i].chars().count() as i64))
}
