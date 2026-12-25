//! Codes by email, to confirm an address or to reset a forgotten password.
//! Sending goes through any SMTP server; for Gmail use an app password.
use lettre::message::{header::ContentType, Mailbox};
use lettre::transport::smtp::authentication::Credentials;
use lettre::{AsyncSmtpTransport, AsyncTransport, Message, Tokio1Executor};
use std::collections::HashMap;
use std::net::IpAddr;
use std::sync::Mutex;
use std::time::{Duration, Instant};

const LIFETIME: Duration = Duration::from_secs(900);
const HOUR: Duration = Duration::from_secs(3600);
const DAY: Duration = Duration::from_secs(86400);
/// limits, so the game cannot be used to flood someone or get the mail account blocked
const PAUSE: Duration = Duration::from_secs(60);

struct Code {
    code: String,
    address: String,
    created: Instant,
    wrong: u32,
}

#[derive(Default)]
struct State {
    codes: HashMap<(String, String), Code>,
    sent: Vec<(Instant, String, IpAddr)>,
}

pub enum Check {
    /// the address the code was sent to
    Right(String),
    Wrong,
    Gone,
}

pub struct Mailer {
    transport: AsyncSmtpTransport<Tokio1Executor>,
    from: Mailbox,
    state: Mutex<State>,
    /// letters to one address in an hour, for one player's address in an hour, and in a day (a free Gmail account allows 500)
    per_address: usize,
    per_player: usize,
    per_day: usize,
    pub server: String,
}

fn short_code() -> String {
    const ALPHABET: &[u8] = b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    let mut bytes = [0u8; 8];
    getrandom::fill(&mut bytes).expect("no randomness available");
    bytes.iter().map(|b| ALPHABET[*b as usize % ALPHABET.len()] as char).collect()
}

impl Mailer {
    /// None when no mail server is configured.
    pub fn from_env() -> Result<Option<Mailer>, String> {
        let env = |name: &str| std::env::var(name).unwrap_or_default();
        let host = env("MUD_SMTP_HOST");
        if host.is_empty() {
            return Ok(None);
        }
        let port: u16 = match env("MUD_SMTP_PORT") {
            p if p.is_empty() => 587,
            p => p.parse().map_err(|_| "MUD_SMTP_PORT is not a number")?,
        };
        let user = env("MUD_SMTP_USER");
        let mut password = env("MUD_SMTP_PASSWORD");
        // Google shows app passwords in groups of four
        if host == "smtp.gmail.com" {
            password.retain(|c| !c.is_whitespace());
        }
        let from = match env("MUD_SMTP_FROM") {
            f if f.is_empty() => user.clone(),
            f => f,
        };
        let from: Mailbox = from.parse().map_err(|_| "set MUD_SMTP_FROM or MUD_SMTP_USER to an email address")?;
        // encrypted, except to a server on this computer (testing, or a local relay)
        let builder = if host == "127.0.0.1" || host == "localhost" {
            Ok(AsyncSmtpTransport::<Tokio1Executor>::builder_dangerous(host.as_str()))
        } else if port == 465 {
            AsyncSmtpTransport::<Tokio1Executor>::relay(&host)
        } else {
            AsyncSmtpTransport::<Tokio1Executor>::starttls_relay(&host)
        };
        let mut builder = builder.map_err(|e| e.to_string())?.port(port).timeout(Some(Duration::from_secs(20)));
        if !user.is_empty() {
            builder = builder.credentials(Credentials::new(user, password));
        }
        Ok(Some(Mailer { transport: builder.build(), from, state: Default::default(),
            per_address: crate::number("MUD_MAIL_PER_ADDRESS", 5) as usize, per_player: crate::number("MUD_MAIL_PER_PLAYER", 10) as usize,
            per_day: crate::number("MUD_MAIL_PER_DAY", 400) as usize, server: format!("{host}:{port}") }))
    }

    /// Makes a code and returns the message to send, or None if a limit says no.
    /// `text` is the subject and the letter, from the game's messages; {code} in the letter is where the code goes.
    pub fn prepare(&self, purpose: &str, name: &str, address: &str, ip: IpAddr, text: (&str, &str)) -> Option<Message> {
        let to: Mailbox = address.parse().ok()?;
        let mut state = self.state.lock().unwrap();
        state.sent.retain(|s| s.0.elapsed() < DAY);
        state.codes.retain(|_, c| c.created.elapsed() < LIFETIME);
        let recent = |f: &dyn Fn(&(Instant, String, IpAddr)) -> bool, age: Duration| {
            state.sent.iter().filter(|s| s.0.elapsed() < age && f(s)).count()
        };
        if recent(&|s| s.1 == address, PAUSE) > 0
            || recent(&|s| s.1 == address, HOUR) >= self.per_address
            || recent(&|s| s.2 == ip, HOUR) >= self.per_player
            || state.sent.len() >= self.per_day
        {
            return None;
        }
        let code = short_code();
        let message = Message::builder()
            .from(self.from.clone())
            .to(to)
            .subject(text.0.replace(['\r', '\n'], " "))
            .header(ContentType::TEXT_PLAIN)
            .body(if text.1.contains("{code}") { text.1.replace("{code}", &code) } else { format!("{}\n\n{code}\n", text.1) })
            .ok()?;
        state.sent.push((Instant::now(), address.to_string(), ip));
        state.codes.insert((purpose.to_string(), name.to_string()),
            Code { code, address: address.to_string(), created: Instant::now(), wrong: 0 });
        Some(message)
    }

    pub async fn deliver(&self, message: Message) {
        if let Err(e) = self.transport.send(message).await {
            eprintln!("mail: {e}");
        }
    }

    /// A code works once; five wrong guesses throw it away.
    pub fn check(&self, purpose: &str, name: &str, typed: &str) -> Check {
        let mut state = self.state.lock().unwrap();
        state.codes.retain(|_, c| c.created.elapsed() < LIFETIME);
        let key = (purpose.to_string(), name.to_string());
        let Some(c) = state.codes.get_mut(&key) else { return Check::Gone };
        if c.code == typed.trim().to_ascii_uppercase() {
            return Check::Right(state.codes.remove(&key).unwrap().address);
        }
        c.wrong += 1;
        if c.wrong >= 5 {
            state.codes.remove(&key);
        }
        Check::Wrong
    }
}
