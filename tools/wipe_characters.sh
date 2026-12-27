#!/bin/sh
# Deletes EVERY saved character, account and the data tied to their names. Stop the game first. Cannot be undone.
# Usage: tools/wipe_characters.sh <mudlib> --yes            (for example: tools/wipe_characters.sh lib --yes)
#   a game that uses Redis has copies there, which would bring everyone back: give its address too, as REDIS_URL or MUD_REDIS_URL
#   (needs redis-cli). For a game that never used it: nothing to give.
set -eu
lib="${1:-}"
[ -n "$lib" ] && [ -f "$lib/master.c" ] || { echo "Give the folder of the mudlib, such as lib."; exit 1; }
[ "${2:-}" = "--yes" ] || { echo "This deletes all characters, accounts, mail, houses and market data in $lib/data. Run again with --yes."; exit 1; }
url="${REDIS_URL:-${MUD_REDIS_URL:-}}"
# before anything is deleted: can the copies in Redis go as well?
if [ -n "$url" ]; then
  command -v redis-cli >/dev/null || { echo "Nothing was deleted: redis-cli is needed to delete the copies in Redis, and it is not here."; exit 1; }
  [ "$(redis-cli -u "$url" ping 2>/dev/null)" = "PONG" ] || { echo "Nothing was deleted: Redis does not answer at the address that was given."; exit 1; }
fi
rm -rf "$lib/data"
if [ -n "$url" ]; then
  for pattern in 'mud:save:*' 'mud:store:*'; do
    redis-cli -u "$url" --scan --pattern "$pattern" | xargs -r -n 100 redis-cli -u "$url" del
  done
fi
if [ -z "$url" ]; then
  echo "Does this game use Redis (MUD_REDIS_URL)? Then everyone is still there, and comes back when the game starts."
  echo "Before you start it, run this again with that address: REDIS_URL=redis://... $0 $lib --yes"
fi
echo "Done. Start the game, type newaccount, and make your account."
