#!/usr/bin/env python3
"""Builds client/mudforge.mpackage: the script plus the details Mudlet's Package Manager shows.

  tools/make_mudlet_package.py --author "Your name" --server mud.example.org

Without --author the game's own name (game.txt) stands there. Run it again after a change to client/mudforge.xml."""
import argparse, pathlib, zipfile

from textfile import read_text

root = pathlib.Path(__file__).resolve().parent.parent


def game_name():
    for path in ("lib/game/etc/game.txt", "lib/etc/game.txt"):
        if (root / path).is_file():
            for line in read_text(root / path).split("\n"):
                if line.startswith("name|"): return line[5:].split(" #")[0].strip()
    return "MudForge"


words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
words.add_argument("--author", help="who made the game")
words.add_argument("--server", default="", help="the address players connect to")
words.add_argument("--port", default="4443")
given = words.parse_args()
name = game_name()
server = f"- Server: {given.server}, port {given.port}, with a secure connection\n" if given.server else ""
config = f"""mpackage = [[mudforge]]
author = [[{given.author or name}]]
title = [[A self-drawing map for {name}]]
version = [[1.1]]
created = [[2026-12-17T14:50:00+01:00]]
icon = [[]]
description = [[# {name}

The map draws itself as you walk, using the room data the server sends over GMCP.

{server}- No `start mapping` needed: just move around
- Mudlet's own interface shows the health and mana bars
- A chat window in the top right shows world chat as it arrives
- A state bar shows ready, fighting or down, and whether PvP is on]]
"""
client = root / "client"
with zipfile.ZipFile(client / "mudforge.mpackage", "w", zipfile.ZIP_DEFLATED) as package:
    for file, data in (("config.lua", config.encode()), ("mudforge.xml", (client / "mudforge.xml").read_bytes())):
        # a fixed time, so the same input always gives the same file
        package.writestr(zipfile.ZipInfo(file, (2026, 12, 16, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
