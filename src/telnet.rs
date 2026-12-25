//! Telnet for MUD clients: what the client tells us about itself, and what we offer it.
//!
//! On connecting we ask for the window size (NAWS) and terminal type (TTYPE, read three times for the
//! MTTS flags: colours, UTF-8, screen reader), and offer GMCP, compressed output (MCCP2), server
//! status for MUD lists (MSSP) and end-of-prompt marks (EOR). Everything a client says arrives as
//! an `Input`, between the lines it types.

use tokio::io::{AsyncRead, AsyncReadExt, BufReader};
use tokio::sync::mpsc::WeakSender;

pub const IAC: u8 = 255;
pub const DONT: u8 = 254;
pub const DO: u8 = 253;
pub const WILL: u8 = 251;
pub const SB: u8 = 250;
pub const SE: u8 = 240;
pub const EOR: u8 = 239;
pub const TTYPE: u8 = 24;
pub const EOR_OPT: u8 = 25;
pub const NAWS: u8 = 31;
pub const MSSP: u8 = 70;
pub const MCCP2: u8 = 86;
pub const GMCP: u8 = 201;

/// The exact bytes that start compression. The writer passes them on and compresses all that follows.
pub const START_COMPRESSION: [u8; 5] = [IAC, SB, MCCP2, IAC, SE];

/// What a client asks for at the start.
pub const OFFER: [u8; 15] = [IAC, DO, NAWS, IAC, DO, TTYPE, IAC, WILL, MCCP2, IAC, WILL, MSSP, IAC, WILL, EOR_OPT];

pub enum Input {
    Line(String),
    Gmcp,
    Size(u16, u16),
    Terminal(String),
    Mtts(u32),
    Eor,
    Mssp,
}

#[derive(Default)]
pub struct Telnet {
    line: Vec<u8>,
    taken: usize,
    asked_type: u8,
    last_type: String,
    compressing: bool,
    /// the last byte was the CR that ended a line
    after_cr: bool,
    /// Commands still to hand out from one line of several arrow keys.
    queued: Vec<String>,
}

const MAX_SUB: usize = 1024;

/// The most bytes one line may take: the letters of the longest line, and what a client says about itself in between.
pub fn most_bytes(max_line: usize) -> usize {
    (max_line * 4).max(12 * 1024) + 4 * 1024
}

/// Our answers go out on the connection's own channel. The handle is weak: when the game lets the
/// connection go, nothing here keeps it open.
fn reply(out: &WeakSender<Vec<u8>>, bytes: Vec<u8>) {
    if let Some(o) = out.upgrade() {
        o.try_send(bytes).ok();
    }
}

impl Telnet {
    /// The next thing the client sent: a typed line or something about itself. None ends the connection.
    pub async fn next<R: AsyncRead + Unpin>(&mut self, r: &mut BufReader<R>, out: &WeakSender<Vec<u8>>, max_line: usize) -> Option<Input> {
        if !self.queued.is_empty() {
            return Some(Input::Line(self.queued.remove(0)));
        }
        loop {
            let byte = r.read_u8().await.ok()?;
            self.taken += 1;
            if self.taken > most_bytes(max_line) {
                return None; // nothing but telnet chatter
            }
            // Enter is CR LF, but older programs send CR NUL, or CR alone: the line ends at the CR, and what belongs to it is passed over
            let after = std::mem::replace(&mut self.after_cr, byte == b'\r');
            if after && (byte == b'\n' || byte == 0) {
                continue;
            }
            match byte {
                IAC => {
                    let verb = r.read_u8().await.ok()?;
                    match verb {
                        SB => {
                            let option = r.read_u8().await.ok()?;
                            let mut data = vec![];
                            loop {
                                let b = r.read_u8().await.ok()?;
                                self.taken += 1;
                                if b == IAC {
                                    match r.read_u8().await.ok()? {
                                        SE => break,
                                        IAC => data.push(IAC),
                                        _ => {}
                                    }
                                } else if data.len() < MAX_SUB {
                                    data.push(b);
                                }
                                if self.taken > most_bytes(max_line) {
                                    return None;
                                }
                            }
                            if let Some(input) = self.sub(option, &data, out) {
                                return Some(input);
                            }
                        }
                        WILL => {
                            let option = r.read_u8().await.ok()?;
                            if option == TTYPE && self.asked_type == 0 {
                                self.asked_type = 1;
                                reply(out, vec![IAC, SB, TTYPE, 1, IAC, SE]);
                            }
                        }
                        DO => match r.read_u8().await.ok()? {
                            GMCP => return Some(Input::Gmcp),
                            MSSP => return Some(Input::Mssp),
                            EOR_OPT => return Some(Input::Eor),
                            MCCP2 if !self.compressing => {
                                self.compressing = true;
                                reply(out, START_COMPRESSION.to_vec());
                            }
                            _ => {}
                        },
                        DONT | 252 => {
                            r.read_u8().await.ok()?;
                        }
                        _ => {}
                    }
                }
                b'\n' | b'\r' => {
                    // arrow keys sent as a line (a client without key bindings): up, down, right, left walk
                    if let Some(mut walk) = arrows(&self.line) {
                        self.line.clear();
                        self.taken = 0;
                        let first = walk.remove(0);
                        self.queued = walk;
                        return Some(Input::Line(first));
                    }
                    let s = String::from_utf8_lossy(&self.line).replace('\t', "    ");
                    self.line.clear();
                    self.taken = 0;
                    let mut line: String = s.chars().filter(|c| !c.is_control()).collect();
                    if let Some((end, _)) = line.char_indices().nth(max_line) {
                        line.truncate(end);
                        reply(out, format!("{}\r\n", crate::words::say("engine_line_cut", &[&max_line.to_string()])).into_bytes());
                    }
                    return Some(Input::Line(line.trim_end().to_string()));
                }
                byte => {
                    // a letter is at most four bytes; what is past the limit is not kept, but does not end the connection
                    if self.line.len() <= max_line * 4 {
                        self.line.push(byte);
                    }
                }
            }
        }
    }

    fn sub(&mut self, option: u8, data: &[u8], out: &WeakSender<Vec<u8>>) -> Option<Input> {
        match option {
            NAWS if data.len() >= 4 => {
                let w = u16::from_be_bytes([data[0], data[1]]);
                let h = u16::from_be_bytes([data[2], data[3]]);
                Some(Input::Size(w, h))
            }
            // IS <name>. Asked again, a client walks through its names; MTTS clients end with "MTTS <flags>".
            TTYPE if data.first() == Some(&0) => {
                let name: String = String::from_utf8_lossy(&data[1..]).chars().filter(|c| !c.is_control()).take(64).collect();
                if let Some(flags) = name.strip_prefix("MTTS ").and_then(|n| n.trim().parse::<u32>().ok()) {
                    return Some(Input::Mtts(flags));
                }
                if name == self.last_type {
                    return None; // the list has come round again
                }
                self.last_type = name.clone();
                if self.asked_type < 3 {
                    self.asked_type += 1;
                    reply(out, vec![IAC, SB, TTYPE, 1, IAC, SE]);
                }
                Some(Input::Terminal(name))
            }
            _ => None,
        }
    }
}

/// A line that is nothing but arrow-key sequences (ESC [ A, or ESC O A as an application keypad sends) as
/// the walking commands they stand for: up north, down south, right east, left west.
pub fn arrows(line: &[u8]) -> Option<Vec<String>> {
    let text: Vec<u8> = line.iter().copied().filter(|b| *b != b'\r' && *b != b' ').collect();
    let mut out = vec![];
    let mut i = 0;
    while i < text.len() {
        if i + 3 > text.len() {
            return None;
        }
        if text[i] != 0x1b || (text[i + 1] != b'[' && text[i + 1] != b'O') {
            return None;
        }
        out.push(match text[i + 2] {
            b'A' => "north",
            b'B' => "south",
            b'C' => "east",
            b'D' => "west",
            _ => return None,
        }
        .to_string());
        i += 3;
    }
    if out.is_empty() || out.len() > 8 {
        None
    } else {
        Some(out)
    }
}

#[cfg(test)]
mod tests {
    use super::arrows;

    #[test]
    fn arrow_lines() {
        assert_eq!(arrows(b"\x1b[A\r"), Some(vec!["north".to_string()]));
        assert_eq!(arrows(b"\x1bOD"), Some(vec!["west".to_string()]));
        assert_eq!(arrows(b"\x1b[C\x1b[C\x1b[B"), Some(vec!["east".to_string(), "east".to_string(), "south".to_string()]));
        assert_eq!(arrows(b"north"), None);
        assert_eq!(arrows(b"\x1b[5~"), None);
        assert_eq!(arrows(b"\x1b["), None);
        assert_eq!(arrows(b""), None);
        assert_eq!(arrows(b"say \x1b[A"), None);
    }
}

/// A server status reply for MUD lists: IAC SB MSSP (VAR name VAL value)... IAC SE.
pub fn mssp(fields: &[(String, String)]) -> Vec<u8> {
    let mut bytes = vec![IAC, SB, MSSP];
    for (k, v) in fields {
        bytes.push(1);
        bytes.extend(k.bytes().filter(|b| *b > 2 && *b != IAC));
        bytes.push(2);
        bytes.extend(v.bytes().filter(|b| *b > 2 && *b != IAC));
    }
    bytes.extend([IAC, SE]);
    bytes
}

/// Compresses what follows the start mark, as MCCP2 asks: one zlib stream, flushed after each write.
pub struct Compressor(flate2::write::ZlibEncoder<Vec<u8>>);

impl Compressor {
    pub fn new() -> Compressor {
        Compressor(flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default()))
    }

    pub fn pack(&mut self, bytes: &[u8]) -> Vec<u8> {
        use std::io::Write;
        if self.0.write_all(bytes).and_then(|_| self.0.flush()).is_err() {
            return vec![];
        }
        std::mem::take(self.0.get_mut())
    }
}
