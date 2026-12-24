//! What the engine itself says to players: the engine_ and signin_ lines of the game's messages.txt, in the game's own language.
//! They are read once, at the start; a line that is not there keeps the words written here.
use std::collections::HashMap;
use std::path::Path;
use std::sync::OnceLock;

static WORDS: OnceLock<HashMap<String, String>> = OnceLock::new();

const BUILT_IN: &[(&str, &str)] = &[
    ("engine_went_wrong", "Something went wrong."),
    ("engine_full", "The server is full. Try again later."),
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
