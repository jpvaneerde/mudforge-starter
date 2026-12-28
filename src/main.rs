//! MudForge: an LPC MUD driver. This file is the network front end: plain and TLS listeners,
//! telnet input, and per-address limits. The game itself is the mudlib in lib/.
mod backup;
mod driver;
mod mail;
mod metrics;
mod memory;
mod oidc;
mod telnet;
mod words;

use std::collections::{HashMap, VecDeque};
use std::net::{IpAddr, Ipv6Addr, SocketAddr};
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use tokio::io::{AsyncRead, AsyncWrite, AsyncWriteExt, BufReader};
use tokio::net::{TcpListener, TcpStream};
use tokio::sync::mpsc;
use tokio_rustls::rustls::pki_types::{pem::PemObject, CertificateDer, PrivateKeyDer};
use tokio_rustls::{rustls, TlsAcceptor};

#[global_allocator]
static ALLOCATOR: memory::Counting = memory::Counting;


fn env(name: &str, default: &str) -> String {
    std::env::var(name).unwrap_or_else(|_| default.to_string())
}

/// What is wrong with the settings of the environment: told in the server's log and among the errors of the game.
pub(crate) static TROUBLE: Mutex<Vec<String>> = Mutex::new(Vec::new());

fn number(name: &str, default: u64) -> u64 {
    let text = env(name, "");
    if text.trim().is_empty() {
        return default;
    }
    text.trim().parse().unwrap_or_else(|_| {
        trouble(format!("setting {name}: '{text}' is not a whole number; {default} is used"));
        default
    })
}

/// Something that is wrong outside the game's own code, once each: in the server's log, and among the errors of the game.
pub(crate) fn trouble(what: String) {
    static TOLD: Mutex<Vec<String>> = Mutex::new(Vec::new());
    if let (Ok(mut told), Ok(mut t)) = (TOLD.lock(), TROUBLE.lock())
        && told.len() < 200
        && !told.contains(&what)
    {
        eprintln!("{what}");
        told.push(what.clone());
        t.push(what);
    }
}

/// Every setting there is.
const SETTINGS: &[&str] = &[
    "MUD_ADMIN", "MUD_ADMIN_CODE", "MUD_ALLOW_PLAINTEXT", "MUD_AUTOSAVE", "MUD_BACKUPS", "MUD_BIN", "MUD_BIND", "MUD_CLEANUP", "MUD_COMMANDS_PER_SECOND",
    "MUD_COMMAND_WORK", "MUD_CONNECTIONS", "MUD_CONTACT", "MUD_CONTENT", "MUD_CONTENT_EVERY", "MUD_GC", "MUD_GOOGLE_CLIENT_ID", "MUD_GOOGLE_CLIENT_SECRET",
    "MUD_HOSTNAME", "MUD_IP_CONNECTIONS", "MUD_IP_PER_MINUTE", "MUD_LEGACY_LOGIN", "MUD_LIB", "MUD_LINE_LENGTH", "MUD_LOCK_WAIT", "MUD_LOGIN_IDLE", "MUD_LPC_MS",
    "MUD_MAIL_PER_ADDRESS", "MUD_MAIL_PER_DAY", "MUD_MAIL_PER_PLAYER", "MUD_MAX_OBJECTS", "MUD_MEMORY_MB", "MUD_METRICS_BIND", "MUD_MS_CLIENT_ID",
    "MUD_MS_CLIENT_SECRET", "MUD_MS_TENANT", "MUD_NAME", "MUD_PORT", "MUD_REDIS_SAVES", "MUD_REDIS_URL", "MUD_SHUTDOWN_WARNING", "MUD_SLOW_MS", "MUD_SMTP_FROM",
    "MUD_SMTP_HOST", "MUD_SMTP_PASSWORD", "MUD_SMTP_PORT", "MUD_SMTP_USER", "MUD_STATUS", "MUD_TEST_PANIC", "MUD_TLS_BIND", "MUD_TLS_CERT", "MUD_TLS_CHECK",
    "MUD_TLS_KEY", "MUD_TLS_PORT", "MUD_WEBSITE", "MUD_WEB_ALLOW", "MUD_WEB_BIND", "MUD_WEB_CLIENT", "MUD_WEB_TRUST_PROXY", "MUD_WEB_URL", "MUD_WIZARD_MB",
    "MUD_WIZARD_MEMORY_MB", "MUD_WIZARD_SHARE",
];

/// how many letters two words differ in
fn apart(a: &str, b: &str) -> usize {
    let b: Vec<char> = b.chars().collect();
    let mut row: Vec<usize> = (0..=b.len()).collect();
    for (i, x) in a.chars().enumerate() {
        let mut corner = row[0];
        row[0] = i + 1;
        for (j, y) in b.iter().enumerate() {
            let next = (corner + (x != *y) as usize).min(row[j] + 1).min(row[j + 1] + 1);
            corner = row[j + 1];
            row[j + 1] = next;
        }
    }
    row[b.len()]
}

/// Is this a name that Kubernetes made for a service called mud or mud-something (MUD_SERVICE_HOST, MUD_PORT_4443_TCP...)?
fn is_service(name: &str, value: &str) -> bool {
    name.contains("_SERVICE_") || name.contains("_PORT_") || name.ends_with("_PORT") && value.contains("://")
}

/// A name that is no setting does nothing, so whoever wrote it should hear that.
fn check_settings() {
    for (name, value) in std::env::vars_os().filter_map(|(k, v)| Some((k.into_string().ok()?, v.to_string_lossy().into_owned()))) {
        if name.starts_with("MUD_") && !SETTINGS.contains(&name.as_str()) && !is_service(&name, &value) {
            let near = SETTINGS.iter().filter(|s| apart(s, &name) <= 3).min_by_key(|s| apart(s, &name));
            trouble(format!("setting {name} is not a setting of this server{}", near.map_or(String::new(), |s| format!(" (is it {s}?)"))));
        }
    }
}

/// One IPv6 user usually has a whole /64, so limits apply to the block.
fn address_block(ip: IpAddr) -> IpAddr {
    match ip.to_canonical() {
        IpAddr::V6(v6) => IpAddr::V6(Ipv6Addr::from(u128::from(v6) & !((1u128 << 64) - 1))),
        v4 => v4,
    }
}

/// The connections the game takes (MUD_CONNECTIONS). The mudlib keeps some of them for its staff (staff_places in rules.txt).
pub(crate) fn most_connections() -> usize {
    static MOST: std::sync::OnceLock<usize> = std::sync::OnceLock::new();
    *MOST.get_or_init(|| number("MUD_CONNECTIONS", 100).clamp(1, 100_000) as usize)
}

/// How long a typed line may be, in letters (MUD_LINE_LENGTH).
pub(crate) fn line_length() -> usize {
    static LONG: std::sync::OnceLock<usize> = std::sync::OnceLock::new();
    *LONG.get_or_init(|| number("MUD_LINE_LENGTH", 1000).clamp(80, 10_000) as usize)
}

/// The least time between two commands of one player (MUD_COMMANDS_PER_SECOND).
fn command_pause() -> Duration {
    Duration::from_millis(1000 / number("MUD_COMMANDS_PER_SECOND", 20).clamp(1, 1000))
}

/// One connection's place in the game.
pub(crate) struct Place {
    ip: IpAddr,
    /// a character plays on it; until then the place can be given to someone else
    pub(crate) signed_in: std::sync::atomic::AtomicBool,
    leave: tokio::sync::Notify,
}

/// Limits how many connections one address can hold, and how fast it can open new ones.
#[derive(Default)]
struct Gate {
    places: Vec<Arc<Place>>,
    recent: HashMap<IpAddr, VecDeque<Instant>>,
}

impl Gate {
    /// The game is full: whoever has not signed in makes way, first from the address that holds the most such places, so that a
    /// crowd that only knocks cannot keep out someone who is typing a password. false when every place is played on.
    fn make_way(&mut self) -> bool {
        let waits = |p: &Arc<Place>| !p.signed_in.load(std::sync::atomic::Ordering::Relaxed);
        let mut held: HashMap<IpAddr, usize> = HashMap::new();
        for p in self.places.iter().filter(|p| waits(p)) {
            *held.entry(p.ip).or_default() += 1;
        }
        // (the places are in the order they were taken: of equals the oldest goes)
        let Some(most) = held.values().max().copied() else { return false };
        let Some(at) = self.places.iter().position(|p| waits(p) && held[&p.ip] == most) else { return false };
        self.places.remove(at).leave.notify_one();
        true
    }
}

struct Pass {
    gate: Arc<Mutex<Gate>>,
    place: Arc<Place>,
}

impl Drop for Pass {
    fn drop(&mut self) {
        self.gate.lock().unwrap().places.retain(|p| !Arc::ptr_eq(p, &self.place));
    }
}

enum Refused {
    /// this address opens them faster than it may
    TooFast,
    /// this address has as many as it may
    TooMany,
    Full,
}

impl Refused {
    fn words(&self) -> String {
        words::say(if matches!(self, Refused::Full) { "engine_full" } else { "engine_too_many" }, &[])
    }
}

fn admit(gate: &Arc<Mutex<Gate>>, ip: IpAddr, per_ip: usize, per_minute: usize) -> Result<Pass, Refused> {
    let mut g = gate.lock().unwrap();
    let now = Instant::now();
    let fresh = |t: &Instant| now.duration_since(*t) < Duration::from_secs(60);
    if g.recent.len() > 10_000 {
        g.recent.retain(|_, times| times.back().is_some_and(fresh));
    }
    let times = g.recent.entry(ip).or_default();
    while times.front().is_some_and(|t| !fresh(t)) {
        times.pop_front();
    }
    if times.len() >= per_minute {
        return Err(Refused::TooFast);
    }
    times.push_back(now);
    if g.places.iter().filter(|p| p.ip == ip).count() >= per_ip {
        return Err(Refused::TooMany);
    }
    if g.places.len() >= most_connections() && !g.make_way() {
        return Err(Refused::Full);
    }
    let place = Arc::new(Place { ip, signed_in: Default::default(), leave: Default::default() });
    g.places.push(place.clone());
    Ok(Pass { gate: gate.clone(), place })
}

/// Someone who cannot come in is told why, if that costs no more than a moment.
async fn turn_away<S: AsyncWrite + Unpin>(mut stream: S, why: Refused) {
    let text = format!("{}\r\n", why.words());
    tokio::time::timeout(Duration::from_secs(5), async {
        stream.write_all(text.as_bytes()).await.ok();
        stream.shutdown().await.ok();
    }).await.ok();
}

async fn connection<S>(stream: S, id: u64, place: Arc<Place>, game: std::sync::mpsc::Sender<driver::Event>)
where
    S: AsyncRead + AsyncWrite + Send + 'static,
{
    let (read, mut write) = tokio::io::split(stream);
    let (out, mut outbox) = mpsc::channel::<Vec<u8>>(256);
    let mut writer = tokio::spawn(async move {
        let mut packer: Option<telnet::Compressor> = None;
        while let Some(bytes) = outbox.recv().await {
            // the client agreed to compression: the start mark goes plain, everything after is packed
            let bytes = match &mut packer {
                Some(p) => p.pack(&bytes),
                None => {
                    if bytes == telnet::START_COMPRESSION {
                        packer = Some(telnet::Compressor::new());
                    }
                    bytes
                }
            };
            let sent = async {
                write.write_all(&bytes).await?;
                write.flush().await
            };
            // a client that stops reading is dropped
            if !matches!(tokio::time::timeout(Duration::from_secs(30), sent).await, Ok(Ok(()))) {
                break;
            }
        }
        write.shutdown().await.ok();
    });
    let replies = out.downgrade();
    out.try_send(telnet::OFFER.to_vec()).ok();
    if game.send(driver::Event::Connect { id, out, ip: place.ip, place: place.clone() }).is_err() {
        return;
    }
    let mut reader = BufReader::new(read);
    let mut tn = telnet::Telnet::default();
    let pause = command_pause();
    // (who sits still for long is the mudlib's business: idle_minutes in rules.txt)
    loop {
        tokio::select! {
            input = tn.next(&mut reader, &replies, line_length()) => match input {
                Some(telnet::Input::Line(line)) => {
                    if game.send(driver::Event::Line { id, line }).is_err() { break; }
                    tokio::time::sleep(pause).await;
                }
                Some(info) => {
                    let event = match info {
                        telnet::Input::Gmcp => driver::Event::Gmcp { id },
                        telnet::Input::Mssp => driver::Event::Mssp { id },
                        telnet::Input::Size(w, h) => driver::Event::Client { id, info: vec![("width".into(), w.to_string()), ("height".into(), h.to_string())] },
                        telnet::Input::Terminal(t) => driver::Event::Client { id, info: vec![("terminal".into(), t)] },
                        telnet::Input::Mtts(f) => driver::Event::Client { id, info: vec![("mtts".into(), f.to_string())] },
                        telnet::Input::Eor => driver::Event::Client { id, info: vec![("eor".into(), "1".into())] },
                        telnet::Input::Line(_) => unreachable!(),
                    };
                    if game.send(event).is_err() { break; }
                }
                None => break,
            },
            _ = place.leave.notified() => {
                if let Some(o) = replies.upgrade() {
                    o.try_send(format!("\r\n{}\r\n", words::say("engine_made_way", &[])).into_bytes()).ok();
                }
                break;
            }
            // the game dropped the connection
            _ = &mut writer => break,
        }
    }
    game.send(driver::Event::Gone { id }).ok();
}

/// Gives players a moment's notice before a restart, if MUD_SHUTDOWN_WARNING says how long.
async fn warn_players(game: &std::sync::mpsc::Sender<driver::Event>) {
    let mut left = number("MUD_SHUTDOWN_WARNING", 0).min(300);
    while left > 0 {
        let (heard, answer) = std::sync::mpsc::channel();
        if game.send(driver::Event::Warn { seconds: left, heard }).is_err() {
            return;
        }
        if !tokio::task::block_in_place(|| answer.recv_timeout(Duration::from_secs(5))).unwrap_or(false) {
            return; // nobody to wait for
        }
        // warned again for the last ten seconds
        let wait = if left > 10 { left - 10 } else { left };
        tokio::time::sleep(Duration::from_secs(wait)).await;
        left -= wait;
    }
}

// ---------- the web client ----------
// The browser page at /play talks to the game over a WebSocket at /play/ws. A browser is one more
// connection, held to the same limits per address. Each text message is a typed line; a message
// starting with \x01 tells the game about the browser ("\x01size 120 40", "\x01reader 1").

const PLAY_PAGE: &str = include_str!("../web/client.html");

/// The page, under the game's name: the game's own (game/web/client.html in its lib) or the one built in.
async fn play_page(axum::extract::State(play): axum::extract::State<Arc<WebPlay>>) -> axum::response::Response {
    use axum::response::IntoResponse;
    let name = play.name.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;");
    let own = words::read_text(&play.files.join("client.html")).ok();
    let page = own.as_deref().unwrap_or(PLAY_PAGE).replace("<title>MudForge</title>", &format!("<title>{name}</title>"));
    // no other site may show the page inside its own, unless MUD_WEB_ALLOW names it
    let frames = format!("frame-ancestors 'self' {}", play.allow.join(" "));
    let mut answer = axum::response::Html(page).into_response();
    for (header, value) in [("content-security-policy", frames.trim_end()), ("x-content-type-options", "nosniff"), ("referrer-policy", "same-origin")] {
        if let Ok(value) = axum::http::HeaderValue::from_str(value) {
            answer.headers_mut().insert(header, value);
        }
    }
    answer
}

/// A file beside the game's own page: pictures, a style sheet, a script, a font.
async fn play_file(
    axum::extract::State(play): axum::extract::State<Arc<WebPlay>>,
    axum::extract::Path(name): axum::extract::Path<String>,
) -> axum::response::Response {
    use axum::response::IntoResponse;
    let kind = match name.rsplit_once('.').map(|(_, end)| end) {
        Some("png") => "image/png",
        Some("jpg" | "jpeg") => "image/jpeg",
        Some("webp") => "image/webp",
        Some("svg") => "image/svg+xml",
        Some("ico") => "image/x-icon",
        Some("css") => "text/css; charset=utf-8",
        Some("js") => "text/javascript; charset=utf-8",
        Some("woff2") => "font/woff2",
        Some("mp3") => "audio/mpeg",
        Some("ogg") => "audio/ogg",
        _ => "",
    };
    // one plain name in that one folder, never a path
    let plain = !name.starts_with('.') && name.chars().all(|c| c.is_ascii_alphanumeric() || "._-".contains(c));
    match (plain && !kind.is_empty()).then(|| play.files.join(&name)) {
        Some(path) => match std::fs::read(path) {
            Ok(bytes) => ([(axum::http::header::CONTENT_TYPE, kind)], bytes).into_response(),
            Err(_) => axum::http::StatusCode::NOT_FOUND.into_response(),
        },
        None => axum::http::StatusCode::NOT_FOUND.into_response(),
    }
}

struct WebPlay {
    name: String,
    /// the game's own page and its pictures
    files: std::path::PathBuf,
    game: std::sync::mpsc::Sender<driver::Event>,
    gate: Arc<Mutex<Gate>>,
    ids: Arc<std::sync::atomic::AtomicU64>,
    per_ip: usize,
    per_minute: usize,
    /// behind a proxy (the ingress): the player's address is the last one it added to X-Forwarded-For
    trust_proxy: bool,
    /// other sites that may show the page or connect from theirs, such as https://my-mud.example
    allow: Vec<String>,
}

/// A browser says which site a page came from. Only our own page may connect, and those of the sites in MUD_WEB_ALLOW; a program
/// that is no browser says nothing.
fn own_page(play: &WebPlay, headers: &axum::http::HeaderMap) -> bool {
    let text = |name: &str| headers.get(name).and_then(|v| v.to_str().ok()).map(|v| v.trim().to_ascii_lowercase());
    let Some(origin) = text("origin") else { return true };
    if play.allow.contains(&origin) {
        return true;
    }
    let site = origin.split_once("://").map_or("", |(_, host)| host);
    // the port that goes without saying may be left out on either side
    let bare = |h: &str| h.trim_end_matches(":443").trim_end_matches(":80").to_string();
    let mut hosts = vec![text("host")];
    if play.trust_proxy {
        hosts.push(text("x-forwarded-host"));
    }
    !site.is_empty() && hosts.into_iter().flatten().any(|h| bare(&h) == bare(site))
}

fn web_ip(play: &WebPlay, peer: SocketAddr, headers: &axum::http::HeaderMap) -> IpAddr {
    if play.trust_proxy {
        // the last line of that name: some proxies add their own under one that the player sent
        let forwarded = headers.get_all("x-forwarded-for").iter().next_back().and_then(|v| v.to_str().ok()).and_then(|v| v.rsplit(',').next());
        if let Some(ip) = forwarded.and_then(|v| v.trim().parse::<IpAddr>().ok()) {
            return address_block(ip);
        }
    }
    address_block(peer.ip())
}

async fn play_ws(
    ws: axum::extract::ws::WebSocketUpgrade,
    axum::extract::State(play): axum::extract::State<Arc<WebPlay>>,
    axum::extract::ConnectInfo(peer): axum::extract::ConnectInfo<SocketAddr>,
    headers: axum::http::HeaderMap,
) -> axum::response::Response {
    use axum::response::IntoResponse;
    if !own_page(&play, &headers) {
        return axum::http::StatusCode::FORBIDDEN.into_response();
    }
    let ip = web_ip(&play, peer, &headers);
    let pass = match admit(&play.gate, ip, play.per_ip, play.per_minute) {
        Ok(pass) => pass,
        // a page never sees the answer to a refused socket, so a full game says it over one
        Err(Refused::Full) => return ws.on_upgrade(|mut socket| async move {
            let text = format!("{}\r\n", Refused::Full.words());
            tokio::time::timeout(Duration::from_secs(5), async {
                socket.send(axum::extract::ws::Message::Binary(text.into_bytes().into())).await.ok();
                socket.send(axum::extract::ws::Message::Close(None)).await.ok();
            }).await.ok();
        }),
        Err(why) => return (axum::http::StatusCode::TOO_MANY_REQUESTS, why.words()).into_response(),
    };
    let id = play.ids.fetch_add(1, std::sync::atomic::Ordering::Relaxed) + 1;
    let game = play.game.clone();
    ws.max_message_size(telnet::most_bytes(line_length())).on_upgrade(move |socket| async move {
        web_connection(socket, id, pass.place.clone(), game).await;
        drop(pass);
    })
}

async fn web_connection(mut socket: axum::extract::ws::WebSocket, id: u64, place: Arc<Place>, game: std::sync::mpsc::Sender<driver::Event>) {
    use axum::extract::ws::Message;
    let (out, mut outbox) = mpsc::channel::<Vec<u8>>(256);
    if game.send(driver::Event::Connect { id, out, ip: place.ip, place: place.clone() }).is_err() {
        return;
    }
    // a browser takes GMCP, colour in full and UTF-8 (MTTS 1 + 4 + 8 + 256)
    game.send(driver::Event::Gmcp { id }).ok();
    game.send(driver::Event::Client { id, info: vec![("terminal".into(), "MUDFORGE-WEB".into()), ("mtts".into(), "269".into())] }).ok();
    let pause = command_pause();
    let mut last = Instant::now().checked_sub(pause).unwrap_or_else(Instant::now);
    // A ping now and then: it keeps a proxy from closing a quiet connection, and a browser that no longer answers is gone.
    let mut ping = tokio::time::interval_at(tokio::time::Instant::now() + Duration::from_secs(45), Duration::from_secs(45));
    let mut unanswered = 0;
    loop {
        tokio::select! {
            _ = place.leave.notified() => {
                socket.send(Message::Binary(format!("\r\n{}\r\n", words::say("engine_made_way", &[])).into_bytes().into())).await.ok();
                break;
            }
            _ = ping.tick() => {
                unanswered += 1;
                if unanswered > 3 { break; }
                if !matches!(tokio::time::timeout(Duration::from_secs(30), socket.send(Message::Ping(Default::default()))).await, Ok(Ok(()))) { break; }
            }
            incoming = socket.recv() => {
                unanswered = 0;
                let text = match incoming {
                    Some(Ok(Message::Text(t))) => t.to_string(),
                    Some(Ok(Message::Ping(_) | Message::Pong(_))) => continue,
                    _ => break,
                };
                if let Some(control) = text.strip_prefix('\x01') {
                    let words: Vec<&str> = control.split_whitespace().collect();
                    let info = match words.as_slice() {
                        ["size", w, h] => vec![("width".to_string(), w.parse::<u16>().unwrap_or(80).to_string()), ("height".to_string(), h.parse::<u16>().unwrap_or(24).to_string())],
                        ["reader", on] => vec![("mtts".to_string(), if *on == "1" { "333" } else { "269" }.to_string())],
                        _ => vec![],
                    };
                    if !info.is_empty() && game.send(driver::Event::Client { id, info }).is_err() { break; }
                    continue;
                }
                // an empty message is an empty line (Enter on nothing), which the game needs too
                let lines: Vec<&str> = if text.is_empty() { vec![""] } else { text.lines().take(5).collect() };
                for line in lines {
                    // no faster than over telnet
                    let wait = pause.saturating_sub(last.elapsed());
                    tokio::time::sleep(wait).await;
                    last = Instant::now();
                    let mut line: String = line.chars().filter(|c| !c.is_control()).collect();
                    if let Some((end, _)) = line.char_indices().nth(line_length()) {
                        line.truncate(end);
                        let cut = format!("{}\r\n", words::say("engine_line_cut", &[&line_length().to_string()]));
                        socket.send(Message::Binary(cut.into_bytes().into())).await.ok();
                    }
                    if game.send(driver::Event::Line { id, line: line.trim_end().to_string() }).is_err() { break; }
                }
            }
            bytes = outbox.recv() => match bytes {
                Some(b) => {
                    if !matches!(tokio::time::timeout(Duration::from_secs(30), socket.send(Message::Binary(b.into()))).await, Ok(Ok(()))) { break; }
                }
                None => break, // the game dropped the connection
            },
        }
    }
    socket.send(Message::Close(None)).await.ok();
    game.send(driver::Event::Gone { id }).ok();
}

fn tls_acceptor(cert: &str, key: &str) -> Result<TlsAcceptor, Box<dyn std::error::Error>> {
    let certs = CertificateDer::pem_file_iter(cert)?.collect::<Result<Vec<_>, _>>()?;
    let key = PrivateKeyDer::from_pem_file(key)?;
    let provider = Arc::new(rustls::crypto::aws_lc_rs::default_provider());
    let config = rustls::ServerConfig::builder_with_provider(provider)
        .with_safe_default_protocol_versions()?
        .with_no_client_auth()
        .with_single_cert(certs, key)?;
    Ok(TlsAcceptor::from(Arc::new(config)))
}

/// Takes up a renewed certificate without a restart: who is connected stays, who comes next gets the new one.
async fn renew_tls(cert: String, key: String, current: Arc<std::sync::RwLock<TlsAcceptor>>) {
    let stamp = |path: &str| std::fs::metadata(path).and_then(|m| m.modified()).ok();
    let mut known = (stamp(&cert), stamp(&key));
    let mut told = None;
    loop {
        tokio::time::sleep(Duration::from_secs(number("MUD_TLS_CHECK", 60).max(1))).await;
        let now = (stamp(&cert), stamp(&key));
        if now == known {
            continue;
        }
        match tls_acceptor(&cert, &key) {
            Ok(new) => {
                if let Ok(mut c) = current.write() {
                    *c = new;
                }
                known = now;
                println!("the renewed certificate is in use");
            }
            // the two files may not both be there yet: the old one stays, and the next look tries again
            Err(e) => {
                if told != Some(now) {
                    eprintln!("the certificate changed but cannot be used ({e}); the old one stays");
                    told = Some(now);
                }
            }
        }
    }
}

#[tokio::main]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    check_settings();
    let bind = env("MUD_BIND", "127.0.0.1:4000");
    let tls = match (env("MUD_TLS_CERT", ""), env("MUD_TLS_KEY", "")) {
        (c, k) if c.is_empty() && k.is_empty() => None,
        (c, k) => {
            let current = Arc::new(std::sync::RwLock::new(tls_acceptor(&c, &k)?));
            tokio::spawn(renew_tls(c, k, current.clone()));
            Some(current)
        }
    };
    let lib = PathBuf::from(env("MUD_LIB", "lib"));
    words::load(&lib);
    backup::lock(&lib)?;
    let admin = env("MUD_ADMIN", "").to_lowercase();
    let per_ip = number("MUD_IP_CONNECTIONS", 5) as usize;
    let per_minute = number("MUD_IP_PER_MINUTE", 20) as usize;
    // (these are asked for later, but a mistake in them should show now)
    most_connections(); line_length(); command_pause(); number("MUD_SHUTDOWN_WARNING", 0); number("MUD_TLS_CHECK", 60);

    // Passwords must not cross a network unencrypted by accident.
    let plain = TcpListener::bind(&bind).await?;
    if !plain.local_addr()?.ip().is_loopback() && env("MUD_ALLOW_PLAINTEXT", "") != "1" {
        return Err("MUD_BIND is not a loopback address. Use TLS (MUD_TLS_CERT, MUD_TLS_KEY), or set MUD_ALLOW_PLAINTEXT=1".into());
    }
    let secure = match &tls {
        Some(_) => Some(TcpListener::bind(env("MUD_TLS_BIND", "0.0.0.0:4443")).await?),
        None => None,
    };

    // Sign-in with Google or Microsoft needs a small web page next to the game.
    let sign_in = oidc::Oidc::from_env()?.map(Arc::new);
    let web_sign_in = sign_in.clone();

    // Numbers for Prometheus, on a port of their own that is not published to players.
    let metrics_bind = env("MUD_METRICS_BIND", "");
    if !metrics_bind.is_empty() {
        let listener = TcpListener::bind(&metrics_bind).await?;
        println!("Metrics on {}/metrics", listener.local_addr()?);
        let app = axum::Router::new().route("/metrics", axum::routing::get(|| async { metrics::render() }));
        tokio::spawn(async move {
            if let Err(e) = axum::serve(listener, app).await {
                eprintln!("metrics page stopped: {e}");
            }
        });
    }

    let mailer = mail::Mailer::from_env()?.map(Arc::new);
    if let Some(m) = &mailer {
        println!("Sending mail through {}", m.server);
    }

    let game_name = driver::Driver::setting(&lib, "name").unwrap_or_else(|| "MudForge".into());
    let web_files = std::path::Path::new(&lib).join("game/web");

    // The game runs on its own thread, with a large stack for the recursive interpreter.
    let (tx, rx) = std::sync::mpsc::channel();
    let (ready_tx, ready_rx) = std::sync::mpsc::channel();
    let (runtime, events) = (tokio::runtime::Handle::current(), tx.clone());
    let (done_tx, mut done) = mpsc::channel::<()>(1);
    let builder = std::thread::Builder::new().stack_size(64 * 1024 * 1024);
    let thread = builder.spawn(move || {
        match driver::Driver::new(lib, admin, events, runtime) {
            Ok(mut d) => {
                d.auth = sign_in;
                d.mail = mailer;
                ready_tx.send(Ok(())).ok();
                d.run(rx);
            }
            Err(e) => {
                ready_tx.send(Err(e)).ok();
            }
        }
        drop(done_tx);
    })?;
    ready_rx.recv()??;

    let ticker = tx.clone();
    tokio::spawn(async move {
        let mut every = tokio::time::interval(Duration::from_millis(100));
        loop {
            every.tick().await;
            if ticker.send(driver::Event::Tick).is_err() {
                break;
            }
        }
    });

    println!("MudForge listening on {bind}{}", secure.as_ref().map_or(String::new(), |s| {
        format!(" and, with TLS, {}", s.local_addr().map_or_else(|_| "?".into(), |a| a.to_string()))
    }));
    let gate = Arc::new(Mutex::new(Gate::default()));
    // so many at a time are told why they cannot come in; the others just are not let in
    let told = Arc::new(tokio::sync::Semaphore::new(20));
    let ids = Arc::new(std::sync::atomic::AtomicU64::new(0));

    // The web side: the sign-in page (if configured) and the web client, on MUD_WEB_BIND.
    let web_bind = env("MUD_WEB_BIND", if web_sign_in.is_some() { "127.0.0.1:8080" } else { "" });
    if !web_bind.is_empty() {
        let web = TcpListener::bind(&web_bind).await?;
        let play = Arc::new(WebPlay { name: game_name, files: web_files, game: tx.clone(), gate: gate.clone(), ids: ids.clone(), per_ip, per_minute, trust_proxy: env("MUD_WEB_TRUST_PROXY", "") == "1",
            allow: env("MUD_WEB_ALLOW", "").split([',', ' ']).map(|a| a.trim().trim_end_matches('/').to_ascii_lowercase()).filter(|a| a.starts_with("http") && !a.contains(';')).collect() });
        let mut app = axum::Router::new()
            .route("/play", axum::routing::get(play_page))
            .route("/play/", axum::routing::get(play_page))
            .route("/play/ws", axum::routing::get(play_ws))
            .route("/play/files/{name}", axum::routing::get(play_file))
            .with_state(play);
        match &web_sign_in {
            Some(oidc) => {
                println!("Sign-in page ({}) and web client on {}", oidc.names().join(", "), web.local_addr()?);
                app = app.merge(oidc::router(oidc.clone()));
            }
            None => {
                println!("Web client on {}/play", web.local_addr()?);
                app = app.route("/healthz", axum::routing::get(|| async { "ok" }));
            }
        }
        tokio::spawn(async move {
            if let Err(e) = axum::serve(web, app.into_make_service_with_connect_info::<SocketAddr>()).await {
                eprintln!("web page stopped: {e}");
            }
        });
    }
    let ctrl_c = tokio::signal::ctrl_c();
    tokio::pin!(ctrl_c);
    #[cfg(unix)]
    let mut terminate = tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate())?;
    loop {
        #[cfg(unix)]
        let stopped = terminate.recv();
        #[cfg(not(unix))]
        let stopped = std::future::pending::<Option<()>>();
        let accepted: (std::io::Result<(TcpStream, SocketAddr)>, bool) = tokio::select! {
            _ = &mut ctrl_c => break,
            _ = stopped => {
                warn_players(&tx).await;
                break;
            }
            _ = done.recv() => break, // the mudlib called shutdown()
            a = plain.accept() => (a, false),
            a = async { match &secure { Some(l) => l.accept().await, None => std::future::pending().await } } => (a, true),
        };
        let (Ok((stream, peer)), encrypted) = accepted else {
            tokio::time::sleep(Duration::from_millis(100)).await;
            continue;
        };
        let ip = address_block(peer.ip());
        // someone whose line is cut without a goodbye is noticed, even when the game has nothing to say to them
        let alive = socket2::TcpKeepalive::new().with_time(Duration::from_secs(120)).with_interval(Duration::from_secs(30));
        socket2::SockRef::from(&stream).set_tcp_keepalive(&alive).ok();
        // whichever certificate counts now
        let acceptor = tls.as_ref().filter(|_| encrypted).and_then(|t| t.read().ok().map(|a| a.clone()));
        let pass = match admit(&gate, ip, per_ip, per_minute) {
            Ok(pass) => pass,
            Err(Refused::TooFast) => continue,
            Err(why) => {
                if let Ok(turn) = told.clone().try_acquire_owned() {
                    tokio::spawn(async move {
                        let _turn = turn;
                        match acceptor {
                            Some(a) => if let Ok(Ok(stream)) = tokio::time::timeout(Duration::from_secs(5), a.accept(stream)).await {
                                turn_away(stream, why).await;
                            },
                            None => turn_away(stream, why).await,
                        }
                    });
                }
                continue;
            }
        };
        let id = ids.fetch_add(1, std::sync::atomic::Ordering::Relaxed) + 1;
        let tx = tx.clone();
        tokio::spawn(async move {
            let place = pass.place.clone();
            match acceptor {
                Some(acceptor) => {
                    let handshake = tokio::time::timeout(Duration::from_secs(10), acceptor.accept(stream));
                    if let Ok(Ok(stream)) = handshake.await {
                        connection(stream, id, place, tx).await;
                    }
                }
                None => connection(stream, id, place, tx).await,
            }
            drop(pass);
        });
    }
    println!("Saving and shutting down.");
    tx.send(driver::Event::Shutdown).ok();
    thread.join().ok();
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::{apart, is_service, SETTINGS};

    #[test]
    fn settings() {
        assert_eq!(apart("MUD_CONECTIONS", "MUD_CONNECTIONS"), 1);
        assert_eq!(apart("MUD_BIND", "MUD_BIND"), 0);
        assert!(is_service("MUD_SERVICE_HOST", "10.0.0.1") && is_service("MUD_PORT", "tcp://10.0.0.1:4443") && is_service("MUD_PORT_4443_TCP", "x"));
        assert!(!is_service("MUD_SMTP_PORT", "587") && !is_service("MUD_CONECTIONS", "5"));
        // every name the engine asks for is in the list
        let code = [include_str!("main.rs"), include_str!("mail.rs"), include_str!("oidc.rs"), include_str!("backup.rs"), include_str!("driver/mod.rs"),
            include_str!("driver/efun/mod.rs"), include_str!("driver/efun/services.rs"), include_str!("driver/efun/files.rs"), include_str!("driver/efun/players.rs"),
            include_str!("driver/content.rs"), include_str!("driver/kv.rs"), include_str!("driver/store.rs")].concat();
        for word in code.split('"').filter(|w| w.starts_with("MUD_") && w.len() > 4 && w.chars().all(|c| c.is_ascii_uppercase() || c == '_')) {
            let known = SETTINGS.contains(&word) || SETTINGS.iter().any(|s| s.starts_with(&format!("{word}_CLIENT")));
            assert!(known || word == "MUD_CONECTIONS" || word == "MUD_SERVICE_HOST", "{word} is not in SETTINGS");
        }
    }
}
