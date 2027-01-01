# Making your game from the starter

The starter is a working game. The quickest way to your own is to make a copy with `tools/new_game.py` and change it a piece at a time, running it
after each step. Write your changes in `lib/game/` (see [Your own layer](#your-own-layer-libgame)): a row of `game.txt`, say, goes in
`lib/game/etc/game.txt`, and `lib/etc/game.txt` shows all there are. What stays the starter's can be updated later.

1. **Name it.** `game.txt`: `name` (`new_game.py --name` has done it). The name is shown at login and in the status for MUD lists (`MUD_NAME` overrides the status name).
2. **Pick your classes and peoples.** `classes.txt` has one line per class (health and mana growth, a threat percentage,
   attribute bonuses, tags, old names, a description). `races.txt` has one per people (health and mana percent, resistances,
   which classes it may take, attribute bonuses, an optional start room). `skills.txt` lists every skill with its classes,
   level, mana, cooldown and description. Rename or remove classes freely; leave `*` as the class list for a skill everyone gets.
   **Perks** (the `perks` column of `classes.txt` and `races.txt`) change numbers without touching code. They are `key=number`
   pairs, summed over a person's people and class: `cost:water=-20` makes every skill tagged `water` 20% cheaper (a tag is in the last
   column of `skills.txt`; a skill's own name works as well: `cost:bash=50`), `cooldown:flee=100` doubles the wait for flee,
   `power:sneak=10` adds 10 to the strength a skill passes to `boost()` in `perform`, and `xp=5` gives 5% more experience.
   Tags: `caster` (counts for "silence" buffs), `discipline` (the class picks a discipline at level 10), `potion_bonus`.
   A new skill needs a line in `skills.txt` and a row in `skill_effects.txt` saying what it does.
3. **Set the pace.** `rules.txt` (yours in `lib/game/etc/rules.txt`): the level cap, hours to the top level, prices and rent. Skill levels and monsters written
   for level 25 are scaled to a different cap. `play_day_gold` sets outright what a day of play earns, which every price is a share of.
4. **Draw your map.** `python3 tools/map_editor.py` opens a map editor in your browser: see [Drawing the map](#drawing-the-map).
5. **Write rooms.** They live in `lib/area/<area>/room/`; `content_dirs` in `game.txt` names other or more folders (`/area,/realms`). [world.md](world.md)
   builds a small place from start to finish (rooms, things, a monster, someone to talk to and a quest) and lists every function. In game, a wizard can build with `redit` (rooms), `medit` (monsters), `oedit` (items) and `qedit` (quests); see `help builders`.
6. **Set the start.** `game.txt`: `tutorial_room` (where new characters begin; `tutorial_room|` with nothing after it skips the tutorial), `start_room`
   (where everyone goes afterwards) and `raid_rooms`/`raid_boss` for the world event.
7. **Start without the demo.** `tools/new_game.py ../my-mud --name "My Mud"` copies the starter into a new folder, leaves
   `lib/area/demo` out and gives you `lib/area/start`: a square with an inn, shop, market hall, bank, smithy, estate office and
   boutique around it. It has no monsters, quests or raid boss. The tests keep working there, because they play in a world of
   their own (`testworld/`), whatever yours looks like.

A new kind of perk is one line in the code that reads it: ask `perk("kind", skill)` for a skill (or `perk_plain("key")` for a plain key) where the number matters.


## Your own layer: `lib/game`

Put what you change in `lib/game/` and leave the starter's files alone; a newer starter then goes in by itself (see below).
`tools/new_game.py` sets a game up this way.

| You write | What happens |
|---|---|
| `game/etc/rules.txt`, `game/etc/classes.txt`, any table | its rows are added, or take the place of the row with the same name. `-ooc` takes the row `ooc` away. A first line `!replace` starts from nothing |
| `game/systems/<name>/<table>.txt` | the same for a system's own table |
| `game/std/room.c`, any code file | stands in for `std/room.c` everywhere. `inherit "core/std/room";` builds on the starter's |
| `game/help/x.txt`, `game/map/x.txt` | your page or map file instead of the starter's |
| `game/systems/<name>/` | a system of your own |

A row's name is its first field (the first two in `body.txt`, `login.txt`, `help_topics.txt`, `vanity.txt`, `factions.txt`, `skill_words.txt`, `behaviours.txt`, `item_fields.txt` and `web.txt`, the first three in `tactics.txt`).
The files are read when the game starts. The tests leave `lib/game` out: they test what lies under it.

**Updating a game to a newer starter.** Get the newest starter with git, and run its update tool on your game:

```sh
cd mudforge-starter && git pull
python3 tools/update_game.py ../my-mud --look    # what it would do
python3 tools/update_game.py ../my-mud
```

It replaces the starter's files and leaves alone what is yours: `lib/game`, your areas, the players, and any file of the starter that you changed or took
out. If the starter has something new for a file that you changed, it puts that in `update-review/` for you to compare. Your game must be under git with
everything committed, so that you can go back. Merging the starter with git itself does not work: a new game does not share its history.

`tools/check_data.py` then says what no longer fits: a setting or message of yours that the starter calls something else now. The caravans were called tinkers:
`tinker_wares` is `caravan_wares`, `feature_tinkers` is `feature_caravans`, and their list is `systems/caravans/caravans.txt`. Two of the
starter's peoples have other ids, `islander` (was `seafolk`) and `marshfolk` (was `tinker`): a game that already has characters of them
writes `race|seafolk|islander` and `race|tinker|marshfolk` in its own `game/etc/renamed.txt`, or keeps rows with the old ids in its `game/etc/races.txt`. Rooms the administrator digs go to `<built_dir>/room`; older ones stay where they are.

## Drawing the map

`python3 tools/map_editor.py` (`python tools\map_editor.py` on Windows) needs only Python and works on your own computer. It saves to the
text files the game reads, in `lib/game/map/` when there is a `lib/game`, and writes only what changed. The game reads its map at the start.

- **Land:** paint with a brush, line, box or fill. *Road* finds the easiest way between two places and puts a ford or bridge where it
  crosses water. Each kind of ground has its speed, how wild it is, and the texts players read; you can add your own.
- **Zones:** paint which zone a square is in, and set each zone's levels and wild things.
- **Places:** click a square to put a place, a ship or a quest giver on it and to say which room it leads into. Drag a place to move it: the
  exits and quests that name its square can move with it.
- **Problems** are listed as you go: squares nobody can reach, a room that does not exist or has no way back, a place in no zone. Click one to go there.
- **Check files** runs `tools/check_data.py`, and `tools/check_rooms.py` when the game is built. Run both after every change to rooms or the map.

**The text files are the map.** Edit them here or by hand; do not keep a second source that a script writes them from, or its next run
takes your changes away. A script is fine for the first draft of a large world.

**Open land is generated, places are written.** Squares are made from the ground's texts and the zone's line, so they read alike: that is fine
for the way between places. Give towns, dungeons and anything a quest leads to rooms of their own, written by hand or built in the game (`help builders`).

The files, all in the `map` folder: `terrain.txt` (one letter per square), `zonemap.txt` (the zone of each square), `ground.txt` (what each letter is),
`terrain_text.txt` (how it reads), `zones.txt`, `fauna.txt`, `places.csv`, `place_kinds.txt`, `entries.txt` (the room a square leads into; that room needs an
`out` exit to `/world/<x>_<y>`), `ships.txt` and `givers.txt`. The header of `lib/std/worldmap.c` says what is in each.

## Tuning without code

These are plain text files in `lib/etc/` (a system's own files are in its folder); edit and restart (or `update /obj/rules` in game).

| File | What it sets |
|---|---|
| `game.txt` | game name, start and tutorial rooms, raid rooms, the length of an hour, a day and a round of fighting, how often world events come, caravan and inn wares, where the bank, the inn and the other services are (`place_...`, shown in texts as `{place:bank}`), the folder for what is built in the game (`built_dir`), the sign-in hall's flavour |
| `rules.txt` | pacing and price numbers: death XP loss, the most a quest pays, turns or rounds (`combat_mode`), two weapons (`dual_wield`), sell price, discipline level, and every default in `rules.c` by name. Each system's own numbers are in its folder's `rules.txt`; yours in `game/etc/rules.txt` win. `{rule:rent_days}` puts a number in a text |
| `classes.txt`, `races.txt`, `skills.txt` | classes, peoples, skills, with perks and tags |
| `skill_effects.txt` | what every skill does, as steps (`dmg`, `hits`, `heal`, `give`, `self`, `afflict`, `buff`, `taunt`, `disarm`, `revive`, `flee`...) with formulas, who it targets (foe, area:N, ally, other, fallen, self, party), what it needs and when monsters use it |
| `effects.txt` | what each status effect does: rows of hooks such as `taken -50`, `avoid 30`, `skip`, `tick_hurt s`, `immune stun` (code asks for a kind, never a name) |
| `body.txt` | the attributes, the places armour is worn, and the number of hands; `rules.txt` has the `attr_*` formulas that say what an attribute does |
| `directions.txt` | the ways to go, their opposites, short words and overland steps (a room may also have a way with a name of its own) |
| `renamed.txt` | what has another name now (files of things, classes, races, skills, quests, pets...), so that the saves of players follow |
| `resistances.txt`, `damage_types.txt` | what each wild kind resists or fears, and which skills do fire, cold, holy and so on |
| `channels.txt`, `socials.txt` | the chat channels and the emotes |
| `disciplines.txt` | the permanent choice a "discipline" class makes (perks such as `amount:healing=25`) |
| `phases.txt`, `seasons.txt`, `weather.txt` | the parts of the day, the seasons, and each kind of weather: how likely (by season), what it does to steps, sight and damage, what is said |
| `world_events.txt` | what happens to everyone now and then: a boss, a number that changes for a while, or a call to your own code |
| `blow.txt` | the steps between a blow and its victim, in order; move, remove or add them |
| `skill_words.txt` | new targets, steps, needs and monster conditions for `skill_effects.txt`, each a function of yours (`weakest`, `everyone`, `summon`, `teleport`, `swap`...) |
| `effect_words.txt` | new words for `effects.txt`, each a function called when a blow lands or is dealt, every round, on an attack, or at the start and end (`thorns` and `drain` are there) |
| `item_kinds.txt`, `item_fields.txt` | what `oedit` can make: the file a kind inherits, its fields with their limits, and the line each writes |
| `web.txt` | the browser client: colours, a bar for each pool, buttons, keys, the parts of the side panel and its words |
| `behaviours.txt` | states and conditions for monsters, and the moves and numbers of `tactics.txt`, each a function (`follow`, `hunt`, `beg`, `flee`, `call`...) |
| `tactics.txt` | how monsters think in a fight: styles (`pack`, `coward`, `caster`...) of moves, each with a formula for what it is worth now; see "Monsters that think" in [reference.md](reference.md) |
| `map/ground.txt`, `map/place_kinds.txt` | the kinds of ground and of place |
| `systems/quests/steps.txt` | the types of quest step |
| `systems/pets/kinds.txt` | the pets on sale, what they do now and then, and a price of their own |
| `systems/factions/ranks.txt`, `systems/crafting/professions.txt` | the ranks of standing with their prices, and the professions |
| `caravans.txt`, `factions.txt`, `recipes.txt` | wandering traders, factions, crafting |
| `vanity.txt`, `achievements.txt` | boutique titles and colours, achievements |

### Adding a skill with no code

1. Add a row to `skills.txt` (name, classes, level, mana, cooldown, description).
2. Add a row to `skill_effects.txt`: `name|target|steps|needs|npc`. For example `whiplash|foe|afflict slow 4 1 0; dmg 3 + level * 2 + random(3)||foe_no:slow`.

Numbers are formulas (`+ - * /`, comparisons, `if`, `clamp`, `min`, `max`, `floor`, `random`, and the names level, hp, max_hp, mana, strike, hidden, the attributes, `t_hp`/`t_level` for the target, `me_<effect>`/`t_<effect>`). "Only from hiding" is `hidden` in the needs column. `tools/check_data.py` checks every row.

Things have a table of the same kind: `etc/item_effects.txt` says what a scroll, a wand or a strong drink does (see "Things to use" in [world.md](world.md)).

### Words and help

- `messages.txt` holds what the game says (key, then text). The sentences of the systems are here (combat, quests, mail, housing, errors, the login, the staff commands); layout (tables, columns, bars, the map) stays in code and only its labels are messages. See "Writing messages" below.
- In a help page, `{on:lockers}` before a line shows it only when that switch of `game.txt` is on (`{on:classes,races}`: both), `{off:lockers}` when it is off,
  and `{#}` numbers the lines that are left. A line that begins with a command this game does not have goes by itself.
- `help_commands.txt` (one command per line, TAB separated) and `help_topics.txt` make up the help system's command list and topic index. The topic texts are the files in `lib/help/`.
- The support skills (heal, shield, bless, songs and so on) are in `skill_effects.txt` too: see the step list at the top of the file.

## The character

`etc/game.txt` decides what a character is: `feature_classes|off` (everyone may use every skill), `feature_races|off`, `feature_levels|off`
(no experience, and skills need no level), `max_classes|2` (a second class adds its skills; health and mana stay those of the first) and
`skill_ranks|on` (skills get better with use; `skill_rank_percent` in `rules.txt` says by how much).

## Resource pools

`etc/pools.txt` lists what a character spends: health, mana, and any more you add (stamina, rage, ammunition), each with its largest size,
recovery and what a blow brings. A skill names its pool in the cost column of `skills.txt` (`10 rage`), a step `pool rage 20` in
`skill_effects.txt` gives some back, and a potion does with `set_restore("ammo", 20);`.

## Money, damage and death

- `etc/coins.txt` names the money and may have several coins. Code counts in the smallest one; in a message `{$1}` shows part 1 as money
  and `{coin}` is what money is called.
- `etc/damage_types.txt` lists the damage types and which of them armour stops. A weapon takes one with `set_damage_type("fire");`.
- `etc/rules.txt` holds the combat and growth formulas (hit chance, damage, armour, critical hits, resistance limits, experience, monster
  health) and what a death costs: `death_drop`, `death_wake`, `wake_health_percent`, `permadeath`, `death_xp_loss_percent` and `fall_gold_percent`.
- `quit_drop` in the same file says what quitting leaves on the floor (`all`, `carried` or `none`), `weak_xp_percent` what a weak monster still teaches.

## Optional systems are folders

Each optional system is one folder in `lib/systems/`: achievements, ascend, auction, bank, clans, crafting, factions, housing, mail, pets,
quests, smith, caravans, trade and vanity. `etc/game.txt` has a switch for each (`feature_bank|on`); `off` removes its commands and
hooks. You can also **delete the folder**: nothing else needs editing, and the rest of the game carries on without it.
Five parts of the core have a switch as well: `feature_parties`, `feature_channels`, `feature_lockers`, `feature_shops` and `feature_map` (a game of
rooms alone; it may leave the folder `map` out). A game without
inns has no inn rooms.

A folder holds only what it needs:

| File | What it is |
|---|---|
| `*_d.c` | its code; every daemon here is loaded when the game starts |
| `commands.txt`, `messages.txt`, `skills.txt`, `effects.txt`, `rules.txt`... | its rows for any table of `etc/`, in the same format |
| `system.txt` | what it is and what it needs (below) |
| `help/` | its help pages |
| its own data files and `schema.txt` | for example `factions.txt`, with its row layout |

**Add your own** by making a new folder, e.g. `systems/weather/` with `barometer_d.c` and a `commands.txt` row
`barometer|barometer,baro|/systems/weather/barometer_d|command|wa||`. A row in `etc/` with the same command name or message key
replaces the system's row, so you can change its words without editing its folder.

**One row, one owner.** A row for something the core has already (a command `look`, say) does not count in a system's folder: to replace it, write it in
`game/etc/`. When two systems bring the same row, only the last one counts. `tools/check_data.py` names both, and for commands `boot.log` does too.
`systems` in the game shows a system whose code does not load as broken.

**Say what it needs** in its `system.txt`:

```
about|a toll at every bridge
version|1
needs|bank
uses|mail,achievements
starter|2
```

`needs`: the systems (or switches, such as `parties`) it cannot do without. If one is missing or off, this system stays off and `boot.log` says why.
`uses`: those it calls when they are there. `starter`: the lowest starter version it works with. Every line may be left out. `systems` shows
the staff the list in the game, and `tools/check_data.py` finds a missing need, and a call to a system that is not named here, before you start.

A system's quest and house base files live in its folder too, so a quest file starts with `inherit "systems/quests/quest";`.

**Code never calls a system by path.** Use `"/daemon/system_d"->ask("bank_d", "total", ({ }))`, which gives 0 when the game has no
such system, so write the call so that 0 makes sense (`ask(...) || 100`). A function that checks who is calling it needs
`"/daemon/system_d"->daemon("quest_d")->...`, which calls it directly.

**Taking part.** A daemon in a system folder joins in by having a function of the right name; nothing else is edited:

- `on_<event>(...)` hears what happened (`on_login`, `on_buy`, `on_level`...).
- `may_<what>(who, ...)` may refuse it: return the text to show, or 0. For example `string may_move(object who, string way, string path)`.
- `adjust_<what>(number, who, ...)` changes a number: `adjust_damage`, `adjust_price`, `adjust_xp`, `adjust_max_health`...
- `score_lines`, `finger_lines`, `stat_lines`, `economy_lines`, `quest_lines`, `name_shown`, `horizon`, `square_made`, `sync` add to a screen or a moment.

Halls belong to any kind of group: a guild or a crew of your own can have one by answering `group_of`, `group_title`, `group_leader`,
`group_treasury`, `group_charge` and `group_notify` (see the top of `systems/housing/housing_d.c`; clans do the same), and `group_kind` for what it is called in the texts
("crew"). Someone in more than one group goes to a hall with `hall <name>`.

The lists are at the top of `lib/daemon/event_d.c` and `lib/daemon/system_d.c`. Rooms, monsters and items may have the `on_`, `may_` and
`adjust_` functions as well: a room that lets nobody in with a sword, a ring that makes a shop cheaper.

## The browser page

`etc/web.txt` sets the look of `/play`; your rows go in `game/etc/web.txt`:

```
colour|bg|#1c1410
bar|rage|Fury|#ff7722
button|rest|Take a rest|rest
-section|chat
```

A pool of `pools.txt` gets a bar by itself. A system may bring a `web.txt` with a button of its own. After a change: `update /daemon/web_d`, and reload the page.
For a page of your own, copy `web/client.html` to `lib/game/web/client.html` and change what you like; nothing has to be built. Pictures, styles,
scripts, fonts and sounds beside it are served as `files/<name>`.

## Quests on a notice board

A board is any thing with `int is_board() { return 1; }` and `string *offers() { return ({ "rats", "wolf" }); }`: the ids of quests, which are files in a
`quest` folder or made with `qedit`. `quests` lists them, `accept` and `abandon` do the rest. What players had taken from the older boards is carried over
when they log in, and a board that still gives a mapping goes on working.

## More than one map

Make a folder `lib/map/moon/` with a `terrain.txt` and, if you like, its own `ground.txt`, `places.csv`, `zones.txt` with `zonemap.txt`, `entries.txt` and so on.
Its squares are `/world/moon/<x>_<y>`, and `map`, inns, wild things and travel work there. Kinds of ground, places, zones and fauna come
from the main map when the folder has none. Get there by an exit, a ship (`ships.txt`) or a skill.

## Fights

`combat_mode|turns` makes a command a turn: `kill`, a skill, a potion or `pass`, and then each foe of yours has one; who waits longer than
`turn_seconds` loses the turn. `dual_wield|on` lets a one-handed weapon go in each hand. `round_ms` (game.txt) is the length of a round.

## Conversations

`add_talk` and `add_choice` in a monster (or a text file read with `load_talk`) make a conversation with choices, with what each choice needs
and does (start a quest, give or take a thing, call a function). Players use `talk <who>` and `talk <number>`. See the header in `lib/std/monster.c`.

## What players shape for themselves

`alias k kill $*` (shortcuts), `prompt %h/%H >`, `score short` or `score own ...`, `colour danger bold blue`, `wrap 80`, `description <text>` and `language <code>`.
The game decides the starting point: the first row of `score.txt` and the message `prompt_default` are what a new player has, `colours.txt` the usual colours,
and `alias_most`, `alias_commands`, `prompt_length` and `description_length` in `rules.txt` the limits. `description clear <player>` lets the staff take one away.
The code is `std/player/personal.c`.

## Another language

`python3 tools/translate.py nl --name Nederlands` makes a file with every message of the game, each behind a `#`. Translate a line and take the `#` away; what you
leave is shown in the first language. Run it again after an update for the new messages. Next to it, `commands.txt` (`look|kijk,k`) gives commands,
directions and skills words in that language (and `auction sell|verkoop` for a word that goes with a command), and `help/<page>.txt` translates a help page. Players choose with `language nl`, also at the sign-in.
The small words in between, such as `from` in `get bread from chest`, are the messages `word_from`, `word_in` and so on. A game with one language of its own
translates `game/etc/messages.txt` and `commands.txt` themselves, and the words that go with a command in `game/etc/subcommands.txt`.
Everyone reads what happens in a room in their own language. What is written in rooms, items, monsters and skills is not translated.

In code, let a message know its reader: `send(who, key, args)`, `send_room(room, key, args, except)` or `say(key, args)` of `/daemon/message_d`, and
`later(key, args)` for a message inside another. `tell_room(room, text(...))` gives everyone the language of the player who acts.

## Commands

`etc/commands.txt` is the table of every command: `name|words|handler|function|args|feature|after`.

- **Rename** a command or give it aliases by writing the words in the second field: `look|peek,pk|self|look`. The first word is the
  one help shows. An empty field means the name itself.
- **Remove** a command by deleting its row, or by putting `-` as its words.
- **Add** a command that calls a daemon with one row: the handler is the daemon, `args` says what the function is given (`w` the
  player, `v` the command's name, `a` the rest of the line, `s` the same with its first word in small letters, `l` with all of it in small letters, `h` "house" or "hall") and `after` may be `settle`, which saves.
- Do not change the first field: the code and `help_commands.txt` know the command by it. Help follows the words.

Directions, skills and socials are named in their own tables. In a message, a help page, a room's text or a tutorial
lesson, write a command as `{cmd:look}` and it follows a rename; `check_data.py` points out where a command is written out.

## Signing up

`etc/login.txt` lists the steps of making a character, in order: `kind|key|message|choices`. `race` and `class` are the two
built-in choices; `show` shows a message, `agree` goes on only if the player types yes, and `choose` asks a question and keeps the
answer on the character (`query_prop("choice_<key>")`). For example, to add rules to accept and a question:

    agree|rules|login_rules|
    choose|gender|login_gender|woman,man,other

and add `login_rules` and `login_gender` to `messages.txt`.

## Names nobody may take

`etc/names.txt` lists names that could mislead (`admin`, `staff`, `everyone`...). What players type for a command and the kinds of `resistances.txt` are kept too; `rest|free` allows one. Add your own in `game/etc/names.txt`: `word|whole` for exactly that name, `word|part` when it
may not be in a longer one either, `-word` to allow one again. It counts for new characters and accounts.

## Data files are checked

Save your files as UTF-8 (in Notepad: *Save as*, *Encoding*). The game also reads "UTF-8 with BOM", and "Unicode" (UTF-16) and "ANSI", but of the last
two `errors` and `tools/check_data.py` name the file, since letters like é may come out wrong.

`etc/schema.txt` lists, for each table file, the separator, the fewest fields a row needs and a letter per field (x non-empty, s any text,
i whole number, n number or empty, p key=number pairs, l list, r rest of line). `/daemon/data_d` checks every row it loads and writes
what is wrong to `data/log/data.log`; the row is skipped, the game still starts. `python3 tools/check_data.py` checks the same files
without a server, plus the references between them (a skill's class exists, a room path is a file, a message key is defined...), and small slips: a price or a list that is no number, a word that means nothing there, a creature or a square that
is not there, a file, class, property, quest or function that a room, monster or quest names and that does not exist, a quest step that nobody can do, a file in `lib/game` that nothing reads because its name is misspelled. It names the file that the row is in, yours or the starter's,
and calls a starter file of which you keep an older copy just that. A line that begins with `note:` is a remark, not a mistake.

A help page may show a setting: `{rule:recall_minutes}`; and `{hands}`, `{kinds}`, `{classes}`, `{directions}` and `{attributes}` follow the tables. So it stays true when you change them.

`etc/limits.txt` gives the least and the most a number in `game.txt` or `rules.txt` may be. One outside them (a day of 0 hours) is brought back to the
nearest when the game starts and reported, and `check_data.py` finds it before. `etc/choices.txt` does the same for settings that are a word
(`quit_drop` is `all`, `carried` or `none`): with any other word the usual one is used. `check_data.py` also names a setting that nothing asks for. The formulas are tried at level 1 and at the top.

## Settings that name the world

`staff_room` (game.txt) is where the staff hall command goes. `shop_faction`, `shop_refuse_points` and `fall_gold_percent` (rules.txt)
set which faction prices the shops, how low a standing is refused and what share of gold falls on death. `shop_faction|none` turns
the shop standing off.

## Writing messages

A line of `etc/messages.txt` is `key|text`. In the text:

| you write | you get |
|---|---|
| `%1` `%2` | the parts the code passes, in order |
| `%1:12` / `%1:>6` | the part padded to 12 wide / right aligned in 6 |
| `{%1\|coin\|coins}` | the first text when part 1 is the number 1, else the second (`{%1\|\|s}`: nothing, or an s) |
| `{%1?open\|shut}` | the first text when part 1 is anything but 0 or empty, else the second |
| `{danger}...{/}` | the words in a colour by meaning; players with colour off get the plain text |
| `{cmd:look}` | the word this game uses for that command |
| `\n` | a line break |

Colours are named by what they mean in `etc/colours.txt` (`danger|bold red`), so a game changes its look in one file. A style written
out (`{bold green}`) works too. Colour tags do not nest. What the code passes is never read as a tag, so chat lines and names are safe.

In code: `"/daemon/message_d"->send(who, "key", ({ parts }))` shows a message with its line break, `->text("key", ({ parts }))` gives the
text, `->paint("a {fire}burst{/}")` gives a text with tags written in an area file, and `->tint(text, "danger")` colours text that is
built in code. The system folders have their own `messages.txt`. The lines that begin with `engine_` and `signin_` are said by the engine (server full, restart, sign-in pages): it reads them when it starts, so a change needs a restart, and `{tags}` do not work there. `article`, `article_vowel` and `article_vowels` are "a" and "an" for things named by the game; `word_*` are single words such as "you" and "none". `python3 tools/check_data.py` checks that every key used in code exists, that no message needs a part the call does not
give, that every tag is a known colour and closed, and that choices have both halves.

Area content (rooms, items, monsters) keeps its own text in its own files and uses the same tags through `paint`. The crackling staff
in the demo area is an example: its four bursts are messages, and the colour is the damage type.

## Adding a status effect, an attribute, an armour slot

- Status effect: a row in `effects.txt`: `name|clauses|description`, clauses separated by `;`. A hook is a word (`armour s`, `taken -s`, `avoid 25`, `skip`, `tick_hurt s`, `immune stun`), `s` is the strength it was given. Skills put it on with `afflict`, `give` or `self`.
- Attribute: add `attribute|name|note` to `body.txt`, give races and classes `name=number`, and use it in the `attr_*` formulas of `rules.txt` or in a skill formula.
- Armour slot: add `slot|name|note` to `body.txt` and give armour `slot = "name";`. `check_data.py` rejects an item whose slot is not listed. `hands|N|` sets how many hands a character has.
