//! Tokeniser for LPC.

#[derive(Debug, Clone, PartialEq)]
pub(crate) enum Tok {
    Num(i64),
    Real(f64),
    Text(String),
    Name(String),
    Sym(&'static str),
    End,
}

const SYMBOLS: [&str; 49] = [
    "...", "<<=", ">>=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "~", "->", "..", "^", "::", "++", "--", "+=", "-=", "==", "!=", "<=", ">=", "&&", "||", "+", "-", "*", "/", "%",
    "<", ">", "=", "!", "(", ")", "{", "}", "[", "]", ";", ",", "?", ":", ".", "&", "|", "#",
];

pub(crate) fn lex(src: &str) -> Result<Vec<(Tok, u32)>, String> {
    let c: Vec<char> = src.chars().collect();
    let (mut i, mut line, mut out) = (0, 1u32, vec![]);
    while i < c.len() {
        let next = c.get(i + 1).copied().unwrap_or(' ');
        if c[i].is_whitespace() {
            line += (c[i] == '\n') as u32;
            i += 1;
        } else if c[i] == '/' && next == '/' {
            while i < c.len() && c[i] != '\n' {
                i += 1;
            }
        } else if c[i] == '/' && next == '*' {
            i += 2;
            while i < c.len() && !(c[i] == '*' && c.get(i + 1) == Some(&'/')) {
                line += (c[i] == '\n') as u32;
                i += 1;
            }
            i += 2;
        } else if c[i] == '"' {
            let mut s = String::new();
            i += 1;
            while i < c.len() && c[i] != '"' {
                if c[i] == '\\' && i + 1 < c.len() {
                    i += 1;
                    s.push(match c[i] { 'n' => '\n', 't' => '\t', other => other });
                } else {
                    s.push(c[i]);
                }
                i += 1;
            }
            if i >= c.len() {
                return Err(format!("line {line}: unterminated string"));
            }
            i += 1;
            out.push((Tok::Text(s), line));
        } else if c[i] == '\'' {
            // a character constant is its code: 'a' is 97
            let mut k = i + 1;
            let mut ch = *c.get(k).ok_or_else(|| format!("line {line}: unterminated character"))?;
            if ch == '\\' {
                k += 1;
                ch = match c.get(k) { Some('n') => '\n', Some('t') => '\t', Some(&other) => other, None => ' ' };
            }
            if c.get(k + 1) != Some(&'\'') {
                return Err(format!("line {line}: unterminated character"));
            }
            out.push((Tok::Num(ch as i64), line));
            i = k + 2;
        } else if c[i] == '0' && matches!(next, 'x' | 'X') {
            let start = i + 2;
            i = start;
            while i < c.len() && c[i].is_ascii_hexdigit() {
                i += 1;
            }
            let digits: String = c[start..i].iter().collect();
            let n = i64::from_str_radix(&digits, 16).map_err(|_| format!("line {line}: bad hex number"))?;
            out.push((Tok::Num(n), line));
        } else if c[i].is_ascii_digit() {
            let start = i;
            while i < c.len() && c[i].is_ascii_digit() {
                i += 1;
            }
            // "1.5" is a float; "1..5" is a range.
            if c.get(i) == Some(&'.') && c.get(i + 1).is_some_and(char::is_ascii_digit) {
                i += 1;
                while i < c.len() && c[i].is_ascii_digit() {
                    i += 1;
                }
                let x = c[start..i].iter().collect::<String>().parse().map_err(|_| format!("line {line}: bad number"))?;
                out.push((Tok::Real(x), line));
            } else {
                let n = c[start..i].iter().collect::<String>().parse().map_err(|_| format!("line {line}: number too big"))?;
                out.push((Tok::Num(n), line));
            }
        } else if c[i].is_alphabetic() || c[i] == '_' || c[i] == '$' {
            let start = i;
            i += 1;
            while i < c.len() && (c[i].is_alphanumeric() || c[i] == '_') {
                i += 1;
            }
            out.push((Tok::Name(c[start..i].iter().collect()), line));
        } else {
            let sym = SYMBOLS
                .iter()
                .find(|s| s.chars().enumerate().all(|(k, ch)| c.get(i + k) == Some(&ch)))
                .ok_or_else(|| format!("line {line}: unexpected '{}'", c[i]))?;
            i += sym.len();
            out.push((Tok::Sym(sym), line));
        }
    }
    out.push((Tok::End, line));
    Ok(out)
}
