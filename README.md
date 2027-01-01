# MudForge Starter

A complete, playable text game (MUD) you can start from: a Rust engine, a scripting library written in LPC, a browser client,
and a small demo world where every feature appears once. Change the data files, add rooms, and you have your own game.

What you get out of the box: classes, peoples and skills; combat with threat and groups; monsters that think (they surround you, fetch help, flee, remember); quests and factions; shops, an inn, a bank,
crafting and a market; houses, clans and vanity items; mail and channels; staff tools and an in-game room editor; weather, day and night,
fog; an overland map with roads, roaming caravans and directions to places; accounts with email, Google and Microsoft sign-in;
telnet (with GMCP, MCCP2 and MSSP) and a web client; Redis for saves. `docs/reference.md` describes all of it.

## Run it

```sh
cargo build --release
MUD_BIND=127.0.0.1:4000 MUD_ADMIN=yourname MUD_LIB=lib MUD_LEGACY_LOGIN=1 ./target/release/mudforge
telnet localhost 4000
```

Or with Docker, for this computer only:

```sh
docker build -t mudforge-starter .
docker run -p 127.0.0.1:4000:4000 -p 127.0.0.1:8080:8080 -v mudforge-data:/app/lib/data \
  -v mudforge-built:/app/lib/area/built -v mudforge-wizards:/app/lib/wizards \
  -e MUD_ADMIN=yourname -e MUD_BIND=0.0.0.0:4000 -e MUD_ALLOW_PLAINTEXT=1 -e MUD_WEB_BIND=0.0.0.0:8080 mudforge-starter
```

The three volumes keep the saves, what is built in the game, and the wizards' own files when you replace the container by a newer one.
Then open <http://localhost:8080/play>, type `newaccount` and make the character named in `MUD_ADMIN`: that is the administrator. Anywhere but
on the machine itself (and a container counts as elsewhere) it asks for a code, which stands in the server's log. To let others in from the
internet, give the game a certificate (`MUD_TLS_CERT`, `MUD_TLS_KEY`; it then listens on port 4443) or put it behind a proxy that has one.
`docs/world.md` shows how to write rooms, things, monsters and quests, `docs/functions.md` is the language of the game code with all its functions, `docs/reference.md` lists every setting (`MUD_*`).

Two guides take you by the hand: the [admin guide](docs/admin-guide.md) for whoever runs the game (how it works inside, the files, every admin
command, daily tasks, saves and trouble), and the [wizard guide](docs/wizard-guide.md) for whoever builds in it.

## Where things are

| You want to change | Look here |
|---|---|
| **Anything, without editing the starter's files** | `lib/game/` (see `docs/making-your-game.md`) |
| A newer starter under your game | `tools/update_game.py` |
| The game's name, start and tutorial rooms, the raid boss | `lib/etc/game.txt` |
| Classes, peoples (races), skills and their perks (cheaper, quicker, stronger, more experience) | `lib/etc/classes.txt`, `races.txt`, `skills.txt` |
| What a skill does when used | `lib/etc/skill_effects.txt`, and new words for it in `skill_words.txt` |
| How the browser page looks | `lib/etc/web.txt` |
| Time, seasons, weather, world events | `lib/etc/phases.txt`, `seasons.txt`, `weather.txt`, `world_events.txt` |
| How fights go | `lib/etc/blow.txt`, `rules.txt` |
| How monsters think in a fight | `lib/etc/tactics.txt` |
| Factions, crafting recipes, caravans | `lib/systems/factions/`, `crafting/`, `caravans/` |
| Optional systems, each a folder you can delete or add to | `lib/systems/` |
| Every command, its words and aliases | `lib/etc/commands.txt` |
| What the game says | `lib/etc/messages.txt` and each system's `messages.txt` |
| Other languages | `lib/lang/`, made with `tools/translate.py` |
| How the score can look | `lib/etc/score.txt` |
| The steps of making a character | `lib/etc/login.txt` |
| Levels, pacing, prices, rent, timers | `lib/etc/rules.txt`, and the `rules.txt` of each system |
| The overland map and its places | `python3 tools/map_editor.py`, a map editor in your browser; the files are in `lib/map/` |
| Rooms, monsters, items, quests | `lib/area/<area>/room|mob|item|quest/` |
| Help pages | `lib/help/`, `lib/daemon/help_d.c` |
| The engine (network, LPC driver, saves) | `src/` |

## The demo world

`lib/area/demo` is a small area with a village, an inn, shops, a smith, a bank, a cellar with a talking sword, goblins, wolves,
an ambush road, a swamp, a ruined keep, caves, an ogre camp, a giants' stair and a dragon's shelf, climbing from level 1 to 25. `lib/area/tutorial`
is the first thing a new character sees. `lib/map/` holds a small overland map around the demo village with a road, a ford,
two villages and a watchtower. Walk it, then read the room files: each one is short and shows one feature. `lib/area/demo/README.md`
lists which room shows what.

## Making your game

`docs/making-your-game.md` walks through it: name the game, rewrite the classes, draw your own map, replace the demo.
To start without the demo, run `tools/new_game.py ../my-mud --name "My Mud"`.

## Test

`python3 tools/run_tests.py -j 2` runs every play test (each starts its own server on its own port). `python3 tools/check_rooms.py`
loads every room and checks the exits, and `python3 tools/check_data.py` checks the data files (formats and cross-references) without starting a server. The play tests use their own small world in `testworld/`, so changing the demo or your own
areas does not break them. `tools/select_tests.py` picks the tests a change needs; CI uses it.

## Licence

MIT, see `LICENSE`. Your game made from the starter may use any licence you like.
