#!/bin/sh
# Packs what can change in a running game (areas, rooms, rules) for MUD_CONTENT.
# The same files always give the same archive. Usage: pack_content.sh <mudlib> <archive>
set -eu
out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
cd "$1"
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=u=rwX,go=rX -cf - area obj/rules.c room/*.c | gzip -n > "$out"
