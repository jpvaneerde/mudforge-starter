#!/bin/sh
# Deletes EVERY saved character, account and the data tied to their names. Stop the game first. Cannot be undone.
# Usage: tools/wipe_characters.sh <mudlib> --yes            (for example: tools/wipe_characters.sh lib --yes)
#   with REDIS_URL set, the copies the game keeps in Redis go too (needs redis-cli)
set -eu
lib="${1:-}"
[ -n "$lib" ] && [ -f "$lib/master.c" ] || { echo "Give the folder of the mudlib, such as lib."; exit 1; }
[ "${2:-}" = "--yes" ] || { echo "This deletes all characters, accounts, mail, houses and market data in $lib/data. Run again with --yes."; exit 1; }
rm -rf "$lib/data"
if [ -n "${REDIS_URL:-}" ]; then
  for pattern in 'mud:save:*' 'mud:store:*'; do
    redis-cli -u "$REDIS_URL" --scan --pattern "$pattern" | xargs -r -n 100 redis-cli -u "$REDIS_URL" del
  done
fi
echo "Done. Start the game, type newaccount, and make your account."
