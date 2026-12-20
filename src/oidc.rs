//! Sign-in with Google or Microsoft for people playing in a text client.
//! The game shows a link; the browser does the authorization code flow (with PKCE) against the
//! provider; the page then shows a short code which the player types back into the game. The code
//! ties the browser to that one game session, so a link sent to someone else gains nothing
//! unless they read the code back to the sender.
use axum::extract::{Path, Query, State};
use axum::http::{header, HeaderMap, StatusCode};
use axum::response::{Html, IntoResponse, Response};
use axum::routing::get;
use axum::Router;
use base64::{engine::general_purpose::URL_SAFE_NO_PAD, Engine};
use jsonwebtoken::{jwk::JwkSet, Algorithm, DecodingKey, Validation};
use serde_json::Value as Json;
use sha2::{Digest, Sha256};
use std::collections::HashMap;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

const LIFETIME: Duration = Duration::from_secs(600);
const MAX_PENDING: usize = 500;
/// tenant of personal Microsoft accounts
const MS_PERSONAL: &str = "9188040d-6c67-4c5b-b112-36a304b66dad";

struct Provider {
    client_id: String,
    client_secret: String,
    issuer: String,
}

#[derive(Clone)]
pub struct Identity {
    pub provider: &'static str,
    /// stable key for this person at this provider
    pub key: String,
    pub email: String,
    /// true only when the provider vouches that the person owns the address
    pub verified: bool,
}

struct Pending {
    owner: u64,
    provider: &'static str,
    created: Instant,
    verifier: String,
    nonce: String,
    cookie: String,
    opened: bool,
    exchanging: bool,
    result: Option<(String, Identity)>,
    wrong: u32,
}

pub enum Confirm {
    Done(Identity),
    Waiting,
    Gone,
}

pub struct Oidc {
    providers: HashMap<&'static str, Provider>,
    base: String,
    ms_tenant: String,
    pending: Mutex<HashMap<String, Pending>>,
    http: reqwest::Client,
}

fn random(n: usize) -> String {
    let mut bytes = vec![0u8; n];
    getrandom::fill(&mut bytes).expect("no randomness available");
    URL_SAFE_NO_PAD.encode(bytes)
}

/// Eight characters without look-alikes.
fn short_code() -> String {
    const ALPHABET: &[u8] = b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    let mut bytes = [0u8; 8];
    getrandom::fill(&mut bytes).expect("no randomness available");
    bytes.iter().map(|b| ALPHABET[*b as usize % ALPHABET.len()] as char).collect()
}

fn encode(s: &str) -> String {
    s.bytes()
        .map(|b| match b {
            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'.' | b'_' | b'~' => (b as char).to_string(),
            _ => format!("%{b:02X}"),
        })
        .collect()
}

/// https everywhere; plain http only for this computer (testing).
fn secure_url(url: &str) -> bool {
    url.starts_with("https://") || url.starts_with("http://127.0.0.1:") || url.starts_with("http://localhost:")
}

impl Oidc {
    /// None when no provider is configured.
    pub fn from_env() -> Result<Option<Oidc>, String> {
        let env = |name: &str| std::env::var(name).unwrap_or_default();
        let tenant = match env("MUD_MS_TENANT") {
            t if t.is_empty() => "common".to_string(),
            t => t,
        };
        let mut providers = HashMap::new();
        for (name, prefix, issuer) in [
            ("google", "MUD_GOOGLE", "https://accounts.google.com".to_string()),
            ("microsoft", "MUD_MS", format!("https://login.microsoftonline.com/{tenant}/v2.0")),
        ] {
            let client_id = env(&format!("{prefix}_CLIENT_ID"));
            if client_id.is_empty() {
                continue;
            }
            let client_secret = env(&format!("{prefix}_CLIENT_SECRET"));
            if client_secret.is_empty() {
                return Err(format!("{prefix}_CLIENT_SECRET is missing"));
            }
            let issuer = match env(&format!("{prefix}_ISSUER")) {
                i if i.is_empty() => issuer,
                i => i,
            };
            if !secure_url(&issuer) {
                return Err(format!("{prefix}_ISSUER must use https"));
            }
            providers.insert(name, Provider { client_id, client_secret, issuer });
        }
        if providers.is_empty() {
            return Ok(None);
        }
        let base = env("MUD_WEB_URL").trim_end_matches('/').to_string();
        if !secure_url(&base) {
            return Err("MUD_WEB_URL must be set to the public https address of the sign-in page".into());
        }
        let http = reqwest::Client::builder()
            .timeout(Duration::from_secs(10))
            .redirect(reqwest::redirect::Policy::none())
            .build()
            .map_err(|e| e.to_string())?;
        Ok(Some(Oidc { providers, base, ms_tenant: tenant, pending: Mutex::new(HashMap::new()), http }))
    }

    pub fn names(&self) -> Vec<&'static str> {
        let mut names: Vec<_> = self.providers.keys().copied().collect();
        names.sort();
        names
    }

    /// Begins a sign-in for one game object and returns the link to show.
    pub fn start(&self, owner: u64, provider: &str) -> Option<String> {
        let (name, _) = self.providers.get_key_value(provider)?;
        let mut pending = self.pending.lock().unwrap();
        pending.retain(|_, p| p.created.elapsed() < LIFETIME && p.owner != owner);
        if pending.len() >= MAX_PENDING {
            return None;
        }
        let state = random(24);
        pending.insert(state.clone(), Pending {
            owner, provider: name, created: Instant::now(), verifier: random(32), nonce: random(24),
            cookie: random(24), opened: false, exchanging: false, result: None, wrong: 0,
        });
        Some(format!("{}/auth/start/{state}", self.base))
    }

    /// The code typed into the game. Three wrong guesses cancel the sign-in.
    pub fn confirm(&self, owner: u64, code: &str) -> Confirm {
        let mut pending = self.pending.lock().unwrap();
        pending.retain(|_, p| p.created.elapsed() < LIFETIME);
        let Some(state) = pending.iter().find(|(_, p)| p.owner == owner).map(|(s, _)| s.clone()) else {
            return Confirm::Gone;
        };
        let p = pending.get_mut(&state).unwrap();
        let typed = code.trim().to_ascii_uppercase();
        match &p.result {
            Some((expected, identity)) if *expected == typed => {
                let identity = identity.clone();
                pending.remove(&state);
                Confirm::Done(identity)
            }
            _ => {
                p.wrong += 1;
                if p.wrong >= 3 {
                    pending.remove(&state);
                    return Confirm::Gone;
                }
                Confirm::Waiting
            }
        }
    }

    async fn discover(&self, provider: &Provider) -> Result<Json, String> {
        let url = format!("{}/.well-known/openid-configuration", provider.issuer.trim_end_matches('/'));
        self.fetch(&url).await
    }

    async fn fetch(&self, url: &str) -> Result<Json, String> {
        if !secure_url(url) {
            return Err(format!("refusing insecure address {url}"));
        }
        let response = self.http.get(url).send().await.map_err(|e| e.to_string())?;
        response.error_for_status().map_err(|e| e.to_string())?.json().await.map_err(|e| e.to_string())
    }

    fn redirect_uri(&self) -> String {
        format!("{}/auth/callback", self.base)
    }

    /// Exchanges the authorization code and checks the ID token.
    async fn identify(&self, name: &'static str, code: &str, verifier: &str, nonce: &str) -> Result<Identity, String> {
        let provider = &self.providers[name];
        let config = self.discover(provider).await?;
        let text = |v: &Json, k: &str| v.get(k).and_then(Json::as_str).unwrap_or_default().to_string();
        let token_url = text(&config, "token_endpoint");
        if !secure_url(&token_url) {
            return Err("bad token endpoint".into());
        }
        let form = [
            ("grant_type", "authorization_code"), ("code", code), ("redirect_uri", &self.redirect_uri()),
            ("client_id", &provider.client_id), ("client_secret", &provider.client_secret), ("code_verifier", verifier),
        ];
        let response = self.http.post(&token_url).form(&form).send().await.map_err(|e| e.to_string())?;
        if !response.status().is_success() {
            return Err(format!("token endpoint answered {}", response.status()));
        }
        let body: Json = response.json().await.map_err(|e| e.to_string())?;
        let token = text(&body, "id_token");

        let keys: JwkSet = serde_json::from_value(self.fetch(&text(&config, "jwks_uri")).await?).map_err(|e| e.to_string())?;
        let kid = jsonwebtoken::decode_header(token.as_str()).map_err(|e| e.to_string())?.kid.ok_or("token has no key id")?;
        let key = DecodingKey::from_jwk(keys.find(&kid).ok_or("unknown signing key")?).map_err(|e| e.to_string())?;
        let mut rules = Validation::new(Algorithm::RS256);
        rules.set_audience(&[&provider.client_id]);
        rules.set_required_spec_claims(&["exp", "aud", "iss", "sub"]);
        let claims = jsonwebtoken::decode::<Json>(token.as_str(), &key, &rules).map_err(|e| e.to_string())?.claims;

        if text(&claims, "nonce") != nonce {
            return Err("nonce mismatch".into());
        }
        // Microsoft's multi-tenant metadata has a placeholder for the tenant in the issuer.
        let tenant = text(&claims, "tid");
        let issuer = text(&config, "issuer").replace("{tenantid}", &tenant);
        let found = text(&claims, "iss");
        if found != issuer && !(name == "google" && found == "accounts.google.com") {
            return Err("issuer mismatch".into());
        }
        let subject = text(&claims, "sub");
        if subject.is_empty() {
            return Err("token has no subject".into());
        }
        let email = text(&claims, "email").to_lowercase();
        let truth = |k: &str| matches!(claims.get(k), Some(Json::Bool(true))) || text(&claims, k) == "true" || text(&claims, k) == "1";
        // An email claim is not proof of ownership by itself.
        let (key, verified) = if name == "google" {
            (format!("google|{subject}"), truth("email_verified") && (email.ends_with("@gmail.com") || claims.get("hd").is_some()))
        } else {
            let own_tenant = self.ms_tenant.len() == 36 && self.ms_tenant.contains('-');
            if own_tenant && tenant != self.ms_tenant {
                return Err("account from another tenant".into());
            }
            (format!("microsoft|{tenant}|{subject}"), truth("xms_edov") || tenant == MS_PERSONAL || own_tenant)
        };
        Ok(Identity { provider: name, key, verified: verified && !email.is_empty(), email })
    }
}

fn page(status: StatusCode, title: &str, body: &str) -> Response {
    let html = format!(
        "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>{title}</title>\
         <body style='font:18px system-ui;max-width:28em;margin:3em auto;padding:0 1em'><h1>{title}</h1>{body}"
    );
    (status, [(header::CACHE_CONTROL, "no-store"), (header::REFERRER_POLICY, "no-referrer")], Html(html)).into_response()
}

fn failed(reason: &str) -> Response {
    page(StatusCode::BAD_REQUEST, "Sign-in failed", &format!("<p>{reason} Go back to the game and start again.</p>"))
}

async fn start_page(State(oidc): State<Arc<Oidc>>, Path(state): Path<String>, headers: HeaderMap) -> Response {
    let (name, challenge, nonce, cookie) = {
        let mut pending = oidc.pending.lock().unwrap();
        let Some(p) = pending.get_mut(&state).filter(|p| p.created.elapsed() < LIFETIME && p.result.is_none()) else {
            return failed("This link has expired.");
        };
        // the first browser to open the link is the only one that may finish it
        if p.opened && browser_cookie(&headers).as_deref() != Some(p.cookie.as_str()) {
            return failed("This link was already opened in another browser.");
        }
        p.opened = true;
        let challenge = URL_SAFE_NO_PAD.encode(Sha256::digest(p.verifier.as_bytes()));
        (p.provider, challenge, p.nonce.clone(), p.cookie.clone())
    };
    let provider = &oidc.providers[name];
    let config = match oidc.discover(provider).await {
        Ok(c) => c,
        Err(e) => {
            eprintln!("sign-in: {name}: {e}");
            return failed("The provider could not be reached.");
        }
    };
    let endpoint = config.get("authorization_endpoint").and_then(Json::as_str).unwrap_or_default();
    if !secure_url(endpoint) {
        return failed("The provider is misconfigured.");
    }
    let url = format!(
        "{endpoint}?response_type=code&client_id={}&redirect_uri={}&scope=openid%20email%20profile&state={state}\
         &nonce={nonce}&code_challenge={challenge}&code_challenge_method=S256&prompt=select_account",
        encode(&provider.client_id), encode(&oidc.redirect_uri()),
    );
    let secure = if oidc.base.starts_with("https:") { "; Secure" } else { "" };
    let set = format!("mud_auth={cookie}; HttpOnly; SameSite=Lax; Path=/auth; Max-Age=600{secure}");
    (StatusCode::FOUND, [(header::LOCATION, url), (header::SET_COOKIE, set), (header::CACHE_CONTROL, "no-store".into())]).into_response()
}

fn browser_cookie(headers: &HeaderMap) -> Option<String> {
    let all = headers.get(header::COOKIE)?.to_str().ok()?;
    all.split(';').find_map(|c| c.trim().strip_prefix("mud_auth=")).map(str::to_string)
}

async fn callback(State(oidc): State<Arc<Oidc>>, Query(query): Query<HashMap<String, String>>, headers: HeaderMap) -> Response {
    let (Some(state), Some(code)) = (query.get("state"), query.get("code")) else {
        return failed("The provider did not sign you in.");
    };
    let (name, verifier, nonce) = {
        let mut pending = oidc.pending.lock().unwrap();
        let Some(p) = pending.get_mut(state).filter(|p| p.created.elapsed() < LIFETIME && p.result.is_none() && !p.exchanging) else {
            return failed("This sign-in has expired.");
        };
        if browser_cookie(&headers).as_deref() != Some(p.cookie.as_str()) {
            return failed("This sign-in was started in another browser.");
        }
        p.exchanging = true;
        (p.provider, p.verifier.clone(), p.nonce.clone())
    };
    let identity = match oidc.identify(name, code, &verifier, &nonce).await {
        Ok(i) => i,
        Err(e) => {
            eprintln!("sign-in: {name}: {e}");
            oidc.pending.lock().unwrap().remove(state);
            return failed("Your identity could not be checked.");
        }
    };
    let typed = short_code();
    match oidc.pending.lock().unwrap().get_mut(state) {
        Some(p) => p.result = Some((typed.clone(), identity)),
        None => return failed("This sign-in was cancelled."),
    }
    page(StatusCode::OK, "Almost done", &format!(
        "<p>Type this code into the game:</p><p style='font:bold 2em monospace;letter-spacing:.15em'>{typed}</p>\
         <p><b>Only do this if you started the sign-in yourself.</b> Never send this code to anyone.</p>"
    ))
}

pub fn router(oidc: Arc<Oidc>) -> Router {
    Router::new()
        .route("/auth/start/{state}", get(start_page))
        .route("/auth/callback", get(callback))
        .route("/healthz", get(|| async { "ok" }))
        .with_state(oidc)
}
