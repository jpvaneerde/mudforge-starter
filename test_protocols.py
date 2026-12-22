"""Telnet for MUD clients: NAWS, TTYPE and MTTS, MCCP2 compression, MSSP, EOR, screen reader mode."""
# a client that speaks telnet: answers NAWS, TTYPE (with MTTS), MCCP2, MSSP, EOR
import socket,time,zlib,os,subprocess,shutil,tempfile,sys
import testworld
IAC,DO,DONT,WILL,WONT,SB,SE=255,253,254,251,252,250,240
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
env=dict(os.environ,MUD_BIND="127.0.0.1:5300",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_NAME="Testforge")
p=subprocess.Popen(["target/release/mudforge"],env=env,stdout=open("/tmp/proto.log","w"),stderr=subprocess.STDOUT); time.sleep(1.2)
ok=True
def check(w,c):
    global ok; print(("ok - " if c else "FAIL - ")+w); ok&=bool(c)
try:
    # MSSP like a crawler
    s=socket.create_connection(("127.0.0.1",5300)); s.settimeout(0.5)
    first=s.recv(4096)
    check("offers NAWS, TTYPE, MCCP2, MSSP and EOR", bytes([IAC,DO,31]) in first and bytes([IAC,DO,24]) in first and bytes([IAC,WILL,86]) in first and bytes([IAC,WILL,70]) in first and bytes([IAC,WILL,25]) in first)
    s.sendall(bytes([IAC,DO,70])); time.sleep(0.3); got=s.recv(65536)
    check("MSSP answers with the name and player count", b"\x01NAME\x02Testforge" in got and b"\x01PLAYERS\x02" in got)
    s.close()
    # a full client
    s=socket.create_connection(("127.0.0.1",5300)); s.settimeout(0.3)
    s.recv(4096)
    s.sendall(bytes([IAC,WILL,31, IAC,SB,31,0,120,0,40,IAC,SE, IAC,WILL,24]))
    time.sleep(0.2); got=s.recv(4096); check("asks for the terminal type", bytes([IAC,SB,24,1,IAC,SE]) in got)
    for name in (b"MUDLET", b"XTERM-256COLOR", b"MTTS 333"):
        s.sendall(bytes([IAC,SB,24,0])+name+bytes([IAC,SE])); time.sleep(0.15)
        try: s.recv(4096)
        except socket.timeout: pass
    s.sendall(bytes([IAC,DO,25]))
    s.sendall(b"boss\r\n"); time.sleep(0.3); s.sendall(b"correcthorse\r\n"); time.sleep(2); s.sendall(b"correcthorse\r\n"); time.sleep(0.5); s.sendall(b"\r\n"); time.sleep(0.5)
    buf=b""
    try:
        while True: buf+=s.recv(65536)
    except socket.timeout: pass
    check("prompts end with IAC EOR", bytes([IAC,239]) in buf)
    s.sendall(b"client\r\n"); time.sleep(0.4)
    try: buf=s.recv(65536)
    except socket.timeout: buf=b""
    check("the game knows the window and terminal", all(x in buf for x in (b"width          120", b"height         40", b"client         MUDLET", b"terminal       XTERM-256COLOR", b"screen_reader  1", b"colours256     1")))
    time.sleep(2)
    try: buf=s.recv(65536)
    except socket.timeout: buf=b""
    check("a reported screen reader turns its mode on", b"reports a screen reader" in buf)
    s.sendall(b"map\r\n"); time.sleep(0.4)
    try: buf=s.recv(65536)
    except socket.timeout: buf=b""
    check("and the map is told in words", b"North:" in buf and b"[@]" not in buf)
    # compression
    s.sendall(bytes([IAC,DO,86])); time.sleep(0.3)
    raw=s.recv(65536)
    i=raw.find(bytes([IAC,SB,86,IAC,SE])); check("compression starts", i>=0)
    d=zlib.decompressobj(); rest=raw[i+5:]
    s.sendall(b"look\r\n"); time.sleep(0.4)
    try: rest+=s.recv(65536)
    except socket.timeout: pass
    text=d.decompress(rest)
    check("and what follows is compressed", b"Square" in text)
finally:
    p.kill()
sys.exit(0 if ok else 1)
