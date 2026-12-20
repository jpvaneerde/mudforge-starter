#!/usr/bin/env python3
"""Builds client/mudforge.mpackage: the script plus the details Mudlet's Package Manager shows."""
import pathlib, zipfile

client = pathlib.Path(__file__).resolve().parent.parent / "client"
config = """mpackage = [[mudforge]]
author = [[Jan Pieter van Eerde]]
title = [[A self-drawing map for MudForge]]
version = [[1.1]]
created = [[2026-12-17T14:50:00+01:00]]
icon = [[]]
description = [[# MudForge

The map draws itself as you walk, using the room data the MudForge server sends over GMCP.

- Server: mud.jplay.cloud, port 4443, with a secure connection
- No `start mapping` needed: just move around
- Mudlet's own interface shows the health and mana bars
- A chat window in the top right shows world chat as it arrives
- A state bar shows ready, fighting or down, and whether PvP is on]]
"""
with zipfile.ZipFile(client / "mudforge.mpackage", "w", zipfile.ZIP_DEFLATED) as package:
    for name, data in (("config.lua", config.encode()), ("mudforge.xml", (client / "mudforge.xml").read_bytes())):
        # a fixed time, so the same input always gives the same file
        package.writestr(zipfile.ZipInfo(name, (2026, 12, 16, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
