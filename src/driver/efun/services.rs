//! What is outside the game or about the whole of it: Redis, databases, mail, signing in, sockets, errors and shutting down.
use super::*;

impl Driver {
    pub(super) fn services(&mut self, name: &str, a: &[Value], f: &Frame) -> Found {
        let this = &f.this;
        Ok(Some(match name {
            // the latest problems the engine noted, newest last, each "<seconds ago>s <text>"
            // puts a line among those of recent_errors(): for the game's own code, about an error that it caught
            "note_error" => {
                if this.uid != "root" {
                    return Err("permission denied: note_error is for the game's own code".into());
                }
                let text = string(a, 0)?;
                self.note_error(text.trim_end().to_string());
                Value::Int(1)
            }
            "recent_errors" => {
                self.check("errors", "", "recent_errors")?;
                let now = crate::driver::store::now_ms() / 1000;
                let lines: Vec<Value> = self.recent_errors.iter().map(|(at, t, n)| Value::str(format!("{} {}{t}", now.saturating_sub(*at), if *n > 1 { format!("{n}x ") } else { String::new() }))).collect();
                self.new_array(lines)?
            }
            "redis_enabled" => flag(self.kv.is_some()),
            "redis_cmd" => {
                let Value::Array(list) = arg(a, 0) else { return Err("redis_cmd takes an array of strings".into()) };
                let words: Vec<String> = list.borrow().iter().map(|v| match v {
                    Value::Str(s) => Ok(s.to_string()),
                    Value::Int(n) => Ok(n.to_string()),
                    _ => Err("redis_cmd takes strings and numbers".to_string()),
                }).collect::<Result<_, _>>()?;
                if words.len() > 16 || words.iter().any(|w| w.len() > MAX_STR / 8) {
                    return Err("redis_cmd: too many or too long arguments".into());
                }
                self.check("redis", words.first().map_or("", |w| w.as_str()), "redis_cmd")?;
                self.charge(20)?;
                let Some(kv) = self.kv.as_mut() else { return Ok(Some(Value::Int(0))) };
                let reply = kv.script(&words)?;
                self.redis_value(&reply, 0)?
            }
            // Hashing is slow on purpose, so it runs elsewhere and calls back with the result.
            "hash_password" => {
                self.check("password", "", name)?;
                self.password_job(this, string(a, 0)?.to_string(), None, &string(a, 1)?)?;
                Value::Int(1)
            }
            "check_password" => {
                self.check("password", "", name)?;
                let hash = string(a, 1)?.to_string();
                self.password_job(this, string(a, 0)?.to_string(), Some(hash), &string(a, 2)?)?;
                Value::Int(1)
            }
            "memory_report" => {
                self.check("memory", "", name)?;
                self.collect_later = true;
                let report = self.memory_report();
                Value::str(report)
            }
            "query_admin" => Value::str(self.admin.as_str()),
            // the wizards whose code is behind what is running now; none when it is all the game's own
            "authors" => {
                let names = self.authority().iter().map(|n| Value::str(n.as_str())).collect();
                self.new_array(names)?
            }
            // is this the code that lets someone make the administrator's character from another machine? Without one, or with a
            // wrong one, the right code is written to the server's log
            "admin_code" => {
                if !self.authority().is_empty() {
                    return Err("permission denied: admin_code".into());
                }
                let right = !self.admin_code.is_empty() && matches!(arg(a, 0), Value::Str(s) if s.eq_ignore_ascii_case(&self.admin_code));
                if !right {
                    println!("Someone asked for the administrator's name, {}. The code to make that character with is {}", self.admin, self.admin_code);
                }
                return Ok(Some(flag(right)));
            }
            // old-style characters (a login that is its own character) are off unless a test switches them on
            "legacy_login" => flag(std::env::var("MUD_LEGACY_LOGIN").as_deref() == Ok("1")),
            "mail_enabled" => Value::Int(self.mail.is_some() as i64),
            "mail_code" => {
                self.check("mail", "", name)?;
                let (purpose, who, address) = (string(a, 0)?.to_string(), string(a, 1)?.to_string(), string(a, 2)?.to_string());
                let (subject, letter) = (string(a, 3)?.to_string(), string(a, 4)?.to_string());
                Value::Int(self.mail_code(&purpose, &who, &address, (&subject, &letter)) as i64)
            }
            // the address if the code is right, 0 if wrong, -1 if none is waiting
            "mail_check" => {
                self.check("mail", "", name)?;
                let (purpose, who, code) = (string(a, 0)?.to_string(), string(a, 1)?.to_string(), string(a, 2)?.to_string());
                match self.mail.as_ref().map(|m| m.check(&purpose, &who, &code)) {
                    Some(crate::mail::Check::Right(address)) => Value::str(address),
                    Some(crate::mail::Check::Wrong) => Value::Int(0),
                    _ => Value::Int(-1),
                }
            }
            "auth_providers" => {
                let names = self.auth.as_ref().map(|a| a.names()).unwrap_or_default();
                self.new_array(names.into_iter().map(Value::str).collect())?
            }
            // the link a player opens to sign in, or 0
            "auth_start" => {
                self.check("auth", "", name)?;
                let provider = string(a, 0)?;
                match self.auth.as_ref().and_then(|o| o.start(this.id, &provider)) {
                    Some(url) => Value::str(url),
                    None => Value::Int(0),
                }
            }
            // what came back, once the player types the code; 0 = not that code, -1 = start again
            "auth_confirm" => {
                self.check("auth", "", name)?;
                let code = string(a, 0)?;
                match self.auth.as_ref().map(|o| o.confirm(this.id, &code)) {
                    Some(crate::oidc::Confirm::Done(who)) => {
                        let mut out = Mapping::new();
                        for (k, v) in [
                            ("provider", Value::str(who.provider)),
                            ("key", Value::str(who.key.as_str())),
                            ("email", Value::str(who.email.as_str())),
                            ("verified", Value::Int(who.verified as i64)),
                        ] {
                            out.insert(Key::Str(k.into()), (Value::str(k), v));
                        }
                        Value::mapping(out)
                    }
                    Some(crate::oidc::Confirm::Waiting) => Value::Int(0),
                    _ => Value::Int(-1),
                }
            }
            "shutdown" => {
                self.check("shutdown", "", "shutdown")?;
                self.stop = true;
                Value::Int(1)
            }

            "socket_connect" => {
                let (host, port) = (string(a, 0)?, port(a, 1)?);
                self.check("socket", &host, name)?;
                Value::Int(self.socket_connect(this, &string(a, 2)?, &host, port)? as i64)
            }
            "socket_listen" | "socket_udp" => {
                let port = port(a, 0)?;
                self.check("socket", &port.to_string(), name)?;
                let func = string(a, 1)?;
                Value::Int(self.socket_bind(this, &func, port, name == "socket_udp")? as i64)
            }
            "socket_write" => flag(self.socket_send(this, number(a, 0)? as u64, string(a, 1)?.to_string(), None)?),
            "socket_sendto" => {
                let to = (string(a, 1)?.to_string(), port(a, 2)?);
                self.check("socket", &to.0, name)?;
                return Ok(Some(flag(self.socket_send(this, number(a, 0)? as u64, string(a, 3)?.to_string(), Some(to))?)));
            }
            "socket_close" => flag(self.socket_close(this, number(a, 0)? as u64)),
            "db_open" => {
                let db = string(a, 0)?;
                self.check("database", &db, name)?;
                Value::Int(self.db_open(this, &db)? as i64)
            }
            "db_exec" => {
                self.check("database", "", name)?;
                let params = match arg(a, 2) {
                    Value::Array(l) => l.borrow().clone(),
                    _ => vec![],
                };
                self.db_exec(this, number(a, 0)? as u64, &string(a, 1)?, &params)?
            }
            "db_close" => flag(self.db_close(this, number(a, 0)? as u64)),
            _ => return Ok(None),
        }))
    }
}

fn port(args: &[Value], i: usize) -> Result<u16, String> {
    u16::try_from(number(args, i)?).map_err(|_| "bad port number".into())
}
