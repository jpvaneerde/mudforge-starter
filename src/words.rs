//! What the engine itself says to players: the engine_ and signin_ lines of the game's messages.txt, in the game's own language.
//! They are read once, at the start; a line that is not there keeps the words written here.
use std::collections::HashMap;
use std::path::Path;
use std::sync::OnceLock;

static WORDS: OnceLock<HashMap<String, String>> = OnceLock::new();

const BUILT_IN: &[(&str, &str)] = &[
    ("engine_went_wrong", "Something went wrong."),
    ("engine_full", "The server is full. Try again later."),
    ("engine_made_way", "The game is full, and you had not signed in yet: your place went to someone else. Try again in a moment."),
    ("engine_timed_out", "Timed out."),
    ("engine_restarts", "*** The game restarts for an update in %1 seconds. ***"),
    ("engine_line_cut", "That line was too long: only the first %1 letters were taken."),
    ("engine_wait", "The magic here is worn out. Try again in a moment."),
    ("engine_too_many", "Too many connections from your address."),
    ("engine_what", "What?"),
    ("engine_articles", "the,a,an"),
    ("signin_failed", "Sign-in failed"),
    ("signin_again", "Go back to the game and start again."),
    ("signin_expired", "This link has expired."),
    ("signin_other_browser", "This link was already opened in another browser."),
    ("signin_no_provider", "The provider could not be reached."),
    ("signin_misconfigured", "The provider is misconfigured."),
    ("signin_refused", "The provider did not sign you in."),
    ("signin_too_late", "This sign-in has expired."),
    ("signin_started_elsewhere", "This sign-in was started in another browser."),
    ("signin_unchecked", "Your identity could not be checked."),
    ("signin_cancelled", "This sign-in was cancelled."),
    ("signin_almost", "Almost done"),
    ("signin_type_code", "Type this code into the game:"),
    ("signin_warning", "Only do this if you started the sign-in yourself."),
    ("signin_tell_nobody", "Never send this code to anyone."),
];

/// Reads the lines: the starter's file, the game's changes to it, and the translation when the game speaks another language.
pub fn load(lib: &Path) {
    let language = crate::driver::Driver::setting(lib, "language").filter(|l| l.chars().all(|c| c.is_ascii_lowercase()));
    let mut files = vec![lib.join("etc/messages.txt"), lib.join("game/etc/messages.txt")];
    if let Some(l) = language {
        files.push(lib.join(format!("lang/{l}/messages.txt")));
        files.push(lib.join(format!("game/lang/{l}/messages.txt")));
    }
    let mut words = HashMap::new();
    for file in files {
        for line in std::fs::read_to_string(file).unwrap_or_default().lines() {
            if let Some((key, text)) = line.split_once('|')
                && BUILT_IN.iter().any(|(k, _)| *k == key)
            {
                words.insert(key.to_string(), text.to_string());
            }
        }
    }
    WORDS.set(words).ok();
}

/// a mark that goes on the letter before it: accents, and the vowel signs above and below Thai letters
pub fn is_mark(c: char) -> bool {
    matches!(c as u32, 0x300..=0x36f | 0x483..=0x489 | 0x591..=0x5bd | 0x610..=0x61a | 0x64b..=0x65f | 0xe31 | 0xe34..=0xe3a | 0xe47..=0xe4e
        | 0x1ab0..=0x1aff | 0x1dc0..=0x1dff | 0x20d0..=0x20ff | 0xfe20..=0xfe2f)
}

/// What a name looks like, for telling whether two could be taken for each other: letters of other alphabets become the Latin ones they
/// look like, I, l and 1 are one, O and 0 are one, and marks and doubled spaces are left out.
pub fn looks(name: &str) -> String {
    const FROM: &str = "авесԁһіјӏмнкорԛтѕухѵԝүαβεηικνορτυχωϲјƖɩɑɡıⅼⅰⅴⅹⅽⅾⅿ";
    const TO: &str = "abecdhijlmhkopqtsyxvwyabehikvoptuxwcjliagilivxcdm";
    let mut out = String::new();
    for c in name.to_lowercase().chars().filter(|c| !is_mark(*c)) {
        let c = match c as u32 {
            n @ 0xff01..=0xff5e => char::from_u32(n - 0xff01 + 0x21).unwrap_or(c).to_ascii_lowercase(),
            // the letters of mathematics: bold, italic, script... each alphabet is 26 large and 26 small ones
            n @ 0x1d400..=0x1d6a3 => (b'a' + ((n - 0x1d400) % 26) as u8) as char,
            n @ 0x1d7ce..=0x1d7ff => (b'0' + ((n - 0x1d7ce) % 10) as u8) as char,
            _ => FROM.chars().position(|x| x == c).and_then(|i| TO.chars().nth(i)).unwrap_or(c),
        };
        match c {
            'i' | '1' | '|' => out.push('l'),
            '0' => out.push('o'),
            c if c.is_whitespace() && (out.is_empty() || out.ends_with(' ')) => {}
            c if c.is_whitespace() => out.push(' '),
            c => out.push(c),
        }
    }
    out.trim_end().to_string()
}

/// What a player means by the name of a thing: "The  Gold Coin" is "gold coin". The words that do not count are engine_articles.
pub fn simplify(name: &str) -> String {
    static ARTICLES: OnceLock<Vec<String>> = OnceLock::new();
    let articles = ARTICLES.get_or_init(|| say("engine_articles", &[]).split(',').map(|w| w.trim().to_lowercase()).filter(|w| !w.is_empty()).collect());
    let low = name.to_lowercase();
    let mut words: Vec<&str> = low.split_whitespace().collect();
    if words.len() > 1 && articles.iter().any(|a| a == words[0]) {
        words.remove(0);
    }
    words.join(" ")
}

/// "goblin 2" or "2.goblin": the second goblin.
pub fn numbered(name: &str) -> Option<(String, usize)> {
    let name = simplify(name);
    let (what, n) = match name.split_once('.') {
        Some((n, what)) if !n.is_empty() && n.bytes().all(|c| c.is_ascii_digit()) => (what, n),
        _ => name.rsplit_once(' ')?,
    };
    let n = n.parse().ok().filter(|n| (1..=999).contains(n))?;
    let what = simplify(what);
    if what.is_empty() { None } else { Some((what, n)) }
}

/// One of the lines, with %1, %2... filled in.
pub fn say(key: &str, parts: &[&str]) -> String {
    let own = WORDS.get().and_then(|w| w.get(key)).map(String::as_str);
    let mut text = own.or_else(|| BUILT_IN.iter().find(|(k, _)| *k == key).map(|(_, t)| *t)).unwrap_or("").to_string();
    for (i, part) in parts.iter().enumerate() {
        text = text.replace(&format!("%{}", i + 1), part);
    }
    text
}

/// The same, safe inside a web page.
pub fn html(key: &str) -> String {
    say(key, &[]).replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;")
}

#[cfg(test)]
mod tests {
    use super::looks;

    #[test]
    fn names_that_look_alike() {
        for other in ["wolves", "W\u{43e}lves", "WoIves", "W0lves", "Wo\u{301}lves", "\u{ff37}olves", " Wolves ", "\u{1d416}olves"] {
            assert_eq!(looks("Wolves"), looks(other), "{other}");
        }
        assert_ne!(looks("Wolves"), looks("Wolf"));
        assert_ne!(looks("Wolves"), looks("W\u{f6}lves"));
        assert_ne!(looks("\u{412}\u{43e}\u{43b}\u{43a}\u{438}"), looks("Wolves"));
    }
}
