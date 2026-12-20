//! Outbound sockets (TCP, UDP) and SQLite for LPC code.
use super::value::*;
use super::{Driver, Event};
use rusqlite::types::{Value as Sql, ValueRef};
use std::sync::mpsc::Sender;
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::{TcpStream, UdpSocket};
use tokio::sync::mpsc;

const MAX_SOCKETS: usize = 64;

pub enum SocketCmd {
    Send(String, Option<(String, u16)>),
}

pub enum SocketEvent {
    Connected,
    Data(String),
    Accepted(TcpStream),
    Closed,
    Failed(String),
}

pub struct Socket {
    owner: Ob,
    func: String,
    auth: Auth,
    /// dropping this closes the socket
    tx: mpsc::Sender<SocketCmd>,
}

pub struct Database {
    owner: Ob,
    conn: rusqlite::Connection,
}

async fn pump(mut stream: TcpStream, id: u64, events: Sender<Event>, mut rx: mpsc::Receiver<SocketCmd>) {
    let mut buf = [0u8; 4096];
    loop {
        tokio::select! {
            cmd = rx.recv() => match cmd {
                Some(SocketCmd::Send(data, _)) => if stream.write_all(data.as_bytes()).await.is_err() { break },
                None => return, // closed by the script
            },
            n = stream.read(&mut buf) => match n {
                Ok(0) | Err(_) => break,
                Ok(n) => {
                    let text = String::from_utf8_lossy(&buf[..n]).into_owned();
                    if events.send(Event::Socket(id, SocketEvent::Data(text))).is_err() { return }
                    tokio::time::sleep(std::time::Duration::from_millis(20)).await;
                }
            },
        }
    }
    events.send(Event::Socket(id, SocketEvent::Closed)).ok();
}

impl Driver {
    fn new_socket(&mut self, owner: &Ob, func: &str) -> Result<(u64, mpsc::Receiver<SocketCmd>), String> {
        if self.sockets.len() >= MAX_SOCKETS {
            return Err("too many open sockets".into());
        }
        let (tx, rx) = mpsc::channel(64);
        self.next_id += 1;
        let auth = self.authority();
        self.sockets.insert(self.next_id, Socket { owner: owner.clone(), func: func.into(), auth, tx });
        Ok((self.next_id, rx))
    }

    pub fn socket_connect(&mut self, owner: &Ob, func: &str, host: &str, port: u16) -> Result<u64, String> {
        let (id, rx) = self.new_socket(owner, func)?;
        let (events, host) = (self.events.clone(), host.to_string());
        self.runtime.spawn(async move {
            let connect = TcpStream::connect((host.as_str(), port));
            match tokio::time::timeout(std::time::Duration::from_secs(10), connect).await {
                Ok(Ok(stream)) => {
                    events.send(Event::Socket(id, SocketEvent::Connected)).ok();
                    pump(stream, id, events, rx).await;
                }
                _ => {
                    events.send(Event::Socket(id, SocketEvent::Failed("could not connect".into()))).ok();
                }
            }
        });
        Ok(id)
    }

    /// Listeners bind to 127.0.0.1 only.
    pub fn socket_bind(&mut self, owner: &Ob, func: &str, port: u16, udp: bool) -> Result<u64, String> {
        let (id, mut rx) = self.new_socket(owner, func)?;
        let events = self.events.clone();
        let fail = move |e: std::io::Error| Event::Socket(id, SocketEvent::Failed(e.to_string()));
        self.runtime.spawn(async move {
            if udp {
                let sock = match UdpSocket::bind(("127.0.0.1", port)).await {
                    Ok(s) => s,
                    Err(e) => return drop(events.send(fail(e))),
                };
                let mut buf = [0u8; 4096];
                loop {
                    tokio::select! {
                        cmd = rx.recv() => match cmd {
                            Some(SocketCmd::Send(data, Some((host, port)))) => {
                                sock.send_to(data.as_bytes(), (host.as_str(), port)).await.ok();
                            }
                            Some(_) => {}
                            None => return,
                        },
                        got = sock.recv_from(&mut buf) => if let Ok((n, _)) = got {
                            let text = String::from_utf8_lossy(&buf[..n]).into_owned();
                            if events.send(Event::Socket(id, SocketEvent::Data(text))).is_err() { return }
                            tokio::time::sleep(std::time::Duration::from_millis(20)).await;
                        },
                    }
                }
            }
            let listener = match tokio::net::TcpListener::bind(("127.0.0.1", port)).await {
                Ok(l) => l,
                Err(e) => return drop(events.send(fail(e))),
            };
            loop {
                tokio::select! {
                    cmd = rx.recv() => if cmd.is_none() { return },
                    got = listener.accept() => if let Ok((stream, _)) = got {
                        if events.send(Event::Socket(id, SocketEvent::Accepted(stream))).is_err() { return }
                        tokio::time::sleep(std::time::Duration::from_millis(20)).await;
                    },
                }
            }
        });
        Ok(id)
    }

    pub fn socket_send(&mut self, owner: &Ob, id: u64, data: String, to: Option<(String, u16)>) -> Result<bool, String> {
        match self.sockets.get(&id) {
            Some(s) if s.owner.id == owner.id => Ok(s.tx.try_send(SocketCmd::Send(data, to)).is_ok()),
            Some(_) => Err("that socket belongs to another object".into()),
            None => Ok(false),
        }
    }

    pub fn socket_close(&mut self, owner: &Ob, id: u64) -> bool {
        let mine = self.sockets.get(&id).is_some_and(|s| s.owner.id == owner.id);
        mine && self.sockets.remove(&id).is_some()
    }

    /// Calls owner->func(socket, event, data).
    pub fn socket_event(&mut self, id: u64, event: SocketEvent) {
        let Some(s) = self.sockets.get(&id) else { return };
        let (owner, func, auth) = (s.owner.clone(), s.func.clone(), s.auth.clone());
        if owner.dead.get() {
            self.sockets.remove(&id);
            return;
        }
        // Accepted connections keep the listener's authority.
        self.begin(None, auth.clone());
        let (name, data) = match event {
            SocketEvent::Connected => ("connect", Value::Int(0)),
            SocketEvent::Data(text) => ("data", Value::str(text)),
            SocketEvent::Accepted(stream) => {
                let Ok((new, rx)) = self.new_socket(&owner, &func) else { return };
                self.runtime.spawn(pump(stream, new, self.events.clone(), rx));
                ("accept", Value::Int(new as i64))
            }
            SocketEvent::Closed => {
                self.sockets.remove(&id);
                ("close", Value::Int(0))
            }
            SocketEvent::Failed(why) => {
                self.sockets.remove(&id);
                ("error", Value::str(why))
            }
        };
        self.begin(None, auth);
        let result = self.call(&owner, &func, vec![Value::Int(id as i64), Value::str(name), data]);
        self.finish(result, None);
    }

    pub fn db_open(&mut self, owner: &Ob, name: &str) -> Result<u64, String> {
        if name.is_empty() || !name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') {
            return Err("database names are letters, digits and _".into());
        }
        if self.databases.len() >= 16 {
            return Err("too many open databases".into());
        }
        let dir = self.lib.join("data/db");
        std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        let conn = rusqlite::Connection::open(dir.join(format!("{name}.sqlite"))).map_err(|e| e.to_string())?;
        // No ATTACH (or VACUUM INTO): SQL must not reach other files.
        conn.set_limit(rusqlite::limits::Limit::SQLITE_LIMIT_ATTACHED, 0).map_err(|e| e.to_string())?;
        conn.set_limit(rusqlite::limits::Limit::SQLITE_LIMIT_LENGTH, MAX_STR as i32).map_err(|e| e.to_string())?;
        self.next_id += 1;
        self.databases.insert(self.next_id, Database { owner: owner.clone(), conn });
        Ok(self.next_id)
    }

    /// Returns an array of rows. Use ? placeholders for anything a player typed.
    pub fn db_exec(&mut self, owner: &Ob, id: u64, sql: &str, params: &[Value]) -> Result<Value, String> {
        let db = self.databases.get_mut(&id).filter(|d| d.owner.id == owner.id).ok_or("no such database handle")?;
        let params: Vec<Sql> = params.iter().map(|v| match v {
            Value::Int(n) => Sql::Integer(*n),
            v => Sql::Text(v.text()),
        }).collect();
        // Abort queries that would stall the game.
        let mut calls = 0u32;
        db.conn.progress_handler(1000, Some(move || {
            calls += 1;
            calls > 2000
        })).map_err(|e| e.to_string())?;
        let run = || -> rusqlite::Result<Vec<Value>> {
            let mut stmt = db.conn.prepare(sql)?;
            let columns = stmt.column_count();
            let mut rows = stmt.query(rusqlite::params_from_iter(params))?;
            let mut out = vec![];
            while let Some(row) = rows.next()? {
                if out.len() >= 1000 {
                    break;
                }
                let mut cells = vec![];
                for i in 0..columns {
                    cells.push(match row.get_ref(i)? {
                        ValueRef::Integer(n) => Value::Int(n),
                        ValueRef::Real(x) => Value::str(x.to_string()),
                        ValueRef::Text(t) | ValueRef::Blob(t) => Value::str(String::from_utf8_lossy(t).into_owned()),
                        ValueRef::Null => Value::Int(0),
                    });
                }
                out.push(Value::array(cells));
            }
            Ok(out)
        };
        let rows = run().map_err(|e| format!("database: {e}"))?;
        self.new_array(rows)
    }

    pub fn db_close(&mut self, owner: &Ob, id: u64) -> bool {
        let mine = self.databases.get(&id).is_some_and(|d| d.owner.id == owner.id);
        mine && self.databases.remove(&id).is_some()
    }
}
