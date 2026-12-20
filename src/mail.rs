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
const PER_ADDRESS: usize = 5; // an hour
const PER_PLAYER_IP: usize = 10; // an hour
const PER_DAY: usize = 400; // a free Gmail account allows 500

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
        Ok(Some(Mailer { transport: builder.build(), from, state: Default::default(), server: format!("{host}:{port}") }))
    }

    /// Makes a code and returns the message to send, or None if a limit says no.
    pub fn prepare(&self, purpose: &str, name: &str, address: &str, ip: IpAddr) -> Option<Message> {
        let to: Mailbox = address.parse().ok()?;
        let mut state = self.state.lock().unwrap();
        state.sent.retain(|s| s.0.elapsed() < DAY);
        state.codes.retain(|_, c| c.created.elapsed() < LIFETIME);
        let recent = |f: &dyn Fn(&(Instant, String, IpAddr)) -> bool, age: Duration| {
            state.sent.iter().filter(|s| s.0.elapsed() < age && f(s)).count()
        };
        if recent(&|s| s.1 == address, PAUSE) > 0
            || recent(&|s| s.1 == address, HOUR) >= PER_ADDRESS
            || recent(&|s| s.2 == ip, HOUR) >= PER_PLAYER_IP
            || state.sent.len() >= PER_DAY
        {
            return None;
        }
        let code = short_code();
        let (subject, what, how) = match purpose {
            "reset" => ("password reset", "reset the password of", "Type it at the Code: prompt."),
            _ => ("confirm your email", "confirm the email address of", "In the game, type: verify <code>"),
        };
        let message = Message::builder()
            .from(self.from.clone())
            .to(to)
            .subject(format!("MudForge: {subject}"))
            .header(ContentType::TEXT_PLAIN)
            .body(format!(
                "Your code to {what} the MudForge character \"{name}\":\n\n    {code}\n\n{how}\n\
                 It works for 15 minutes. If you did not ask for this, ignore it and tell nobody the code.\n"
            ))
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
