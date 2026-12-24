#!/bin/sh
# Packs what can change in a running game (areas, rooms, rules) for MUD_CONTENT.
# The same files always give the same archive. Usage: pack_content.sh <mudlib> <archive>
set -eu
out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
cd "$1"
# the folders of the world: content_dirs in game.txt, the game's own file last
dirs=$(cat etc/game.txt game/etc/game.txt 2>/dev/null | sed -n 's/^content_dirs|//p' | tail -1 | tr ',' ' ' | sed 's,/*\([^ ]*\),\1,g')
found=""
for d in ${dirs:-area}; do [ -d "$d" ] && found="$found $d"; done
# the numbers: the starter's, the game's own and those of the systems
for f in etc/rules.txt game/etc/rules.txt systems/*/rules.txt game/systems/*/rules.txt; do [ -f "$f" ] && found="$found $f"; done
# shellcheck disable=SC2086
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=u=rwX,go=rX -cf - $found obj/rules.c room/*.c | gzip -n > "$out"
