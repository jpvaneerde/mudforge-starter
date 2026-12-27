"""The colours and the web page (colours.txt, channels.txt, web.txt)."""
import re

from .files import *

STYLE_WORDS = {"bold", "italic", "underline", "red", "green", "yellow", "blue", "magenta", "cyan", "white", "grey"}
colours = first("colours.txt")
PAGE_COLOURS = {"bg", "panel", "line", "text", "dim", "ok", "warn", "down", "button", "target"}
CSS = set("""aliceblue antiquewhite aqua aquamarine azure beige bisque black blanchedalmond blue blueviolet brown burlywood cadetblue chartreuse chocolate coral
cornflowerblue cornsilk crimson cyan darkblue darkcyan darkgoldenrod darkgray darkgreen darkgrey darkkhaki darkmagenta darkolivegreen darkorange darkorchid darkred
darksalmon darkseagreen darkslateblue darkslategray darkslategrey darkturquoise darkviolet deeppink deepskyblue dimgray dimgrey dodgerblue firebrick floralwhite
forestgreen fuchsia gainsboro ghostwhite gold goldenrod gray green greenyellow grey honeydew hotpink indianred indigo ivory khaki lavender lavenderblush lawngreen
lemonchiffon lightblue lightcoral lightcyan lightgoldenrodyellow lightgray lightgreen lightgrey lightpink lightsalmon lightseagreen lightskyblue lightslategray
lightslategrey lightsteelblue lightyellow lime limegreen linen magenta maroon mediumaquamarine mediumblue mediumorchid mediumpurple mediumseagreen mediumslateblue
mediumspringgreen mediumturquoise mediumvioletred midnightblue mintcream mistyrose moccasin navajowhite navy oldlace olive olivedrab orange orangered orchid
palegoldenrod palegreen paleturquoise palevioletred papayawhip peachpuff peru pink plum powderblue purple rebeccapurple red rosybrown royalblue saddlebrown salmon
sandybrown seagreen seashell sienna silver skyblue slateblue slategray slategrey snow springgreen steelblue tan teal thistle tomato transparent turquoise violet
wheat white whitesmoke yellow yellowgreen currentcolor""".split())


def style_ok(name):
    """is it a colour of colours.txt, or words of a style?"""
    return name in colours or bool(name.split()) and all(w in STYLE_WORDS for w in name.split())


def css_ok(colour):
    return colour.lower() in CSS or re.fullmatch(r"#([0-9a-fA-F]{3,4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})|[a-z-]+\(.*\)", colour)


def styles():
    """colours.txt and channels.txt"""
    for n, f in rows("/etc/colours.txt"):
        if not f[1].split() or any(w not in STYLE_WORDS for w in f[1].split()):
            problem(n, f"'{f[1]}' is not a style (words: {' '.join(sorted(STYLE_WORDS))})")
    for n, f in rows("/etc/channels.txt"):
        if not style_ok(f[2]): problem(n, f"{f[0]}: '{f[2]}' is not a colour of colours.txt, nor words of a style")


def web():
    """web.txt"""
    # what a button may type (a room or a thing may have a command of its own)
    known = set(commands) | typed | skills | ways | first("socials.txt") | first("directions.txt", 2) | set(re.findall(r'add_action\([^;]*?,\s*"([^"]+)"', CODE))
    for n, f in rows("/etc/web.txt"):
        kind, name, value = f[0], f[1], f[3] if len(f) > 3 else ""
        colour = f[2] if kind in ("colour", "ansi") else value if kind == "bar" else ""
        if kind not in ("colour", "ansi", "bar", "button", "key", "section", "text"): problem(n, f"kind '{kind}' is unknown")
        if colour and not css_ok(colour): problem(n, f"{name}: '{colour}' is not a colour of CSS")
        if kind == "colour": near(n, "the page has no colour", name, PAGE_COLOURS, 0.6)
        if kind == "ansi" and not (name.isdigit() and int(name) < 16): problem(n, f"ansi: '{name}' is not a number from 0 to 15")
        if kind == "bar" and name not in first("pools.txt") | {"health", "mana"}: problem(n, f"'{name}' is not a pool of pools.txt")
        if kind == "section" and name not in ("character", "room", "quick", "chat", "settings"): problem(n, f"section '{name}' is unknown")
        if kind == "button":
            verb = value.split(" ")[0]
            if len(f) < 4: problem(n, f"button {name} needs a command")
            # (a sign in front, such as ' for say, is a command too)
            elif verb not in known and (value[:1].isalnum() or value[:1] not in known): unasked(n, f"button {name}: there is no command", verb, known)
            if len(f) > 4 and f[4] and f[4] not in FEATURES: problem(n, f"button {name}: feature '{f[4]}' is unknown")
