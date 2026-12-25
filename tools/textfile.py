"""How the tools read and write text files, the same on every computer: always UTF-8, whatever Windows has for its usual."""
import sys

# what the tools print goes through other programs too (the map editor shows it in the browser)
for stream in (sys.stdout, sys.stderr):
    if hasattr(stream, "reconfigure") and not stream.isatty(): stream.reconfigure(encoding="utf-8", errors="replace")


def decode(data):
    """(the text, whether it is UTF-8): with or without the mark some editors put in front; UTF-16, and the old way of Windows, are read as well"""
    if data[:2] in (b"\xff\xfe", b"\xfe\xff"): return data.decode("utf-16", errors="replace"), False
    try: return data.decode("utf-8-sig"), True
    except UnicodeDecodeError: return data.decode("cp1252", errors="replace"), False


def read_text(path):
    with open(path, "rb") as f: return decode(f.read())[0].replace("\r\n", "\n")


def is_utf8(path):
    with open(path, "rb") as f: return decode(f.read())[1]


def write_text(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f: f.write(text)
