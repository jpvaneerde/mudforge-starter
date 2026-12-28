//! An LPMud-style driver: objects written in LPC, loaded from a mudlib directory.
mod compile;
mod content;
mod kv;
mod store;
mod efun;
mod eval;
mod gc;
mod io;
mod lex;
mod pre;
mod saves;
mod value;

use compile::Program;
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet, VecDeque};
use std::net::IpAddr;
use std::sync::Arc;
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::mpsc::{Receiver, Sender};
use std::time::Instant;
use value::*;

/// How often heart_beat runs: a round of fighting. round_ms in the game's etc/game.txt.
const HEART_MS: u64 = 2000;
/// A wizard's code may take this many percent of the game's time (MUD_WIZARD_SHARE), all wizards together three times that.
/// What it has taken more is waited for: a run of 50 ms means half a second without timers and heartbeats of that wizard.
const WIZARD_SHARE: u64 = 10;
/// This much may be saved up while idle, and so be used at once (ms of waiting, so a tenth of it in running time).
const SAVED_UP_MS: u64 = 3000;
/// Commands of a wizard's code are refused as well when it has to wait longer than this.
const COMMANDS_WAIT_MS: u64 = 5000;
const EVERY_WIZARD: &str = "*";
const MAX_OBJECTS: u64 = 20_000;
/// kept back so that people can still log in when a script has used up the rest
const LOGIN_RESERVE: usize = 500;
/// objects one command may make, and one wizard may own at a time
const MAX_PER_EVENT: usize = 1_000;
const MAX_PER_WIZARD: usize = 2_000;

pub enum Event {
    Connect { id: u64, out: tokio::sync::mpsc::Sender<Vec<u8>>, ip: IpAddr, place: Arc<crate::Place> },
    /// a finished password job: the hash made, or whether the password matched
    Password { id: u64, ob: u64, func: String, result: Result<String, bool> },
    Line { id: u64, line: String },
    Gone { id: u64 },
    /// the client asked for GMCP
    Gmcp { id: u64 },
    /// what the client told us about itself (window size, terminal, MTTS flags, end-of-prompt marks)
    Client { id: u64, info: Vec<(String, String)> },
    /// a MUD list asked for the server's status
    Mssp { id: u64 },
    /// tell everyone the server restarts; the answer says whether anyone was there to hear
    Warn { seconds: u64, heard: Sender<bool> },
    Socket(u64, io::SocketEvent),
    Tick,
    Shutdown,
}

pub(crate) const GMCP: u8 = 201;

struct Conn {
    ob: Ob,
    /// when something was last typed
    heard: u64,
    out: tokio::sync::mpsc::Sender<Vec<u8>>,
    input: Option<(Ob, String, bool, Auth)>,
    ip: IpAddr,
    /// waiting for a password job; lines typed meanwhile are queued
    busy: bool,
    queued: VecDeque<String>,
    buffer: String,
    /// how wide the text may be: 0 not wrapped, -1 as wide as the window of a plain telnet client, -2 as that of any, else so many letters
    wrap: i64,
    /// where on its line the reader's cursor is, for text that comes behind a prompt
    column: usize,
    place: Arc<crate::Place>,
    /// send ANSI styles, or strip them
    colour: bool,
    /// this player's own colours: number of a colour name (style_names) to its codes, empty for plain text
    own_colours: HashMap<usize, String>,
    /// the client takes GMCP messages; the last one of each kind is remembered
    gmcp: bool,
    /// the player object makes up the prompt (query_prompt) instead of a plain "> "
    custom_prompt: bool,
    sent: HashMap<String, String>,
    /// what the client told us about itself: width, height, terminal, mtts, eor
    client: BTreeMap<String, String>,
}

struct CallOut {
    due: u64,
    ob: Ob,
    func: efun::Callback,
    auth: Auth,
    args: Vec<Value>,
    player: Option<Ob>,
}

impl CallOut {
    fn is(&self, name: &str) -> bool {
        matches!(&self.func, efun::Callback::Named(_, n) if &**n == name)
    }
}

pub struct Driver {
    /// what lets someone make the administrator's character from another machine (MUD_ADMIN_CODE, or made up at the start)
    admin_code: String,
    lib: PathBuf,
    admin: String,
    objects: BTreeMap<u64, Ob>,
    names: HashMap<String, Ob>,
    living_names: HashMap<String, Ob>,
    programs: HashMap<String, Rc<Program>>,
    loading: HashSet<String>,
    master: Option<Ob>,
    conns: BTreeMap<u64, Conn>,
    callouts: Vec<CallOut>,
    hearts: BTreeMap<u64, (Ob, Auth)>,
    /// authority carried into the current execution by a delayed call or closure
    inherited: Auth,
    thrown: Option<Value>,
    /// sign-in with outside providers, if configured
    pub auth: Option<Arc<crate::oidc::Oidc>>,
    /// codes by email, if a mail server is configured
    pub mail: Option<Arc<crate::mail::Mailer>>,
    content: Option<content::Content>,
    /// wrong or pending password checks per address, and when the count started
    hashers: Arc<tokio::sync::Semaphore>,
    memory_limit: usize,
    /// how many objects the game may have (MUD_MAX_OBJECTS)
    max_objects: usize,
    /// what one wizard's code may hold, what each holds (bytes, and when that was last measured), and all of them together
    wizard_memory: usize,
    held: std::cell::RefCell<HashMap<String, (usize, u64)>>,
    held_by_all: std::cell::Cell<usize>,
    /// the memory in use when this run began
    used_before: usize,
    leaks_freed: usize,
    collect_later: bool,
    /// the same, asked for while measuring
    collect_soon: std::cell::Cell<bool>,
    /// set while saving, so a full server can still write players to disk
    /// what the last save that did not work said, whether the players know, and when they were told
    save_error: Option<String>,
    save_trouble: Option<u64>,
    /// what the running command saves
    batch: saves::Batch,
    /// the day of the last copy of the saves
    copied: String,
    /// starting up or saving: more memory, cost and time are allowed
    exempt: bool,
    autosave_every: u64,
    next_autosave: u64,
    gc_every: u64,
    next_gc: u64,
    sockets: HashMap<u64, io::Socket>,
    databases: HashMap<u64, io::Database>,
    kv: Option<kv::Kv>,
    /// the record store, opened when first used
    store: Option<store::Store>,
    events: Sender<Event>,
    runtime: tokio::runtime::Handle,
    started: Instant,
    next_id: u64,
    next_heart: u64,
    /// the names of the game's colours, in the order they were first used; text carries the number
    style_names: Vec<String>,
    heart_ms: u64,
    content_dirs: Vec<String>,
    /// per wizard: when its code has waited long enough for the time it took
    free_at: HashMap<String, u64>,
    /// the wizards whose code took part in the run that is going on
    met: Vec<String>,
    wizard_share: u64,
    /// per wizard: when its files were last measured, and how many bytes they are
    kept: HashMap<String, (u64, u64)>,
    next_cleanup: u64,
    next_tell: u64,
    cleanup_after: u64,
    stop: bool,
    // state of the current execution
    now: u64,
    cost: u64,
    /// when the running execution began, and how many charges ago the clock was last read
    began: Instant,
    /// how long this run has waited for the disk
    waited_disk: std::time::Duration,
    clock_ticks: u32,
    timed_out: bool,
    /// longest one execution may take, and the length that gets logged as slow (milliseconds)
    time_limit: u128,
    /// the work one command may do (MUD_COMMAND_WORK)
    most_cost: u64,
    slow_limit: u128,
    /// the last problems, for the administrator's `errors` command (unix seconds, text)
    /// and how often: the same one again is not a line of its own, or one that repeats would push out all the others
    recent_errors: std::collections::VecDeque<(u64, String, u32)>,
    /// when the server started (unix seconds), for MUD lists
    boot_unix: u64,
    stack: Vec<(Ob, Option<Ob>)>,
    /// While one of the game's own files is being set up: where that began on the stack. Whoever was the first to need the file has
    /// no part in what it makes of itself.
    own_since: usize,
    /// milliseconds at the login screen without typing anything
    login_idle: u64,
    /// players to save when the command is over
    save_later: Vec<Ob>,
    /// what the running command has made so far
    made: Vec<Ob>,
    player: Option<Ob>,
    verb: String,
    notify_fail: Option<String>,
}

/// Removes ANSI style sequences (ESC [ ... m).
/// "\x1b[#3:1;31m" is colour number 3 of the game, bold red unless this player chose otherwise. Turned into what a terminal knows.
fn own_styles(text: &str, own: &HashMap<usize, String>) -> String {
    let mut out = String::with_capacity(text.len());
    let mut parts = text.split("\x1b[#");
    out.push_str(parts.next().unwrap_or(""));
    for part in parts {
        let Some((head, rest)) = part.split_once('m') else { continue };
        let (number, usual) = head.split_once(':').unwrap_or((head, ""));
        let codes = number.parse().ok().and_then(|n: usize| own.get(&n)).map_or(usual, |c| c.as_str());
        out.push_str(&format!("\x1b[{}m", if codes.is_empty() { "0" } else { codes }));
        out.push_str(rest);
    }
    out
}

fn strip_styles(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    let mut chars = text.chars();
    while let Some(c) = chars.next() {
        if c == '\x1b' {
            chars.by_ref().find(|c| *c == 'm');
        } else {
            out.push(c);
        }
    }
    out
}

/// Rooms of a map are made on demand from a shared program: "/world/12_34" is a square, "/world/inn_12_34" the inn of a village
/// there. On another map they are "/world/<name>/12_34" and so on, and "/world/<name>/map" is that map itself.
fn map_program(path: &str) -> Option<&'static str> {
    let rest = path.strip_prefix("/world/")?;
    let rest = match rest.split_once('/') {
        Some((name, "map")) if is_map_name(name) => return Some("/std/othermap"),
        Some((name, rest)) if is_map_name(name) => rest,
        Some(_) => return None,
        None => rest,
    };
    match rest.strip_prefix("inn_") {
        Some(at) if is_map_square(at) => Some("/std/overland_inn"),
        None if is_map_square(rest) => Some("/std/overland"),
        _ => None,
    }
}

fn is_map_name(name: &str) -> bool {
    !name.is_empty() && name.len() <= 20 && name.bytes().all(|b| b.is_ascii_lowercase())
}

fn is_map_square(at: &str) -> bool {
    let number = |n: &str| !n.is_empty() && n.len() < 4 && n.bytes().all(|b| b.is_ascii_digit());
    at.split_once('_').is_some_and(|(x, y)| number(x) && number(y))
}

/// "/obj//goblin.c" -> "/obj/goblin". Rejects anything that could leave the mudlib.
fn normalize(path: &str) -> Result<String, String> {
    let path = path.strip_suffix(".c").unwrap_or(path);
    let parts: Vec<&str> = path.split('/').filter(|p| !p.is_empty()).collect();
    let good = |p: &&str| p.chars().all(|c| c.is_ascii_alphanumeric() || c == '_' || c == '-' || c == '.') && !p.starts_with('.');
    if parts.is_empty() || !parts.iter().all(good) {
        return Err(format!("bad path '{path}'"));
    }
    Ok(format!("/{}", parts.join("/")))
}

/// Code under /wizards/<name>/ runs as that wizard, everything else as root.
fn name_is_clone(name: &str) -> bool {
    name.contains('#')
}

fn uid_of(path: &str) -> String {
    match path.strip_prefix("/wizards/") {
        Some(rest) => rest.split('/').next().unwrap_or("nobody").to_string(),
        None => "root".into(),
    }
}

fn admin_code() -> String {
    std::env::var("MUD_ADMIN_CODE").ok().filter(|c| c.len() >= 6).unwrap_or_else(|| {
        let mut bytes = [0u8; 10];
        // without randomness there is no code, and then nobody gets in with one
        if getrandom::fill(&mut bytes).is_err() {
            return String::new();
        }
        bytes.iter().map(|b| b"abcdefghjkmnpqrstuvwxyz23456789"[*b as usize % 31] as char).collect()
    })
}

/// A problem without what differs each time it happens: which copy of an object it was, and how long a slow run took.
fn alike(text: &str) -> String {
    let slow = text.starts_with("slow LPC run");
    let mut out = String::new();
    let mut copy = false;
    for c in text.chars() {
        copy = c == '#' || copy && c.is_ascii_digit();
        if !(c.is_ascii_digit() && (copy || slow)) {
            out.push(c);
        }
    }
    if slow { out.replace(" ( ms of it waiting for Redis or the disk)", "") } else { out }
}

impl Driver {
    pub fn new(lib: PathBuf, admin: String, events: Sender<Event>, runtime: tokio::runtime::Handle) -> Result<Driver, String> {
        let lib = lib.canonicalize().map_err(|e| format!("mudlib {}: {e}", lib.display()))?;
        std::fs::create_dir_all(lib.join("data/players")).map_err(|e| e.to_string())?;
        let cleanup_after = crate::number("MUD_CLEANUP", 900) * 1000;
        let autosave_every = crate::number("MUD_AUTOSAVE", 60).max(1) * 1000;
        let gc_every = crate::number("MUD_GC", 60).max(1) * 1000;
        let memory_limit = crate::number("MUD_MEMORY_MB", 512).clamp(16, 1 << 20) as usize * 1024 * 1024;
        let mut d = Driver {
            admin_code: admin_code(),
            lib, admin, events, runtime, cleanup_after, objects: BTreeMap::new(), names: HashMap::new(), living_names: HashMap::new(),
            programs: HashMap::new(),
            loading: HashSet::new(),
            master: None, conns: BTreeMap::new(), callouts: vec![], hearts: BTreeMap::new(), sockets: HashMap::new(),
            databases: HashMap::new(),
            kv: kv::Kv::from_env(),
            store: None,
            started: Instant::now(),
            next_id: 0, style_names: vec![],
            next_heart: HEART_MS,
            heart_ms: HEART_MS,
            content_dirs: vec![], free_at: HashMap::new(), met: vec![],
            wizard_share: crate::number("MUD_WIZARD_SHARE", WIZARD_SHARE).clamp(1, 100),
            kept: HashMap::new(), next_cleanup: 0, next_tell: 0, stop: false, now: 0, cost: 0,
            began: Instant::now(),
            waited_disk: Default::default(), clock_ticks: 0, timed_out: false,
            most_cost: crate::number("MUD_COMMAND_WORK", eval::MAX_COST).clamp(100_000, 1_000_000_000),
            time_limit: crate::number("MUD_LPC_MS", 1000) as u128,
            slow_limit: crate::number("MUD_SLOW_MS", 100) as u128,
            recent_errors: Default::default(),
            boot_unix: store::now_ms() / 1000,
            inherited: Default::default(), thrown: None, auth: None, mail: None, content: None,
            hashers: Arc::new(tokio::sync::Semaphore::new(2)),
            memory_limit,
            max_objects: crate::number("MUD_MAX_OBJECTS", MAX_OBJECTS).clamp(2_000, 10_000_000) as usize,
            wizard_memory: crate::number("MUD_WIZARD_MEMORY_MB", ((memory_limit as u64 / 8) >> 20).max(4)).max(1) as usize * 1024 * 1024,
            held: Default::default(), held_by_all: Default::default(), used_before: 0, leaks_freed: 0, collect_later: false,
            collect_soon: Default::default(), exempt: false, save_error: None, save_trouble: None, batch: Default::default(), copied: String::new(),
            autosave_every,
            next_autosave: autosave_every,
            gc_every,
            next_gc: gc_every,
            login_idle: crate::number("MUD_LOGIN_IDLE", 120) * 1000,
            stack: vec![], own_since: 0, save_later: vec![], made: vec![], player: None, verb: String::new(), notify_fail: None,
        };
        d.finish_saves();
        d.content = content::Content::from_env(&d.lib);
        d.content_at_start();
        d.content_dirs = Self::content_dirs(&d.lib);
        d.heart_ms = Self::setting(&d.lib, "round_ms").and_then(|v| v.trim().parse().ok()).unwrap_or(HEART_MS).clamp(100, 60_000);
        d.master = Some(d.load_object("/master")?);
        // a copy from before this version of the game touches anything
        d.copy_saves(true);
        // the master starts the daemons that run on their own
        if let Some(master) = d.master.clone() {
            d.exempt = true;
            d.start(&master, "boot", vec![], None);
            d.exempt = false;
        }
        d.settle(true);
        d.copy_to_redis();
        Ok(d)
    }

    /// The daily copy of the saves; while the game runs it is made beside it.
    fn copy_saves(&mut self, at_once: bool) {
        let today = efun::stamp(store::now_ms() / 1000)[..10].to_string();
        if self.copied == today {
            return;
        }
        // a new world has nothing to keep yet: look again after the next autosave
        if std::fs::read_dir(self.lib.join("data/players")).map_or(0, |d| d.count()) == 0 {
            return;
        }
        self.copied = today.clone();
        let lib = self.lib.clone();
        let built = Self::setting(&lib, "built_dir").unwrap_or_else(|| "/area/built".into()).trim_matches('/').to_string();
        let work = move || crate::backup::daily(&lib, &today, &built);
        if at_once { work() } else { drop(std::thread::spawn(work)) }
    }

    /// Players and the administrator hear it when saving fails, again every five minutes, and when it works again.
    fn tell_of_saving(&mut self, tried: bool) {
        let copy = crate::backup::TROUBLE.lock().ok().and_then(|mut t| t.take());
        let Some(master) = self.master.clone() else { return };
        if let Some(text) = copy {
            self.note_error(text.clone());
            self.start(&master, "save_trouble", vec![Value::str(text), Value::Int(1)], None);
        }
        match self.save_error.take() {
            Some(text) if self.save_trouble.is_none_or(|told| self.now >= told + 300_000) => {
                self.save_trouble = Some(self.now);
                self.start(&master, "save_trouble", vec![Value::str(text), Value::Int(0)], None);
            }
            None if tried && self.save_trouble.is_some() => {
                self.save_trouble = None;
                self.start(&master, "save_trouble", vec![Value::Int(0), Value::Int(0)], None);
            }
            _ => {}
        }
    }

    pub fn run(mut self, rx: Receiver<Event>) {
        let mut crashes: VecDeque<u64> = VecDeque::new();
        for event in rx {
            self.now = self.started.elapsed().as_millis() as u64;
            // a bug in the engine ends one command, not the game
            let outcome = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| self.handle(event)));
            match outcome {
                Ok(true) => {}
                Ok(false) => break,
                Err(_) => {
                    eprintln!("engine error: the command was dropped");
                    self.note_error("engine error: a command was dropped".to_string());
                    self.stack.clear();
                    self.made.clear();
                    self.save_later.clear();
                    self.exempt = false;
                    crashes.push_back(self.now);
                    while crashes.front().is_some_and(|t| self.now - t > 60_000) {
                        crashes.pop_front();
                    }
                    // not a one-off: save and let the supervisor start afresh
                    if crashes.len() > 20 {
                        eprintln!("engine error: too many in a minute, restarting");
                        break;
                    }
                }
            }
        }
        self.save_all();
        self.settle(true);
        self.copy_to_redis();
    }

    /// One event. false when the game should stop.
    fn handle(&mut self, event: Event) -> bool {
        {
            match event {
                Event::Connect { id, out, ip, place } => self.connect(id, out, ip, place),
                Event::Password { id, ob, func, result } => self.password_done(id, ob, &func, result),
                Event::Line { id, line } => self.line(id, &line),
                Event::Gone { id } => self.gone(id),
                Event::Client { id, info } => {
                    if let Some(c) = self.conns.get_mut(&id) {
                        for (k, v) in info {
                            // the first name a client gives is its own (MUDLET), later ones the terminal
                            let k = if k == "terminal" && !c.client.contains_key("client") { "client".to_string() } else { k };
                            if c.client.len() < 16 {
                                c.client.insert(k, v);
                            }
                        }
                    }
                }
                Event::Mssp { id } => self.mssp(id),
                Event::Gmcp { id } => {
                    if let Some(c) = self.conns.get_mut(&id) {
                        c.gmcp = true;
                        let ob = c.ob.clone();
                        self.start(&ob, "gmcp_ready", vec![], None);
                    }
                }
                Event::Warn { seconds, heard } => {
                    let text = format!("\n{}\n", crate::words::say("engine_restarts", &[&seconds.to_string()]));
                    for c in self.conns.values_mut() {
                        c.buffer.push_str(&text);
                    }
                    heard.send(!self.conns.is_empty()).ok();
                }
                Event::Socket(id, e) => self.socket_event(id, e),
                Event::Tick => {
                    let t = Instant::now();
                    // a mistake in the settings of the server, or a file that is not UTF-8
                    for what in crate::TROUBLE.lock().map(|mut t| std::mem::take(&mut *t)).unwrap_or_default() {
                        self.note_error(what);
                    }
                    self.tick();
                    self.publish_metrics(t.elapsed().as_millis() as u64);
                }
                Event::Shutdown => return false,
            }
            self.save_requested();
            self.settle(false);
            self.flush();
            self.copy_to_redis();
            if std::mem::take(&mut self.collect_later) | self.collect_soon.take() || crate::memory::used() > self.memory_limit && self.now >= self.next_gc.saturating_sub(self.gc_every) + 5000 {
                self.collect();
                self.next_gc = self.now + self.gc_every;
            }
            if self.stop {
                return false;
            }
        }
        true
    }

    fn save_requested(&mut self) {
        let wanted = std::mem::take(&mut self.save_later);
        if wanted.is_empty() {
            return;
        }
        self.exempt = true;
        for ob in wanted.into_iter().filter(|o| !o.dead.get()) {
            self.start(&ob, "save_me", vec![], Some(ob.clone()));
        }
        self.exempt = false;
    }

    fn save_all(&mut self) {
        let users: Vec<Ob> = self.conns.values().map(|c| c.ob.clone()).collect();
        self.exempt = true;
        for ob in users {
            self.start(&ob, "save_me", vec![], Some(ob.clone()));
        }
        // and what the systems keep in memory between two saves (sync() in a daemon)
        if let Some(master) = self.master.clone() {
            self.start(&master, "save_systems", vec![], None);
        }
        self.exempt = false;
    }

    /// Entry point for a new execution: fresh budget, errors are logged and reported.
    fn start(&mut self, ob: &Ob, func: &str, args: Vec<Value>, player: Option<Ob>) -> Option<Value> {
        self.begin(player.clone(), Default::default());
        let result = self.call(ob, func, args);
        self.finish(result, player)
    }

    fn begin(&mut self, player: Option<Ob>, auth: Auth) {
        self.cost = 0;
        self.began = Instant::now();
        self.waited_disk = Default::default();
        if let Some(kv) = self.kv.as_mut() {
            kv.waited = Default::default();
        }
        self.clock_ticks = 0;
        self.timed_out = false;
        self.made.clear();
        self.met.clear();
        self.used_before = crate::memory::used();
        self.stack.clear();
        self.own_since = 0;
        self.player = player;
        self.inherited = auth;
        self.thrown = None;
    }

    /// counts one execution in the metrics and logs it when slow
    fn record(&mut self, failed: bool) {
        use std::sync::atomic::Ordering::Relaxed;
        use crate::metrics as m;
        self.book_time();
        let ms = self.began.elapsed().as_millis();
        m::COMMANDS.fetch_add(1, Relaxed);
        m::SLOWEST_MS.fetch_max(ms as u64, Relaxed);
        if ms >= self.slow_limit {
            m::SLOW.fetch_add(1, Relaxed);
            let what = self.stack.last().map_or_else(|| "?".to_string(), |(o, _)| o.name.to_string());
            let waited = self.waited().as_millis();
            let waited = if waited * 2 > ms { format!(" ({waited} ms of it waiting for Redis or the disk)") } else { String::new() };
            let text = format!("slow LPC run: {ms} ms{waited}, cost {}, last object {what}", self.cost);
            eprintln!("{text}");
            self.note_error(text);
        }
        if failed {
            m::ERRORS.fetch_add(1, Relaxed);
        }
        if self.timed_out {
            m::TIMEOUTS.fetch_add(1, Relaxed);
        }
    }

    fn finish(&mut self, result: Result<Value, String>, player: Option<Ob>) -> Option<Value> {
        let whose = self.at_work();
        self.record(result.is_err());
        self.inherited = Default::default();
        match result {
            Ok(v) => Some(v),
            Err(e) => {
                // what a failed command made, and left lying nowhere, is not kept
                for ob in std::mem::take(&mut self.made) {
                    if ob.env.borrow().is_none() && ob.conn.get().is_none() && ob.name.contains('#') {
                        self.destruct(&ob);
                    }
                }
                self.report(&e, &whose, player);
                None
            }
        }
    }

    pub(crate) fn note_error(&mut self, text: String) {
        let at = store::now_ms() / 1000;
        let text: String = text.chars().take(300).collect();
        let same = alike(&text);
        let before = self.recent_errors.iter().position(|(_, t, _)| alike(t) == same).and_then(|i| self.recent_errors.remove(i));
        self.recent_errors.push_back((at, text, before.map_or(1, |b| b.2.saturating_add(1))));
        while self.recent_errors.len() > 50 {
            self.recent_errors.pop_front();
        }
    }

    /// The wizards whose code was in this run. To be asked before record(), which closes the books on them.
    fn at_work(&self) -> BTreeSet<String> {
        self.inherited.iter().chain(&self.met).cloned().collect()
    }

    fn report(&mut self, error: &str, whose: &BTreeSet<String>, player: Option<Ob>) {
        // named when the place itself does not say it
        let whose: Vec<&str> = whose.iter().map(|m| &**m).filter(|m| !error.contains(&format!("/wizards/{m}/"))).collect();
        let error = &if whose.is_empty() { error.to_string() } else { format!("{} (code of the wizard {} was at work)", error.lines().next().unwrap_or(""), whose.join(", ")) };
        eprintln!("LPC error: {error}");
        self.note_error(format!("LPC error: {}", error.lines().next().unwrap_or("")));
        if let Some(p) = player {
            // Only the admin sees the details.
            let admin = self.living_names.get(&self.admin).is_some_and(|a| a.id == p.id);
            let msg = if admin { format!("Error: {error}\n") } else { format!("{}\n", crate::words::say("engine_went_wrong", &[])) };
            self.tell(&p, &msg).ok();
        }
    }

    /// Every wizard whose code is responsible for what is running now.
    pub fn authority(&self) -> Auth {
        let mut all: BTreeSet<String> = (*self.inherited).clone();
        all.extend(self.stack.iter().skip(self.own_since).filter(|(o, _)| o.uid != "root").map(|(o, _)| o.uid.clone()));
        Rc::new(all)
    }

    /// Before a wizard's code writes this many bytes: is there room left in what it may keep (MUD_WIZARD_MB)?
    pub fn room_to_write(&mut self, bytes: usize) -> Result<(), String> {
        // a file or folder takes room even when it is empty
        const EACH: u64 = 512;
        fn size(dir: &std::path::Path) -> u64 {
            std::fs::read_dir(dir).into_iter().flatten().flatten().map(|e| EACH + match e.metadata() {
                Ok(m) if m.is_dir() => size(&e.path()),
                Ok(m) => m.len(),
                Err(_) => 0,
            }).sum()
        }
        let most = crate::number("MUD_WIZARD_MB", 20) * 1024 * 1024;
        let more = bytes as u64 + EACH;
        for who in self.authority().iter() {
            let (at, mut used) = self.kept.get(who).copied().unwrap_or((0, 0));
            let age = self.now.saturating_sub(at);
            if !self.kept.contains_key(who) || age > 60_000 || used + more > most && age > 1000 {
                let stored = self.store.as_ref().map_or(0, |s| s.size(&format!("{who}/")));
                used = size(&self.lib.join("wizards").join(who)) + stored;
                self.kept.insert(who.clone(), (self.now, used));
            }
            if used + more > most {
                return Err(format!("no room left: {who} may keep {} MB", most / 1024 / 1024));
            }
            if let Some(k) = self.kept.get_mut(who) {
                k.1 += more;
            }
        }
        Ok(())
    }

    /// Would this take something real out of a player's hands or bags? Not even in a wizard's own rooms: what visitors bring stays theirs.
    pub fn takes_from_player(&self, ob: &Ob) -> bool {
        let auth = self.authority();
        let real = |uid: &String| *ob.maker.borrow() != *uid && ob.uid != *uid;
        if !auth.iter().any(real) {
            return false;
        }
        let mut at = ob.env.borrow().clone();
        for _ in 0..50 {
            let Some(holder) = at else { break };
            if let Some((name, _)) = self.living_names.iter().find(|(_, p)| p.id == holder.id) {
                return auth.iter().any(|uid| real(uid) && uid != name);
            }
            at = holder.env.borrow().clone();
        }
        false
    }

    /// The room an object is finally in (itself when it is in nothing).
    fn outermost(ob: &Ob) -> Ob {
        let mut at = ob.clone();
        for _ in 0..50 {
            let up = at.env.borrow().clone();
            match up {
                Some(u) => at = u,
                None => break,
            }
        }
        at
    }

    /// The wizard sandbox. Code a wizard is responsible for may change an object only when it is the
    /// wizard's own (by program or maker), the wizard's own character, or something in the wizard's own rooms.
    pub fn may_touch(&self, ob: &Ob) -> bool {
        let auth = self.authority();
        auth.iter().all(|uid| {
            *ob.maker.borrow() == *uid
                || ob.uid == *uid
                || self.living_names.get(uid).is_some_and(|me| me.id == ob.id)
                || Self::outermost(ob).name.starts_with(&format!("/wizards/{uid}/"))
        })
    }

    /// What the sandbox protects from calls by wizard code: the game's things out in the world
    /// (players, monsters, items, rooms). Daemons and other services guard themselves.
    fn in_world(ob: &Ob) -> bool {
        // whatever is built on /std/object has a short(): rooms wherever they are kept, squares of the map, houses, things, creatures
        ob.uid == "root" && (ob.env.borrow().is_some() || ob.name.starts_with("/room/") || ob.program.funcs.contains_key("short"))
    }

    /// Is this a file of the game's world: under /room, or one of the folders of content_dirs in game.txt?
    fn is_content(&self, path: &str) -> bool {
        path.starts_with("/room/") || self.content_dirs.iter().any(|d| path.strip_prefix(d.as_str()).is_some_and(|p| p.starts_with('/')))
    }

    /// The folders the world is written in: content_dirs in game.txt, "/area" when it says nothing.
    pub fn content_dirs(lib: &std::path::Path) -> Vec<String> {
        let dirs = Self::setting(lib, "content_dirs").unwrap_or_else(|| "/area".into());
        dirs.split(',').map(|d| format!("/{}", d.trim().trim_matches('/'))).filter(|d| d.len() > 1).collect()
    }

    /// How long (ms) the code of these wizards still has to wait for its turn.
    fn waits(&self, auth: &Auth) -> u64 {
        let every = (!auth.is_empty()).then_some(EVERY_WIZARD);
        auth.iter().map(String::as_str).chain(every).filter_map(|who| self.free_at.get(who)).map(|at| at.saturating_sub(self.now)).max().unwrap_or(0)
    }

    /// Books the time of the run that just ended on the wizards whose code was in it.
    fn book_time(&mut self) {
        let mut who: BTreeSet<String> = (*self.inherited).clone();
        who.extend(self.met.drain(..));
        if who.is_empty() {
            return;
        }
        self.book_memory(&who);
        self.book(who, self.began.elapsed().as_micros() as u64);
    }

    /// These wizards' code took this long (in microseconds), and has to wait in proportion.
    fn book(&mut self, mut who: BTreeSet<String>, took: u64) {
        who.insert(EVERY_WIZARD.into());
        for name in who {
            let share = if name == EVERY_WIZARD { (3 * self.wizard_share).min(100) } else { self.wizard_share };
            let now = self.now;
            let at = self.free_at.entry(name.clone()).or_insert(0);
            let before = at.saturating_sub(now);
            *at = ((*at).max(now.saturating_sub(SAVED_UP_MS)) * 1000 + took * 100 / share).div_ceil(1000).min(now + 60_000);
            if before < COMMANDS_WAIT_MS && *at >= now + COMMANDS_WAIT_MS && name != EVERY_WIZARD {
                let text = format!("the code of {name} takes more than its share of the time and has to wait");
                eprintln!("{text}");
                self.note_error(text);
            }
        }
    }

    /// Functions that only look, which wizard code may always call.
    fn looks_only(name: &str) -> bool {
        name.starts_with("query_") || name.starts_with("is_") || matches!(name, "id" | "short" | "long")
    }

    /// The check call_other makes before running a function in another object.
    pub fn sandbox_call(&self, caller: &Ob, ob: &Ob, name: &str) -> Result<(), String> {
        // what sets a thing of the game up is run once, by the engine
        if matches!(name, "create" | "after_create") && caller.id != ob.id && *ob.maker.borrow() == "root" && ob.uid == "root" {
            return Err(format!("permission denied: {name}() in {} from wizard code", ob.name));
        }
        if caller.id == ob.id || Self::looks_only(name) || !Self::in_world(ob) {
            return Ok(());
        }
        // In a wizard's own rooms its code may act on whoever is there (fight, heal), but a thing of the game's stays as it is, also
        // in someone's hands: it would keep the change outside. The game's own code (a blow that wears out armour) goes on as usual.
        let changes_a_thing = caller.uid != "root" && !ob.living.get() && !self.authority().contains(&*ob.maker.borrow());
        if self.may_touch(ob) && !changes_a_thing {
            return Ok(());
        }
        Err(format!("permission denied: {}() in {} from wizard code outside its own rooms", name, ob.name))
    }

    pub fn unshadow(&mut self, shadow: &Ob) {
        if let Some(target) = shadow.shadowing.borrow_mut().take() {
            target.shadows.borrow_mut().retain(|s| s.id != shadow.id);
        }
    }

    // ---------- objects ----------

    fn program(&mut self, path: &str) -> Result<Rc<Program>, String> {
        let path = normalize(path)?;
        // the overland map: "/world/12_34" is a square of the grid; every square shares one program,
        // which reads its own coordinates from its name
        let path = match map_program(&path) { Some(shared) => shared.to_string(), None => path };
        if let Some(p) = self.programs.get(&path) {
            return Ok(p.clone());
        }
        if !self.loading.insert(path.clone()) || self.loading.len() > 16 {
            self.loading.remove(&path);
            return Err(format!("inherit loop or chain too deep at {path}"));
        }
        let result = self.compile_file(&path);
        self.loading.remove(&path);
        let program = Rc::new(result?);
        self.programs.insert(path, program.clone());
        Ok(program)
    }

    /// The game's own version of a file, "/game/std/room.c" for "/std/room.c", if there is one; else the path itself.
    pub fn own(&self, path: &str) -> String {
        let mine = format!("/game{path}");
        let taken = path.starts_with("/game/") || path.starts_with("/wizards/") || path.starts_with("/data/");
        if !taken && self.lib.join(&mine[1..]).is_file() { mine } else { path.to_string() }
    }

    /// The same for the files that are taken whole, help pages and maps (tables are merged row by row, by /daemon/data_d).
    pub fn own_page(&self, path: &str) -> String {
        let page = path.starts_with("/help/") || path.starts_with("/map/") || path.starts_with("/systems/") && path.contains("/help/");
        if page && !path.contains("..") { self.own(path) } else { path.to_string() }
    }

    /// A line of the game's settings (etc/game.txt, or the game's own game/etc/game.txt).
    pub fn setting(lib: &std::path::Path, key: &str) -> Option<String> {
        Self::value_in(lib, "game.txt", key)
    }

    /// The value of a key in a key|value file; the game's own version of the file comes first. A note after # is left out.
    fn value_in(lib: &std::path::Path, file: &str, key: &str) -> Option<String> {
        ["game/etc", "etc"].iter().find_map(|dir| {
            let text = crate::words::read_text(&lib.join(dir).join(file)).ok()?;
            let line = text.lines().filter_map(|l| l.split_once('|')).rfind(|(k, _)| *k == key)?.1;
            Some(line.split(" #").next().unwrap_or("").trim().to_string()).filter(|v| !v.is_empty())
        })
    }

    fn compile_file(&mut self, path: &str) -> Result<Program, String> {
        // a game's own version in /game wins; "/core/std/room" is always the starter's (for a file that builds on it)
        let file = match path.strip_prefix("/core/") {
            Some(rest) => self.resolve(&format!("/{rest}.c"))?,
            None => self.resolve(&self.own(&format!("{path}.c")))?,
        };
        let src = crate::words::read_text(&file).map_err(|_| format!("cannot load {path}"))?;
        let before = crate::memory::used();
        let program = compile::compile(&src, path, self).map_err(|e| format!("{path}: {e}"))?;
        program.bytes.set(crate::memory::used().saturating_sub(before));
        Ok(program)
    }

    fn create(&mut self, name: String, program: Rc<Program>) -> Result<Ob, String> {
        self.check_memory()?;
        // whoever is signing in may use the reserve: the login object that the master makes, and the character with what it carries
        let logging_in = self.stack.last().is_some_and(|(o, _)| o.name == "/master") || self.stack.iter().any(|(o, _)| o.name.starts_with("/obj/login#"));
        if self.objects.len() >= self.max_objects - if logging_in { 0 } else { LOGIN_RESERVE } {
            return Err("too many objects".into());
        }
        if self.made.len() >= MAX_PER_EVENT {
            return Err("too many objects made by one command".into());
        }
        // The wizard whose code makes it; and what a player is given in a wizard's room (gathered, bought) is that wizard's too. The
        // game's own files, as loaded and not copied, are always the game's, whoever was the first to need them.
        let maker = if !name_is_clone(&name) && uid_of(&name) == "root" {
            None
        } else {
            self.authority().iter().next().cloned().or_else(|| {
                let place = Self::outermost(&self.stack.last()?.0).name.to_string();
                place.strip_prefix("/wizards/")?.split_once('/').map(|(who, _)| who.to_string())
            })
        }
        .unwrap_or_else(|| "root".into());
        if maker != "root" && self.objects.values().filter(|o| *o.maker.borrow() == maker).count() >= MAX_PER_WIZARD {
            return Err(format!("too many objects belong to {maker}"));
        }
        // Places of the game that a wizard's code was the first to need stay the game's, but it cannot fill the game with them: as many as it
        // may own, until those that nobody visits are cleared away.
        let brought_by = if maker == "root" { self.authority().iter().next().cloned().unwrap_or_default() } else { String::new() };
        if !brought_by.is_empty() && self.objects.values().filter(|o| o.brought_by == brought_by).count() >= MAX_PER_WIZARD {
            return Err(format!("the code of {brought_by} has loaded too much of the game"));
        }
        self.next_id += 1;
        let ob = Rc::new(Object {
            id: self.next_id,
            uid: uid_of(&name),
            maker: std::cell::RefCell::new(maker),
            brought_by,
            name,
            program,
            vars: Default::default(),
            env: Default::default(),
            inv: Default::default(),
            actions: Default::default(),
            living: Default::default(),
            heart: Default::default(),
            dead: Default::default(),
            shadows: Default::default(),
            shadowing: Default::default(),
            last_used: self.now.into(),
            conn: Default::default(),
        });
        self.objects.insert(ob.id, ob.clone());
        if name_is_clone(&ob.name) {
            self.made.push(ob.clone());
        }
        for g in ob.program.globals.clone() {
            ob.vars.borrow_mut().insert(g.name.clone(), Value::Int(0));
        }
        let before = (self.own_since, self.inherited.clone());
        if ob.uid == "root" && !name_is_clone(&ob.name) {
            (self.own_since, self.inherited) = (self.stack.len(), Default::default());
        }
        let built = self.initialise(&ob);
        (self.own_since, self.inherited) = before;
        if let Err(e) = built {
            self.destruct(&ob);
            return Err(e);
        }
        Ok(ob)
    }

    /// Runs variable initialisers and create().
    fn initialise(&mut self, ob: &Ob) -> Result<(), String> {
        // On the stack while initialisers run, so security checks see this object.
        self.stack.push((ob.clone(), None));
        let ready = self.initialise_variables(ob);
        self.stack.pop();
        ready?;
        self.call(ob, "create", vec![])?;
        // a second step for what create() cannot do in objects that never call ::create (rooms with built stock)
        self.call(ob, "after_create", vec![])?;
        Ok(())
    }

    fn initialise_variables(&mut self, ob: &Ob) -> Result<(), String> {
        for g in &ob.program.globals {
            self.charge(1)?;
            if let Some(init) = &g.init {
                let mut frame = self.frame_for(ob);
                let v = self.eval(init, &mut frame)?;
                ob.vars.borrow_mut().insert(g.name.clone(), v);
            }
        }
        Ok(())
    }

    pub fn load_object(&mut self, path: &str) -> Result<Ob, String> {
        // "/obj/goblin#4" can only be found, never loaded.
        if let Some(o) = self.names.get(path) {
            return Ok(o.clone());
        }
        let path = normalize(path)?;
        if let Some(o) = self.names.get(&path) {
            return Ok(o.clone());
        }
        // only something to inherit from: a second copy of a daemon would write over the real one's data
        if path.starts_with("/core/") || path.starts_with("/game/") {
            return Err(format!("{path} cannot be loaded by that name; leave out the first part"));
        }
        let program = self.program(&path)?;
        let ob = self.create(path.clone(), program)?;
        if !ob.dead.get() {
            self.names.insert(path, ob.clone());
        }
        Ok(ob)
    }

    pub fn clone_object(&mut self, path: &str) -> Result<Ob, String> {
        // Wizard code may copy the game's world things (items, monsters, rooms) but not its services:
        // a second copy of a daemon would run as the game and could write over the real one's data.
        let clean = normalize(path)?;
        if uid_of(&clean) == "root" && !self.is_content(&clean) && !self.authority().is_empty() {
            return Err(format!("permission denied: wizard code may not copy {clean}"));
        }
        let blueprint = self.load_object(path)?;
        let name = format!("{}#{}", normalize(path)?, self.next_id + 1);
        let ob = self.create(name.clone(), blueprint.program.clone())?;
        if !ob.dead.get() {
            self.names.insert(name, ob.clone());
        }
        Ok(ob)
    }

    /// Forgets compiled code so the next load reads the file again. Existing clones keep the old code.
    pub fn update(&mut self, path: &str) -> Result<(), String> {
        let path = normalize(path)?;
        let old = self.names.get(&path).cloned();
        let cache = std::mem::take(&mut self.programs);
        // Compile first, so a typo leaves the running object alone.
        if let Err(e) = self.program(&path) {
            self.programs = cache;
            return Err(e);
        }
        if let Some(ob) = old {
            if self.master.as_ref().is_some_and(|m| m.id == ob.id) {
                self.names.remove(&path);
                match self.load_object(&path) {
                    Ok(new) => self.master = Some(new),
                    Err(e) => {
                        self.names.insert(path, ob);
                        return Err(e);
                    }
                }
            } else {
                let inside = ob.inv.borrow().clone();
                self.names.remove(&path);
                // one that does not start leaves the old one where it is, too
                let new = match self.load_object(&path) {
                    Ok(new) => new,
                    Err(e) => {
                        self.names.insert(path, ob);
                        return Err(e);
                    }
                };
                for item in inside {
                    self.move_object(&item, &new)?;
                }
                let env = ob.env.borrow().clone();
                if let Some(env) = env {
                    self.move_object(&new, &env)?;
                }
                self.destruct(&ob);
            }
        }
        Ok(())
    }

    pub fn destruct(&mut self, ob: &Ob) {
        if ob.dead.replace(true) {
            return;
        }
        self.unshadow(ob);
        let shadows: Vec<Ob> = ob.shadows.borrow_mut().drain(..).collect();
        for s in shadows {
            *s.shadowing.borrow_mut() = None;
        }
        let env = ob.env.borrow_mut().take();
        if let Some(env) = &env {
            env.inv.borrow_mut().retain(|o| o.id != ob.id);
        }
        // Players inside are moved out; anything else goes with its container.
        let inside: Vec<Ob> = ob.inv.borrow_mut().drain(..).collect();
        for item in inside {
            *item.env.borrow_mut() = None;
            match &env {
                Some(env) if item.conn.get().is_some() => {
                    *item.env.borrow_mut() = Some(env.clone());
                    env.inv.borrow_mut().push(item);
                }
                _ if item.conn.get().is_some() => {}
                _ => self.destruct(&item),
            }
        }
        if let Some(id) = ob.conn.take()
            && let Some(mut c) = self.conns.remove(&id) {
                flush_conn(&mut c);
            }
        ob.actions.borrow_mut().clear();
        ob.vars.borrow_mut().values_mut().for_each(|v| *v = Value::Int(0));
        self.objects.remove(&ob.id);
        self.hearts.remove(&ob.id);
        if self.names.get(&ob.name).is_some_and(|o| o.id == ob.id) {
            self.names.remove(&ob.name);
        }
        self.living_names.retain(|_, o| o.id != ob.id);
        self.callouts.retain(|c| c.ob.id != ob.id);
    }

    // ---------- containment and commands ----------

    pub fn move_object(&mut self, ob: &Ob, dest: &Ob) -> Result<(), String> {
        let mut up = Some(dest.clone());
        for _ in 0..100 {
            match up {
                Some(o) if o.id == ob.id => return Err("cannot put an object inside itself".into()),
                Some(o) => up = o.env.borrow().clone(),
                None => break,
            }
        }
        // (before it leaves where it is, or it would be nowhere; and a heap of things keeps nobody out)
        let here = ob.env.borrow().as_ref().is_some_and(|e| e.id == dest.id);
        if !here && dest.inv.borrow().len() >= if ob.living.get() { 2000 } else { 1000 } {
            return Err("that container is full".into());
        }
        if let Some(old) = ob.env.borrow_mut().take() {
            old.inv.borrow_mut().retain(|o| o.id != ob.id);
        }
        dest.inv.borrow_mut().insert(0, ob.clone());
        *ob.env.borrow_mut() = Some(dest.clone());
        for living in self.objects.values().filter(|l| l.living.get() && l.id != ob.id) {
            living.actions.borrow_mut().retain(|a| a.owner.id != ob.id);
        }
        self.prune_actions();

        // init() lets objects offer commands to whoever is now near them.
        let others: Vec<Ob> = dest.inv.borrow().iter().filter(|o| o.id != ob.id).cloned().collect();
        let mut greet = vec![];
        if ob.living.get() {
            greet.push((dest.clone(), ob.clone()));
        }
        if dest.living.get() {
            greet.push((ob.clone(), dest.clone()));
        }
        for other in others {
            if ob.living.get() {
                greet.push((other.clone(), ob.clone()));
            }
            if other.living.get() {
                greet.push((ob.clone(), other));
            }
        }
        for (object, living) in greet {
            // An earlier init() may have moved or destroyed something.
            if object.dead.get() || living.dead.get() || !near(&living, &object) {
                continue;
            }
            let before = self.player.replace(living);
            let result = self.call(&object, "init", vec![]);
            self.player = before;
            result?;
        }
        Ok(())
    }

    fn prune_actions(&mut self) {
        for ob in self.objects.values() {
            if ob.living.get() {
                ob.actions.borrow_mut().retain(|a| !a.owner.dead.get() && near(ob, &a.owner));
            }
        }
    }

    pub fn add_action(&mut self, player: &Ob, owner: &Ob, verb: &str, func: &str) -> Result<(), String> {
        if !player.living.get() {
            return Ok(());
        }
        let mut actions = player.actions.borrow_mut();
        let verb = verb.to_lowercase();
        actions.retain(|a| !(a.owner.id == owner.id && a.verb == verb));
        if actions.len() >= 400 {
            return Err("too many commands".into());
        }
        let auth = self.authority();
        actions.push(Rc::new(Action { auth, verb, func: func.into(), owner: owner.clone() }));
        Ok(())
    }

    /// What a typed line stands for: the player object may turn a shortcut of its own into one or more commands (expand_line).
    fn expand(&mut self, player: &Ob, line: &str) -> Vec<String> {
        if line.is_empty() || !player.program.funcs.contains_key("expand_line") {
            return vec![line.to_string()];
        }
        self.begin(Some(player.clone()), Default::default());
        match self.call(player, "expand_line", vec![Value::str(line)]) {
            Ok(Value::Array(list)) => list.borrow().iter().filter_map(|v| match v { Value::Str(s) => Some(s.to_string()), _ => None }).take(10).collect(),
            _ => vec![line.to_string()],
        }
    }

    fn command(&mut self, player: &Ob, line: &str) -> Result<(), String> {
        let (verb, rest) = line.split_once(' ').unwrap_or((line, ""));
        let rest = rest.trim();
        // the player object may turn the word typed into the command's own name (aliases and renamed commands)
        let mut named = None;
        if !verb.is_empty() && player.program.funcs.contains_key("command_word")
            && let Value::Str(word) = self.call(player, "command_word", vec![Value::str(verb)])? {
                named = Some(word.to_string());
            }
        let typed = verb.to_lowercase();
        let verb = named.as_deref().unwrap_or(verb);
        self.notify_fail = None;
        // a thing that is used with this word comes first ("read scroll", "pull lever"): the player object knows which are here
        if !rest.is_empty() && verb != "-" && player.program.funcs.contains_key("use_word") {
            self.verb = typed.as_str().into();
            if self.call(player, "use_word", vec![Value::str(typed.as_str()), Value::str(rest), Value::str(verb)])?.truthy() {
                return Ok(());
            }
        }
        // a thing that has a command of this very name comes before the word's other meaning ("read" is also a word for look)
        let theirs = |a: &&Rc<Action>| verb != "-" && typed != verb && a.verb == typed && a.owner.id != player.id;
        let actions = player.actions.borrow();
        let matching: Vec<Rc<Action>> = actions.iter().rev().filter(theirs).chain(actions.iter().rev().filter(|a| a.verb == verb)).cloned().collect();
        drop(actions);
        for action in matching {
            self.verb = action.verb.clone();
            if action.owner.dead.get() || !near(player, &action.owner) {
                continue;
            }
            // a wizard's thing does not come between a player and the game's own commands outside the wizards' rooms (say, tell, north...)
            if !action.auth.is_empty()
                && player.program.funcs.contains_key("lets_command")
                && !self.call(player, "lets_command", vec![Value::str(action.verb.as_str())])?.truthy()
            {
                continue;
            }
            if self.waits(&action.auth) > COMMANDS_WAIT_MS {
                let text = format!("{}\n", crate::words::say("engine_wait", &[]));
                return self.tell(player, &text);
            }
            let arg = if rest.is_empty() { Value::Int(0) } else { Value::str(rest) };
            self.inherited = action.auth.clone();
            let handled = self.call(&action.owner, &action.func, vec![arg])?.truthy();
            self.inherited = Default::default();
            if handled {
                return Ok(());
            }
        }
        self.verb = verb.to_string();
        // nothing took it: the player object may know it anyway (socials, for one, are not one command each)
        if !verb.is_empty() && self.notify_fail.is_none() && player.program.funcs.contains_key("unknown_command") {
            let arg = if rest.is_empty() { Value::Int(0) } else { Value::str(rest) };
            if self.call(player, "unknown_command", vec![Value::str(verb), arg])?.truthy() {
                return Ok(());
            }
        }
        if !verb.is_empty() {
            let msg = self.notify_fail.take().unwrap_or_else(|| format!("{}\n", crate::words::say("engine_what", &[])));
            self.tell(player, &msg)?;
        }
        Ok(())
    }

    // ---------- connections ----------

    fn tell(&mut self, ob: &Ob, text: &str) -> Result<(), String> {
        match ob.conn.get().and_then(|id| self.conns.get_mut(&id)) {
            Some(c) => {
                if c.buffer.len() + text.len() <= 4 * MAX_STR {
                    if c.colour {
                        c.buffer.push_str(&own_styles(text, &c.own_colours));
                    } else {
                        c.buffer.push_str(&strip_styles(text));
                    }
                }
                Ok(())
            }
            None => self.call(ob, "catch_tell", vec![Value::str(text)]).map(|_| ()),
        }
    }

    /// Text to someone. When a wizard's code is behind it, directly or through one of the game's own services, and that wizard has
    /// nothing in the place where the reader is, each line says whose it is, so that it cannot pass for the game's own.
    fn tell_from(&mut self, from: &Ob, ob: &Ob, text: &str) -> Result<(), String> {
        let auth = self.authority();
        let far = if ob.conn.get().is_none() { None } else { auth.iter().find(|uid| self.is_far(uid, from, ob)).cloned() };
        let Some(uid) = far else { return self.tell(ob, text) };
        let marked: Vec<String> = text.split('\n').map(|l| if l.trim().is_empty() { l.to_string() } else { format!("[wizard {uid}] {l}") }).collect();
        self.tell(ob, &marked.join("\n"))
    }

    /// Is this player somewhere that has nothing to do with the wizard whose code is running?
    fn is_far(&self, uid: &str, from: &Ob, ob: &Ob) -> bool {
        let place = Self::outermost(ob);
        let here = |o: &Ob| o.uid == uid && Self::outermost(o).id == place.id;
        self.living_names.get(uid).is_none_or(|me| me.id != ob.id)
            && !place.name.starts_with(&format!("/wizards/{uid}/"))
            && !here(from)
            && !self.stack.iter().any(|(o, _)| here(o))
    }

    fn flush(&mut self) {
        // whatever just printed something may also have changed health, mana or room
        let watching: Vec<Ob> = self.conns.values().filter(|c| c.gmcp && !c.buffer.is_empty()).map(|c| c.ob.clone()).collect();
        for ob in watching {
            self.start(&ob, "gmcp_report", vec![], None);
        }
        for c in self.conns.values_mut() {
            flush_conn(c);
        }
    }

    fn connect(&mut self, id: u64, out: tokio::sync::mpsc::Sender<Vec<u8>>, ip: IpAddr, place: Arc<crate::Place>) {
        if crate::memory::used() > self.memory_limit {
            out.try_send(format!("{}\r\n", crate::words::say("engine_full", &[])).into_bytes()).ok();
            return;
        }
        let Some(master) = self.master.clone() else { return };
        let Some(Value::Object(ob)) = self.start(&master, "connect", vec![], None) else { return };
        ob.conn.set(Some(id));
        let conn = Conn { heard: self.now, ob: ob.clone(), out, input: None, buffer: String::new(), ip, busy: false, queued: VecDeque::new(), wrap: 0, column: 0, place, colour: true, own_colours: HashMap::new(), gmcp: false, custom_prompt: false, sent: HashMap::new(), client: BTreeMap::new() };
        let mut conn = conn;
        conn.out.try_send(vec![255, 251, GMCP]).ok();
        flush_conn(&mut conn);
        self.conns.insert(id, conn);
        self.start(&ob, "logon", vec![], Some(ob.clone()));
    }

    pub fn input_to(&mut self, player: &Ob, ob: &Ob, func: &str, noecho: bool) -> Result<(), String> {
        let auth = self.authority();
        let conn = player.conn.get().and_then(|id| self.conns.get_mut(&id)).ok_or("input_to needs a player")?;
        conn.input = Some((ob.clone(), func.into(), noecho, auth));
        Ok(())
    }

    pub fn exec_conn(&mut self, to: &Ob, from: &Ob) -> bool {
        let Some(id) = from.conn.get() else { return false };
        if to.conn.get().is_some() {
            return false;
        }
        let Some(conn) = self.conns.get_mut(&id) else { return false };
        conn.ob = to.clone();
        // a place that is played on is not given to anyone else
        conn.place.signed_in.store(!to.name.starts_with("/obj/login#"), std::sync::atomic::Ordering::Relaxed);
        from.conn.set(None);
        to.conn.set(Some(id));
        if self.player.as_ref().is_some_and(|p| p.id == from.id) {
            self.player = Some(to.clone());
        }
        true
    }

    fn line(&mut self, id: u64, line: &str) {
        // letters that nobody sees, or that turn the text around them about, could make a line pass for something else
        // (nor do more than three marks belong on one letter: a pile of them runs over the lines of others)
        let mut marks = 0;
        let seen: String = line
            .chars()
            .filter(|c| !matches!(*c as u32, 0x200b | 0x200e | 0x200f | 0x2028..=0x202e | 0x2060..=0x206f | 0xfeff))
            .filter(|c| {
                marks = if crate::words::is_mark(*c) { marks + 1 } else { 0 };
                marks <= 3
            })
            .collect();
        // a password is taken as it is typed
        let hidden = self.conns.get(&id).is_some_and(|c| c.input.as_ref().is_some_and(|i| i.2));
        let line = if hidden { line } else { seen.as_str() };
        let Some(c) = self.conns.get_mut(&id) else { return };
        c.heard = self.now;
        // Enter was typed, so the next text starts on a line of its own
        c.column = 0;
        if c.busy {
            if c.queued.len() < 10 {
                c.queued.push_back(line.to_string());
            }
            return;
        }
        let ob = c.ob.clone();
        let pending = c.input.take();
        match pending {
            Some((target, func, noecho, auth)) => {
                if noecho {
                    // turn echo back on
                    c.out.try_send(vec![255, 252, 1, b'\r', b'\n']).ok();
                }
                self.begin(Some(ob.clone()), auth);
                let result = self.call(&target, &func, vec![Value::str(line)]);
                self.finish(result, Some(ob));
            }
            None => {
                for line in self.expand(&ob, line.trim()) {
                    self.begin(Some(ob.clone()), Default::default());
                    let result = self.command(&ob, line.trim());
                    let whose = self.at_work();
                    self.record(result.is_err());
                    if let Err(e) = result {
                        self.report(&e, &whose, Some(ob.clone()));
                    }
                    // a command that asks something, or ends the visit, takes the rest of an alias with it
                    let waiting = self.conns.get(&id).is_none_or(|c| c.input.is_some() || c.busy || c.ob.id != ob.id);
                    if ob.dead.get() || waiting {
                        break;
                    }
                }
            }
        }
        self.prompt(id);
    }

    /// The object behind the connection may have changed during login.
    /// Server status for MUD lists and crawlers (MSSP). Set the public details with MUD_NAME,
    /// MUD_HOSTNAME, MUD_PORT, MUD_TLS_PORT, MUD_WEBSITE, MUD_CONTACT and MUD_WEB_CLIENT.
    fn mssp(&mut self, id: u64) {
        // as the game knows them: its own files may add to the starter's, and take from them
        let classes = match self.load_object("/daemon/class_d").ok().and_then(|d| self.start(&d, "query_class_ids", vec![], None)) {
            Some(Value::Array(list)) => list.borrow().len(),
            _ => 0,
        };
        let players = self.conns.values().filter(|c| self.living_names.values().any(|o| o.id == c.ob.id)).count();
        let env = |k: &str, d: &str| std::env::var(k).unwrap_or_else(|_| d.to_string());
        // what a listing says about the game: the environment first, then game.txt
        let game = |k: &str, d: &str| Self::setting(&self.lib, k).unwrap_or_else(|| d.to_string());
        let has = |system: &str| {
            let there = self.lib.join("systems").join(system).is_dir() || self.lib.join("game/systems").join(system).is_dir();
            if there && !matches!(game(&format!("feature_{system}"), "on").as_str(), "off" | "0" | "no" | "false") { "1" } else { "0" }
        };
        let mut fields: Vec<(String, String)> = vec![
            ("NAME".into(), env("MUD_NAME", &game("name", "MudForge"))),
            ("PLAYERS".into(), players.to_string()),
            ("UPTIME".into(), self.boot_unix.to_string()),
            ("CODEBASE".into(), "MudForge".into()),
            ("FAMILY".into(), "Custom".into()),
            ("LANGUAGE".into(), game("listing_language", "English")),
            ("GENRE".into(), game("listing_genre", "Fantasy")),
            ("GAMEPLAY".into(), game("listing_gameplay", "Adventure")),
            ("STATUS".into(), env("MUD_STATUS", "Alpha")),
            ("LEVELS".into(), Self::value_in(&self.lib, "rules.txt", "max_level").unwrap_or_else(|| "25".into())),
            ("CLASSES".into(), classes.to_string()),
            ("ANSI".into(), "1".into()),
            ("UTF-8".into(), "1".into()),
            ("GMCP".into(), "1".into()),
            ("MCCP".into(), "1".into()),
            ("MSSP".into(), "1".into()),
            ("PAY TO PLAY".into(), "0".into()),
            ("PAY FOR PERKS".into(), "0".into()),
            ("PLAYER CLANS".into(), has("clans").into()),
            ("PLAYER CRAFTING".into(), has("crafting").into()),
            ("PLAYER HOUSING".into(), has("housing").into()),
            ("EQUIPMENT SYSTEM".into(), "Both".into()),
            ("QUEST SYSTEM".into(), "Integrated".into()),
            ("ROLEPLAYING".into(), "Accepted".into()),
            ("WORLD ORIGINALITY".into(), "All Original".into()),
        ];
        for (key, var) in [("HOSTNAME", "MUD_HOSTNAME"), ("PORT", "MUD_PORT"), ("SSL", "MUD_TLS_PORT"), ("WEBSITE", "MUD_WEBSITE"), ("CONTACT", "MUD_CONTACT"), ("WEB CLIENT", "MUD_WEB_CLIENT")] {
            // (Kubernetes makes a MUD_PORT of its own for a service called mud: that is no port for players)
            if let Ok(v) = std::env::var(var) && !(var == "MUD_PORT" && v.contains("://")) {
                fields.push((key.into(), v));
            }
        }
        if let Some(c) = self.conns.get_mut(&id) {
            flush_conn(c);
            c.out.try_send(crate::telnet::mssp(&fields)).ok();
        }
    }

    fn prompt(&mut self, id: u64) {
        // a player may describe its own prompt: its health, say
        let mut text = String::from("> ");
        if let Some(c) = self.conns.get(&id)
            && c.custom_prompt && c.input.is_none() && !c.busy {
                let ob = c.ob.clone();
                self.begin(None, Default::default());
                if let Ok(Value::Str(s)) = self.call(&ob, "query_prompt", vec![])
                    && s.len() <= 600 {
                        text = s.to_string();
                    }
            }
        if let Some(c) = self.conns.get_mut(&id) {
            if c.busy {
                return;
            }
            match c.input {
                None => {
                    let text = if c.colour { own_styles(&text, &c.own_colours) } else { strip_styles(&text) };
                    c.buffer.push_str(&text);
                    // clients that asked for end-of-prompt marks learn where the prompt ends
                    if c.client.contains_key("eor") {
                        flush_conn(c);
                        c.out.try_send(vec![crate::telnet::IAC, crate::telnet::EOR]).ok();
                    }
                }
                Some((_, _, true, _)) => {
                    flush_conn(c);
                    c.out.try_send(vec![255, 251, 1]).ok();
                }
                _ => {}
            }
        }
    }

    /// A connection that sits at the login screen holds a place for nothing.
    /// Waiting for the code from a browser sign-in is allowed, since that takes a while.
    fn drop_idle_logins(&mut self) {
        let idle: Vec<Ob> = self.conns.values()
            .filter(|c| c.ob.name.starts_with("/obj/login#") && self.now.saturating_sub(c.heard) > self.login_idle)
            .filter(|c| !c.input.as_ref().is_some_and(|(_, func, _, _)| func == "get_code"))
            .map(|c| c.ob.clone())
            .collect();
        for ob in idle {
            self.tell(&ob, &format!("\n{}\n", crate::words::say("engine_timed_out", &[]))).ok();
            self.destruct(&ob);
        }
    }

    /// Ends a connection; whoever was on it stays in the world as when the line drops.
    pub fn cut(&mut self, ob: &Ob) -> bool {
        let Some(id) = ob.conn.get() else { return false };
        if let Some(c) = self.conns.get_mut(&id) {
            flush_conn(c);
        }
        self.gone(id);
        true
    }

    fn gone(&mut self, id: u64) {
        let Some(c) = self.conns.remove(&id) else { return };
        c.ob.conn.set(None);
        self.start(&c.ob.clone(), "net_dead", vec![], Some(c.ob));
    }

    // ---------- passwords ----------

    /// Sends a code in the background. false if mail is off or a limit was reached.
    pub fn mail_code(&mut self, purpose: &str, name: &str, address: &str, text: (&str, &str)) -> bool {
        let ip = self.player.as_ref().and_then(|p| p.conn.get()).and_then(|id| self.conns.get(&id)).map(|c| c.ip);
        let (Some(mailer), Some(ip)) = (self.mail.clone(), ip) else { return false };
        let Some(message) = mailer.prepare(purpose, name, address, ip, text) else { return false };
        self.runtime.spawn(async move { mailer.deliver(message).await });
        true
    }

    pub fn password_job(&mut self, ob: &Ob, password: String, hash: Option<String>, func: &str) -> Result<(), String> {
        let player = self.player.clone().ok_or("passwords need a player")?;
        let id = player.conn.get().ok_or("passwords need a connected player")?;
        // (how often someone may guess is for the game to say: /daemon/guess_d)
        let conn = self.conns.get_mut(&id).ok_or("not connected")?;
        if conn.busy {
            return Err("a password is already being processed".into());
        }
        if let Some(conn) = self.conns.get_mut(&id) {
            conn.busy = true;
        }
        let (events, hashers, ob, func) = (self.events.clone(), self.hashers.clone(), ob.id, func.to_string());
        self.runtime.spawn(async move {
            use argon2::{Argon2, PasswordHasher, PasswordVerifier};
            let Ok(permit) = hashers.acquire_owned().await else { return };
            let work = tokio::task::spawn_blocking(move || match hash {
                Some(h) => Err(Argon2::default().verify_password(password.as_bytes(), h.as_str()).is_ok()),
                None => Argon2::default().hash_password(password.as_bytes()).map(|h| h.to_string()).map_err(|_| false),
            });
            if let Ok(result) = work.await {
                events.send(Event::Password { id, ob, func, result }).ok();
            }
            drop(permit);
        });
        Ok(())
    }

    fn password_done(&mut self, id: u64, ob: u64, func: &str, result: Result<String, bool>) {
        let Some(c) = self.conns.get_mut(&id) else { return };
        c.busy = false;
        let player = c.ob.clone();
        if let Some(target) = self.objects.get(&ob).cloned() {
            let value = match result {
                Ok(hash) => Value::str(hash),
                Err(matched) => Value::Int(matched as i64),
            };
            self.start(&target, func, vec![value], Some(player));
        }
        self.prompt(id);
        while let Some(c) = self.conns.get_mut(&id).filter(|c| !c.busy) {
            let Some(line) = c.queued.pop_front() else { break };
            self.line(id, &line);
        }
    }

    // ---------- time ----------

    pub fn call_out(&mut self, ob: &Ob, func: efun::Callback, secs: u64, args: Vec<Value>) -> Result<(), String> {
        // wizards cannot take the last of the room
        if self.callouts.len() >= if ob.uid == "root" { 5000 } else { 3000 } || self.callouts.iter().filter(|c| c.ob.id == ob.id).count() >= 50 {
            return Err("too many call_outs".into());
        }
        // At least 100 ms, so a call_out cannot loop within one tick.
        let due = self.now + (secs * 1000).max(100);
        let auth = self.authority();
        self.callouts.push(CallOut { due, ob: ob.clone(), func, auth, args, player: self.player.clone() });
        Ok(())
    }

    fn publish_metrics(&self, tick_ms: u64) {
        use std::sync::atomic::Ordering::Relaxed;
        use crate::metrics as m;
        m::TICK_MS.store(tick_ms, Relaxed);
        m::TICK_MAX_MS.fetch_max(tick_ms, Relaxed);
        m::CONNECTIONS.store(self.conns.len() as u64, Relaxed);
        m::PLAYERS.store(self.conns.values().filter(|c| c.ob.name.starts_with("/obj/player")).count() as u64, Relaxed);
        m::OBJECTS.store(self.objects.len() as u64, Relaxed);
        m::MEMORY.store(crate::memory::used() as u64, Relaxed);
        m::UPTIME.store(self.started.elapsed().as_secs(), Relaxed);
    }

    /// The record store, opened when it is first needed.
    pub(crate) fn records(&mut self) -> Result<&mut store::Store, String> {
        if self.store.is_none() {
            let mirrored = self.kv.as_ref().is_some_and(|k| k.saves);
            self.store = Some(store::Store::open(&self.lib.join("data/db/store.sqlite"), mirrored)?);
        }
        self.store.as_mut().ok_or("no store".into())
    }

    /// What was removed while Redis was away is removed there as soon as it is back.
    fn tell_redis(&mut self) {
        if self.now < self.next_tell || !self.kv.as_ref().is_some_and(|k| k.saves) {
            return;
        }
        self.next_tell = self.now + 1000;
        let Ok(list) = self.records().map(|s| s.untold()) else { return };
        let Some(kv) = self.kv.as_mut() else { return };
        let done: Vec<_> = list.iter().take_while(|(store, key, at)| kv.forget(store, key, *at)).cloned().collect();
        if done.len() < list.len() {
            self.next_tell = self.now + 30_000;     // it is away: asking may take half a second each time
        }
        if !done.is_empty()
            && let Some(Err(e)) = self.store.as_mut().map(|s| s.told(&done)) {
                eprintln!("store: {e}");
            }
    }

    fn tick(&mut self) {
        for news in self.kv.as_mut().map(|k| std::mem::take(&mut k.news)).unwrap_or_default() {
            self.note_error(news);
        }
        self.tell_redis();
        self.check_content();
        self.drop_idle_logins();
        let mut due = vec![];
        let mut i = 0;
        while i < self.callouts.len() {
            if self.callouts[i].due <= self.now {
                due.push(self.callouts.remove(i));
            } else {
                i += 1;
            }
        }
        for c in due {
            let wait = self.waits(&c.auth);
            if wait > 0 {
                self.callouts.push(CallOut { due: self.now + wait.max(100), ..c });
                continue;
            }
            let player = c.player.filter(|p| !p.dead.get());
            self.begin(player.clone(), c.auth);
            let result = self.callback_run(&c.ob, &c.func, c.args);
            self.finish(result, player);
        }
        if self.now >= self.next_heart {
            self.next_heart = self.now + self.heart_ms;
            let beating: Vec<(Ob, Auth)> = self.hearts.values().cloned().collect();
            for (ob, auth) in beating {
                if ob.dead.get() || !ob.heart.get() {
                    self.hearts.remove(&ob.id);
                    continue;
                }
                if self.waits(&auth) > 0 {
                    continue;
                }
                let player = ob.living.get().then(|| ob.clone());
                // A failing heart_beat is switched off, or it would fail forever.
                self.begin(player.clone(), auth);
                let result = self.call(&ob, "heart_beat", vec![]);
                if self.finish(result, player).is_none() {
                    ob.heart.set(false);
                }
            }
        }
        if self.now >= self.next_autosave {
            self.next_autosave = self.now + self.autosave_every;
            self.save_all();
            self.settle(true);
            self.copy_saves(false);
            self.tell_of_saving(true);
        }
        if self.now >= self.next_gc {
            self.next_gc = self.now + self.gc_every;
            self.collect();
        }
        if self.now >= self.next_cleanup {
            self.next_cleanup = self.now + self.cleanup_after.clamp(1000, 60_000);
            let busy: HashSet<u64> = self.callouts.iter().map(|c| c.ob.id).collect();
            let idle: Vec<Ob> = self.objects.values()
                .filter(|o| o.program.funcs.contains_key("clean_up") && o.conn.get().is_none() && !o.heart.get())
                .filter(|o| !busy.contains(&o.id) && self.now.saturating_sub(o.last_used.get()) >= self.cleanup_after)
                .cloned()
                .collect();
            for ob in idle {
                if ob.uid != "root" && self.waits(&Rc::new(BTreeSet::from([ob.uid.clone()]))) > 0 {
                    continue;
                }
                self.start(&ob, "clean_up", vec![], None);
            }
        }
    }

    // ---------- security and persistence ----------

    /// Asks master->valid_<what>() about every object on the call stack, so code belonging to a
    /// wizard cannot get round a check by calling a function in a more trusted object.
    pub fn check(&mut self, what: &str, target: &str, func: &str) -> Result<(), String> {
        let Some(master) = self.master.clone() else { return Err("no master object".into()) };
        let callers: Vec<Ob> = self.stack.iter().map(|(o, _)| o.clone()).collect();
        let mut uids: BTreeSet<String> = (*self.inherited).clone();
        uids.extend(callers.iter().filter(|o| o.id != master.id).map(|o| o.uid.clone()));
        for uid in uids {
            let args = vec![Value::str(target), Value::str(uid.as_str()), Value::str(func)];
            if !self.call(&master, &format!("valid_{what}"), args)?.truthy() {
                return Err(format!("permission denied: {func}({target}) for {uid}"));
            }
        }
        Ok(())
    }

    /// A path inside the mudlib, refusing symlinks that lead outside it.
    fn resolve(&self, path: &str) -> Result<PathBuf, String> {
        let full = self.lib.join(path.trim_start_matches('/'));
        let mut existing = full.as_path();
        while !existing.exists() {
            existing = existing.parent().ok_or("bad path")?;
        }
        let real = existing.canonicalize().map_err(|e| e.to_string())?;
        if !real.starts_with(&self.lib) {
            return Err(format!("{path} is outside the mudlib"));
        }
        Ok(full)
    }

    pub fn file_path(&mut self, path: &str, what: &str, func: &str) -> Result<PathBuf, String> {
        let has_c = path.ends_with(".c");
        let mut clean = normalize(path)?;
        if has_c {
            clean.push_str(".c");
        }
        self.check(what, &clean, func)?;
        self.resolve(&clean)
    }

    /// Like file_path, but "/" is allowed.
    pub fn dir_path(&mut self, path: &str, what: &str, func: &str) -> Result<PathBuf, String> {
        let clean = if path.trim_matches('/').is_empty() { "/".to_string() } else { normalize(path)? };
        // the trailing slash lets master match a wizard's own top directory
        self.check(what, &format!("{}/", clean.trim_end_matches('/')), func)?;
        self.resolve(&clean)
    }

    /// save_object("/data/players/bob") writes data/players/bob.o
    pub fn data_path(&mut self, path: &str, what: &str, func: &str) -> Result<PathBuf, String> {
        let path = path.strip_suffix(".o").unwrap_or(path);
        self.file_path(&format!("{path}.o"), what, func)
    }

    /// "/data/players/bob" for a save file; None for what is not game data
    fn save_key(&self, path: &std::path::Path) -> Option<String> {
        let relative = path.strip_prefix(&self.lib).ok()?.to_str()?.to_string();
        relative.starts_with("data/").then(|| format!("/{relative}"))
    }

    /// How much memory saving may take while it runs: plenty for the game's own code, little when a wizard's is at work.
    pub(super) fn most_to_save(&self) -> usize {
        if self.authority().is_empty() { self.memory_limit.max(512 << 20) } else { 32 << 20 }
    }

    pub fn save_object(&mut self, ob: &Ob, path: &std::path::Path) -> Result<(), String> {
        let mut left = self.most_to_save();
        let mut out = serde_json::Map::new();
        for g in &ob.program.globals {
            if !g.nosave
                && let Some(v) = ob.vars.borrow().get(&g.name) {
                    out.insert(g.name.clone(), v.to_json(&mut left)?);
                }
        }
        // when it was saved, so that the newer of the file and the Redis copy can be told apart
        let stamp = store::now_ms();
        out.insert("__saved".into(), serde_json::Value::from(stamp));
        let text = serde_json::Value::Object(out).to_string();
        self.room_to_write(text.len())?;
        let key = self.save_key(path);
        self.keep_file(&ob.uid, path, text, key)
    }

    /// What Redis answered, as a script sees it: numbers, strings, arrays, and 0 for nothing.
    pub fn redis_value(&mut self, reply: &redis::Value, depth: usize) -> Result<Value, String> {
        use redis::Value as R;
        Ok(match reply {
            R::Int(n) => Value::Int(*n),
            R::BulkString(b) => self.new_string(String::from_utf8_lossy(b).into_owned())?,
            R::SimpleString(s) => self.new_string(s.clone())?,
            R::Okay => Value::Int(1),
            R::Array(items) | R::Set(items) if depth < 2 => {
                let mut out = vec![];
                for item in items.iter().take(1000) {
                    out.push(self.redis_value(item, depth + 1)?);
                }
                self.new_array(out)?
            }
            _ => Value::Int(0),
        })
    }

    /// A copy of an object's saveable variables.
    pub fn save_variables(&mut self, ob: &Ob) -> Result<Value, String> {
        let mut left = self.most_to_save();
        let mut out = Mapping::new();
        for g in &ob.program.globals {
            let value = ob.vars.borrow().get(&g.name).cloned();
            if let (false, Some(v)) = (g.nosave, value) {
                let copy = Value::from_json(&v.to_json(&mut left)?);
                self.charge(1)?;
                out.insert(Key::Str(g.name.as_str().into()), (Value::str(g.name.as_str()), copy));
            }
        }
        Ok(Value::mapping(out))
    }

    pub fn restore_variables(&mut self, ob: &Ob, saved: &Mapping) {
        for g in &ob.program.globals {
            if let Some((_, v)) = saved.get(&Key::Str(g.name.as_str().into())).filter(|_| !g.nosave) {
                ob.vars.borrow_mut().insert(g.name.clone(), v.clone());
            }
        }
    }

    pub fn restore_object(&mut self, ob: &Ob, path: &PathBuf) -> Result<bool, String> {
        self.settle_for(path);
        let from_file = std::fs::read_to_string(path).ok();
        let key = self.save_key(path);
        let from_redis = match (self.kv.as_mut().filter(|k| k.saves), key) {
            (Some(kv), Some(key)) => kv.get_text(&key).map(|text| (key, text)),
            _ => None,
        };
        // the newer of the two wins, so a Redis that was down or emptied cannot bring back old data
        let stamp = |t: &Option<String>| {
            t.as_deref().and_then(|t| serde_json::from_str::<serde_json::Value>(t).ok()).and_then(|v| v["__saved"].as_u64()).unwrap_or(0)
        };
        // one that was removed here is not brought back by a Redis that was away then
        let from_redis = from_redis.and_then(|(key, text)| {
            let gone = self.records().map_or(0, |s| s.text_gone("save", &key));
            let text = Some(text);
            if gone > 0 && stamp(&text) <= gone { None } else { text }
        });
        let Some(text) = (if from_redis.is_some() && stamp(&from_redis) > stamp(&from_file) { from_redis } else { from_file.or(from_redis) }) else {
            return Ok(false);
        };
        let saved: serde_json::Map<String, serde_json::Value> =
            serde_json::from_str(&text).map_err(|e| format!("damaged save file: {e}"))?;
        for g in &ob.program.globals {
            if let Some(v) = saved.get(&g.name).filter(|_| !g.nosave) {
                ob.vars.borrow_mut().insert(g.name.clone(), Value::from_json(v));
            }
        }
        Ok(true)
    }
}

impl compile::Source for Driver {
    fn inherit(&mut self, path: &str) -> Result<Rc<Program>, String> {
        self.program(path)
    }

    /// Only source and header files, so #include cannot read save data.
    fn include(&mut self, path: &str) -> Result<String, String> {
        let path = &self.own(path);
        let ext = if path.ends_with(".h") { ".h" } else { ".c" };
        let stem = path.strip_suffix(ext).ok_or("#include takes a .h or .c file")?;
        let file = self.resolve(&format!("{}{ext}", normalize(stem)?))?;
        crate::words::read_text(&file).map_err(|_| format!("cannot include {path}"))
    }
}

/// Is `owner` close enough to `living` for its commands to apply?
fn near(living: &Ob, owner: &Ob) -> bool {
    let env = living.env.borrow().as_ref().map(|e| e.id);
    let owner_env = owner.env.borrow().as_ref().map(|e| e.id);
    owner.id == living.id
        || Some(owner.id) == env
        || owner_env == Some(living.id)
        || (env.is_some() && owner_env == env)
}

fn flush_conn(c: &mut Conn) {
    if !c.buffer.is_empty() {
        let text = std::mem::take(&mut c.buffer);
        let number = |k: &str| c.client.get(k).and_then(|v| v.parse::<usize>().ok()).unwrap_or(0);
        let width = match c.wrap {
            // a client with GMCP (Mudlet, the web page) folds lines itself, and its triggers want them whole
            -1 if c.gmcp => 0,
            -1 | -2 => number("width"),
            n => n.max(0) as usize,
        };
        let text = fold(&text, width, &mut c.column).replace('\n', "\r\n");
        c.out.try_send(text.into_bytes()).ok();
    }
}

/// how many places a letter takes on a line: none for a mark on the one before, two for Chinese, Japanese, Korean and pictures
fn places(c: char) -> usize {
    match c as u32 {
        _ if c.is_control() || crate::words::is_mark(c) => 0,
        0x200b..=0x200f | 0xfe00..=0xfe0f => 0,
        0x1100..=0x115f | 0x2e80..=0x303e | 0x3041..=0xa4cf | 0xac00..=0xd7a3 | 0xf900..=0xfaff | 0xfe30..=0xfe6f | 0xff00..=0xff60 | 0xffe0..=0xffe6
        | 0x1f300..=0x1f64f | 0x1f900..=0x1f9ff | 0x20000..=0x3fffd => 2,
        _ => 1,
    }
}

/// Breaks lines that are too long for the window between two words. What follows keeps the line's own indent. A word that is longer
/// than a line (an address of a web page) stays whole. Colours (ESC [ ... m) take no room. `column` is where the cursor is, before and after.
fn fold(text: &str, width: usize, column: &mut usize) -> String {
    if width < 20 {
        return text.to_string();
    }
    let mut out = String::with_capacity(text.len() + text.len() / 40);
    for (n, line) in text.split('\n').enumerate() {
        if n > 0 {
            out.push('\n');
            *column = 0;
        }
        let indent = if *column == 0 { line.chars().take_while(|c| *c == ' ').count().min(width / 2) } else { 0 };
        // a word and the spaces before it, with the room each takes
        let (mut gap, mut word, mut gap_wide, mut wide) = (String::new(), String::new(), 0, 0);
        let mut at = *column;
        let mut started = false;
        let mut put = |gap: &mut String, word: &mut String, gap_wide: &mut usize, wide: &mut usize| {
            if started && *wide > 0 && at + *gap_wide + *wide > width && at > indent {
                out.push('\n');
                out.push_str(&" ".repeat(indent));
                at = indent;
                // a colour that begins between the two words still counts
                gap.retain(|c| c != ' ');
            } else {
                at += *gap_wide;
            }
            started = started || *wide > 0 || at > 0;
            out.push_str(gap);
            out.push_str(word);
            at += *wide;
            gap.clear();
            word.clear();
            (*gap_wide, *wide) = (0, 0);
        };
        let mut escape = false;
        for c in line.chars() {
            if escape || c == '\x1b' {
                escape = c == '\x1b' || !c.is_ascii_alphabetic();
                if wide > 0 { word.push(c) } else { gap.push(c) }
            } else if c == ' ' {
                if wide > 0 {
                    put(&mut gap, &mut word, &mut gap_wide, &mut wide);
                }
                gap.push(c);
                gap_wide += 1;
            } else {
                word.push(c);
                wide += places(c);
            }
        }
        put(&mut gap, &mut word, &mut gap_wide, &mut wide);
        *column = at;
    }
    out
}

#[cfg(test)]
mod fold_tests {
    use super::fold;

    fn at(text: &str, width: usize, column: usize) -> String {
        let mut c = column;
        fold(text, width, &mut c)
    }

    #[test]
    fn lines() {
        assert_eq!(at("one two three four five six", 20, 0), "one two three four\nfive six");
        assert_eq!(at("one two three four five six", 0, 0), "one two three four five six");
        assert_eq!(at("short\nlines\n", 20, 0), "short\nlines\n");
        // the indent stays, spaces inside a line too
        assert_eq!(at("  1. one two three four five", 20, 0), "  1. one two three\n  four five");
        assert_eq!(at("name     gold    level", 24, 0), "name     gold    level");
        // exactly as wide as the window
        assert_eq!(at("12345678901234567890\nx", 20, 0), "12345678901234567890\nx");
        assert_eq!(at("1234567890 123456789 x", 20, 0), "1234567890 123456789\nx");
        // one long word is left whole
        assert_eq!(at("go https://example.com/a/very/long/address now", 20, 0), "go\nhttps://example.com/a/very/long/address\nnow");
        // colours take no room, wide letters two places
        assert_eq!(at("\x1b[1;31mone two\x1b[0m three four", 20, 0), "\x1b[1;31mone two\x1b[0m three four");
        assert_eq!(at("\x1b[1mone two three four\x1b[0m five", 20, 0), "\x1b[1mone two three four\x1b[0m\nfive");
        assert_eq!(at("\u{4e00}\u{4e00}\u{4e00}\u{4e00}\u{4e00} \u{4e00}\u{4e00}\u{4e00}\u{4e00}\u{4e00}", 20, 0), "\u{4e00}\u{4e00}\u{4e00}\u{4e00}\u{4e00}\n\u{4e00}\u{4e00}\u{4e00}\u{4e00}\u{4e00}");
        // behind a prompt
        assert_eq!(at("one two three four", 20, 5), "one two three\nfour");
        let mut c = 0;
        fold("text\n> ", 40, &mut c);
        assert_eq!(c, 2);
    }
}
