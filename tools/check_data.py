#!/usr/bin/env python3
"""Checks the game's data files without starting the server: every table against /etc/schema.txt, and the references between
files (a skill's classes exist, a room path exists, a message key is defined, a command's daemon has its function...).
Usage: python3 tools/check_data.py [another lib]        Exit code 1 means problems.

Each subject has a file in tools/checks/, and files.py there has what they share. A new check is a function there, and a name in CHECKS."""
import os, sys


def stumbled(kind, error, trace):
    """something this tool did not expect: most likely a file of an older starter. What was found before that is still worth telling."""
    while trace.tb_next: trace = trace.tb_next
    found = sys.modules.get("checks.files")
    print("\n".join(getattr(found, "problems", [])))
    where = f"line {trace.tb_lineno} of {os.path.basename(trace.tb_frame.f_code.co_filename)}"
    print(f"the check stopped halfway ({kind.__name__}: {error}, {where}). A file from an older starter may be the cause: look in update-review, and mend what is named above first.", file=sys.stderr)


sys.excepthook = stumbled

from checks import characters, content, files, layer, messages, page, settings, systems, words, world

CHECKS = [
    settings.twice, settings.folders, settings.systems, settings.limits, settings.game_txt,
    characters.people, characters.body, settings.formulas, characters.effect_table, characters.skill_steps, characters.costs, characters.damage, characters.item_tables,
    world.time, world.directions, world.map_files, world.renamed,
    systems.factions, systems.crafting, systems.vanity, systems.texts,
    page.styles, page.web, words.command_table, words.other_tables, words.help_pages,
    content.tactics, messages.texts, messages.own_messages, messages.said_in_code,
    content.check, messages.named_in_tables, layer.unread_files, layer.encoding,
]
for check in CHECKS: check()

for note in files.notes: print("note:", note)
if files.problems:
    problems = list(dict.fromkeys(files.problems))
    print("\n".join(problems))
    sys.exit(f"{len(problems)} problem(s) in the data files")
print(f"data files ok: {len(files.schema)} tables, {len(messages.messages)} messages, {messages.uses} uses in code checked")
