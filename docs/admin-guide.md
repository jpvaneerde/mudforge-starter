# MudForge admin guide

## How it is built

MudForge has three layers: an engine, a mudlib that runs on it, and your own game on top.

```mermaid
flowchart TB
    P["Players: browser page, Mudlet, any telnet program"]
    subgraph E["Engine, in Rust: src/"]
        F["Front end: connections, TLS, web page, mail"] --- D["Driver: runs LPC, clock, limits, sandbox"]
    end
    M["Mudlib, in LPC and text tables: lib/<br>etc/ tables, daemon/ services, std/ building blocks, systems/ optional parts, obj/ players and login"]
    G["Your game<br>lib/game/ your tables, code, help and systems<br>lib/area/ rooms, monsters, things, quests"]
    W["lib/wizards/: code of wizards, in the sandbox"]
    S[("lib/data/: players, logs, daily copies; Redis too, if set")]
    P <--> F
    D --> M
    G -->|adds to it, or replaces parts of it| M
    D --> W
    D <--> S
```

- **The engine** is one program, `mudforge`, written in Rust. It knows nothing about swords or villages. It takes connections, keeps time, saves, and runs code.
- **The driver** is the half of the engine that runs LPC, the language of the game code. It loads files, calls their functions, and stops code that takes too much.
- **The mudlib** is everything in `lib/`. Commands, fights, shops and login are LPC files there. Their numbers, names and sentences are text tables in `lib/etc/`.
- **Your game** is `lib/game/` and `lib/area/`. A row or a file there wins over the starter’s, so a newer starter can go in underneath.

Where to make a change follows from this:

| You want to change | Change this | Takes effect |
| --- | --- | --- |
| A number, name, price, sentence or command word | A table in `lib/game/etc/` | At the next start |
| A room, monster, thing or quest | A file in `lib/area/` | At `update <file>` |
| A new feature | A folder in `lib/game/systems/` | At the next start |
| How a core part works | A copy of its file in `lib/game/` | At the next start |
| How code runs, or how players connect | `src/`, and build again | At the next start |

## How the engine works

The whole game runs on one thread, one step at a time. So two commands never run at the same moment, and a script that hangs would hold up everyone. That is why every run has limits.

### What happens at the start

1. The engine reads its `MUD_...` settings. A name it does not know, or a number that is none, goes into the log.
2. It takes the lock `lib/data/.lock`, so a second copy of the game cannot write over the saves.
3. It makes the copy of the day, before anything is touched.
4. It loads `lib/master.c`. The master loads the daemons that run on their own (events, clock, timers, moderation), then every system in `lib/systems/`.
5. It opens the ports and prints `MudForge listening on ...`.

Rooms, monsters and things load when something first needs them.

### What happens to a typed line

1. The front end receives the line and passes it to the game.
2. `command_d` turns the word into a command’s name, with `commands.txt` and the player’s own aliases. So `x`, `examine` and `look` arrive as the same command.
3. The command’s function runs: in the player object, in a daemon, or in a thing nearby.
4. Rooms, things and systems are asked whether it may happen (`may_...`), and hear afterwards that it did (`on_...`).
5. The text goes out, in the reader’s own language and colours.

An error drops that one command. The player gets a short message, the error is in `errors`, and the game carries on.

### What runs by itself

| What | How often | Setting |
| --- | --- | --- |
| A round of fighting | As `round_ms` says | `game.txt` |
| Timers of scripts (`call_out`, `schedule_d`) | When they are due | in the code |
| Saving everyone | 60 seconds | `MUD_AUTOSAVE` |
| Looking for data that nothing uses | 60 seconds | `MUD_GC` |
| Clearing away rooms nobody visits | After 15 idle minutes | `MUD_CLEANUP` |
| The daily copy | Once a day | `MUD_BACKUPS` |

### Limits that protect the game

| Limit | Usual value | Setting |
| --- | --- | --- |
| Work one command or timer may do | 1,000,000 steps | `MUD_COMMAND_WORK` |
| Time one run may take, not counting what the game's own code waits for Redis or the disk | 1 second | `MUD_LPC_MS` |
| A run that is logged as slow | 100 ms | `MUD_SLOW_MS` |
| Memory of the whole server | 512 MB | `MUD_MEMORY_MB` |
| Rooms, monsters and things at once | 20,000 | `MUD_MAX_OBJECTS` |
| Commands of one player in a second | 20 | `MUD_COMMANDS_PER_SECOND` |
| Connections | 100, and 5 for each address | `MUD_CONNECTIONS`, `MUD_IP_CONNECTIONS` |

### The sandbox around wizards

The engine knows whose code is running. A file under `/wizards/anna/` runs as Anna, everything else as the game itself (`root`). That follows timers, event handlers and functions passed around.

Anna’s code may change what Anna made, or what is in her own rooms. Anywhere else it may only look. It never reaches other people’s files, saves, addresses or passwords.

Its share is limited too: 10 percent of the game’s time (`MUD_WIZARD_SHARE`), 64 MB of memory (`MUD_WIZARD_MEMORY_MB`) and 20 MB of files (`MUD_WIZARD_MB`). Whoever takes more waits; the rest of the game does not.

## The files and what they do

The repository has five parts that matter: `src/` (engine), `lib/` (game), `tools/`, `docs/` and the tests. Everything a player ever sees comes from `lib/`.

### The engine: `src/`

| File | What it does |
| --- | --- |
| `main.rs` | The front end: ports, TLS, limits for each address, all `MUD_...` settings |
| `telnet.rs` | Telnet: window size, colours, GMCP data for Mudlet, compression |
| `oidc.rs` | The web side: sign-in with Google or Microsoft |
| `mail.rs` | Codes by email |
| `backup.rs` | The lock on the saves and the daily copies |
| `memory.rs`, `metrics.rs` | The memory cap, and numbers for Prometheus |
| `words.rs` | What the engine itself says, from `messages.txt` |

### The driver: `src/driver/`

| File | What it does |
| --- | --- |
| `mod.rs` | The heart: objects, commands, timers, rounds, saving, permissions |
| `pre.rs`, `lex.rs`, `compile.rs` | Read an LPC file: `#include` and `#define`, then words, then a program |
| `eval.rs` | Runs the program, counts its work, guards the sandbox |
| `efun/` | The functions the engine gives to LPC, such as `clone_object` and `tell_object`: a file for each subject |
| `value.rs` | Numbers, texts, lists and objects |
| `gc.rs` | Frees data that nothing can reach any more |
| `store.rs`, `io.rs`, `kv.rs` | The record store (SQLite), sockets, and Redis |
| `content.rs` | Takes in new areas while the game runs (`MUD_CONTENT`) |

### The mudlib: `lib/`

| Folder or file | What is in it |
| --- | --- |
| `master.c` | Makes connections, starts the daemons, says which code may do what |
| `etc/` | The tables: classes, skills, rules, messages, commands and so on |
| `daemon/` | Services: one copy of each, such as combat, money, clock, help, moderation |
| `std/` | What other files build on: room, monster, weapon, container, shop |
| `std/player/` | What a player can do, by subject: moving, carrying, dying, resting |
| `obj/` | Login, the player object, accounts, channels, parties, the online editors |
| `systems/` | The optional parts, one folder each |
| `area/` | Rooms, monsters, things and quests |
| `map/` | The overland map |
| `help/` | Help pages |
| `room/` | The waiting room and limbo |
| `game/` | Your own layer (you make this folder) |
| `lang/` | Translations (made by `tools/translate.py`) |
| `wizards/` | A folder for each wizard |
| `data/` | Saves, logs, copies. Never edit it while the game runs |

### The daemons you will meet most

| Daemon | What it looks after |
| --- | --- |
| `data_d` | Reads all tables and lays yours over the starter’s |
| `command_d` | Which word runs which function |
| `message_d` | Every sentence, with its language and colours |
| `config_d` | `game.txt` |
| `event_d` | Tells rooms, things and systems what happens |
| `system_d` | The optional systems: which are on, and what they need |
| `combat_d`, `effect_d`, `class_d`, `body_d` | Fights, effects, classes and skills, attributes and armour places |
| `time_d`, `schedule_d` | The clock and weather; timers that survive a restart |
| `admin_d`, `mod_d` | Staff commands; bans, reports and the staff log |
| `guess_d`, `idle_d`, `shutdown_d` | Wrong passwords, people who sit still, the restart countdown |
| `renamed_d` | Makes old saves follow new names |

`/obj/rules` answers for `rules.txt`: every number and price in the game goes through it.

### The optional systems: `lib/systems/`

Achievements, ascend, auction, bank, caravans, clans, crafting, factions, housing, mail, pets, quests, smith, trade and vanity. A folder holds the system’s code, commands, messages, numbers and help. Delete the folder or switch it off, and the rest plays on without it.

### The tools: `tools/`

| Tool | What it does |
| --- | --- |
| `new_game.py` | Makes a new game from the starter, without the demo world |
| `update_game.py` | Puts a newer starter under your game |
| `check_data.py`, `checks/` | Checks every table, and the names used in code, without starting the game. Each subject has a file in `checks/` |
| `check_rooms.py` | Starts a throwaway game and checks every room and exit |
| `map_editor.py` | Opens the map editor in your browser |
| `balance_sim.py` | Plays fights by the thousand to compare classes |
| `translate.py` | Starts or updates a translation |
| `make_mudlet_package.py` | Makes the Mudlet package with your game’s name |
| `pack_content.sh` | Packs areas for `MUD_CONTENT` |
| `wipe_characters.sh` | Deletes every character and account |
| `run_tests.py`, `select_tests.py` | Run the play tests, or pick the ones a change needs |

## Installing, running and server settings

You need Rust to build the engine, or Docker, which builds it for you. Python 3 runs the tools.

### Your own game, on your own computer

1. In the starter, make a clean game: `python3 tools/new_game.py ../my-mud --name "My Mud"`.
2. Go there and build the engine: `cd ../my-mud`, then `cargo build --release`.
3. Start it with your character’s name as administrator:

   ```sh
   MUD_ADMIN=yourname MUD_WEB_BIND=127.0.0.1:8080 ./target/release/mudforge
   ```
4. Open `http://localhost:8080/play`, or connect with `telnet localhost 4000`.
5. Type `newaccount`, and make the character `yourname`. That character is the administrator.

Make that character first, before others can reach the server. From another machine (a container counts as one) the game asks for a code: type `yourname <code>` as the name. The code stands in the server’s log, or is the one you set in `MUD_ADMIN_CODE`.

### With Docker

```sh
docker build -t my-mud .
docker run -p 127.0.0.1:4000:4000 -p 127.0.0.1:8080:8080 \
  -v my-mud-data:/app/lib/data \
  -v my-mud-built:/app/lib/area/built \
  -v my-mud-wizards:/app/lib/wizards \
  -e MUD_ADMIN=yourname -e MUD_BIND=0.0.0.0:4000 -e MUD_ALLOW_PLAINTEXT=1 \
  -e MUD_WEB_BIND=0.0.0.0:8080 my-mud
```

The three volumes hold everything that must survive a new container: the saves, what was built in the game, and the wizards’ files.

### In Kubernetes

- One pod, with `strategy: { type: Recreate }`. With a rolling update the new pod waits for the old one’s lock, and the old one waits for the new pod.
- Put the same three folders on persistent volumes.
- Use `/healthz` on the web port for the health check. Prometheus reads `/metrics` on `MUD_METRICS_BIND`; keep that port inside the cluster.
- Set `externalTrafficPolicy: Local` on the game’s service. Otherwise all players seem to come from one address, and address bans and limits hit everyone.
- Behind an ingress, set `MUD_WEB_TRUST_PROXY=1`, so the web page sees the real addresses too.
- Keep client secrets and mail passwords in a Kubernetes secret, not in git.

### Letting others in

Plain telnet sends passwords as readable text. So the game refuses a public telnet port unless you set `MUD_ALLOW_PLAINTEXT=1`. Offer one of these instead:

- **The web page** behind a proxy with a certificate.
- **Telnet with TLS**: set `MUD_TLS_CERT` and `MUD_TLS_KEY`; it listens on port 4443. A renewed certificate is picked up within a minute.

### The settings you will use

These are environment settings of the server. `docs/reference.md` lists all of them.

| Setting | Usual value | What it does |
| --- | --- | --- |
| `MUD_ADMIN` | none | The administrator’s character |
| `MUD_ADMIN_CODE` | made up | Code to make that character from another machine |
| `MUD_LIB` | `lib` | The mudlib folder |
| `MUD_BIND` | `127.0.0.1:4000` | Plain telnet |
| `MUD_TLS_CERT`, `MUD_TLS_KEY`, `MUD_TLS_BIND` | none, none, `0.0.0.0:4443` | Telnet with TLS |
| `MUD_WEB_BIND` | `127.0.0.1:8080` | The web page and the sign-in page; without it there is no web page, unless sign-in is set up |
| `MUD_WEB_URL` | none | The public https address of that page, for sign-in |
| `MUD_CONNECTIONS` | 100 | Connections at once; five places are kept for staff |
| `MUD_AUTOSAVE` | 60 | Seconds between saves |
| `MUD_BACKUPS` | 7 | Daily copies to keep |
| `MUD_MEMORY_MB` | 512 | Memory cap |
| `MUD_SHUTDOWN_WARNING` | 0 | Seconds of warning when the server is told to stop, at most 300 |
| `MUD_METRICS_BIND` | none | Numbers for Prometheus |
| `MUD_REDIS_URL` | none | A second home for saves |
| `MUD_SMTP_HOST`, `_USER`, `_PASSWORD` | none | Mail: confirming addresses and forgotten passwords |
| `MUD_GOOGLE_CLIENT_ID`, `_SECRET` | none | Sign-in with Google |
| `MUD_MS_CLIENT_ID`, `_SECRET`, `MUD_MS_TENANT` | none, none, `common` | Sign-in with Microsoft |

The address to register with Google or Microsoft is `https://your.host/auth/callback`.

## Changing the game with text tables

Most of the game is rows in text files. Put your rows in `lib/game/etc/`, in a file with the same name as the starter’s in `lib/etc/`.

### How your rows and the starter’s come together

| You write in `lib/game/etc/<table>.txt` | What happens |
| --- | --- |
| A row with a new name | It is added |
| A row with a name that exists | It takes the place of the starter’s row |
| `-name` | That row is taken out |
| `!replace` as the first line | Only your rows count |

The name of a row is its first field. The order in which the game reads them: the rows of the systems, then `lib/etc/`, then your own. The last one wins.

A system’s own table works the same way: write `lib/game/systems/<name>/<table>.txt`.

### Examples

Each block is a whole file. They work together as they stand.

`lib/game/etc/rules.txt`: shops pay 40 percent, and players may sit still for an hour.

```text
sell_percent|40
idle_minutes|60
```

`lib/game/etc/game.txt`: no auction house.

```text
feature_auction|off
```

`lib/game/etc/messages.txt`: another sentence for picking something up. `%1` is the thing.

```text
player_you_take|You pick up %1 and dust it off.
```

`lib/game/etc/channels.txt`: a channel of your own, and one less.

```text
-ooc
guild|[guild]|cyan
```

`lib/game/etc/commands.txt`: `peek` also looks, `wimpy` and `ooc` are gone, and the new channel gets its command.

```text
look|look,l,peek|self|look|||
-wimpy
-ooc
guild|guild|self|channel_cmd|||
```

Write the whole row when you replace one: copy it from `lib/etc/` and change what you need.

### The tables

| Table | What it sets |
| --- | --- |
| `game.txt` | Name, start rooms, length of a round and a day, switches (`feature_...`) |
| `rules.txt` | Numbers: levels, prices, waits, death, formulas |
| `classes.txt`, `races.txt`, `disciplines.txt` | Who a character can be |
| `skills.txt`, `skill_effects.txt` | Which skills there are, and what they do |
| `effects.txt`, `item_effects.txt` | Poison, blessings and so on; scrolls, wands and potions |
| `body.txt`, `pools.txt` | Attributes, armour places, hands; health, mana and other pools |
| `blow.txt`, `damage_types.txt`, `resistances.txt` | How a blow lands, and what hurts whom |
| `commands.txt`, `subcommands.txt`, `directions.txt` | Words players type |
| `messages.txt`, `colours.txt`, `score.txt` | What they read |
| `channels.txt`, `socials.txt` | Channels and gestures |
| `phases.txt`, `seasons.txt`, `weather.txt`, `world_events.txt` | Day, year, weather and events |
| `coins.txt` | Money |
| `login.txt`, `names.txt` | Making a character, and names nobody may take |
| `help_topics.txt`, `help_commands.txt` | The index of the help |
| `web.txt` | The browser page |
| `item_kinds.txt`, `item_fields.txt` | What `oedit` can make |
| `tactics.txt` | How monsters think in a fight: when they surround, flee, call for help or give chase |
| `skill_words.txt`, `effect_words.txt`, `behaviours.txt` | New words for skills, effects and monsters, each a function of yours |
| `renamed.txt` | Old names in saves, and what they are called now |
| `limits.txt`, `choices.txt`, `schema.txt` | What the check allows |

The first lines of each file explain its columns.

### Check, then restart

1. Run `python3 tools/check_data.py`. It checks your tables, and what the code of rooms, monsters and quests names: files, classes, quests, properties. It gives the file and line of each mistake. A line that begins with `note:` is a remark.
2. If rooms changed, run `python3 tools/check_rooms.py`.
3. Restart the game. For numbers in `rules.txt`, `update /obj/rules` in the game is enough.
4. Type `errors` in the game. A row that does not fit is skipped and stands there; the game still starts.

Save files as UTF-8.

### A system of your own

A folder in `lib/game/systems/` is a system. This one gives every player a small present once a day.

`gift/system.txt`:

```text
about|a daily gift
version|1
```

`gift/commands.txt`: the word, the file, the function, and `settle` to save the player afterwards.

```text
gift|gift|/systems/gift/gift_d|command|wa||settle
```

`gift/rules.txt` and `gift/messages.txt`:

```text
gift_gold|25
```

```text
gift_given|The mayor presses %1 into your hand.
gift_again|Come back tomorrow.
```

`gift/help_commands.txt`, with a TAB between the parts:

```text
gift	Money	gift	a small present, once a day
```

`gift/gift_d.c`:

```c
// a small present, once a day
int command(object who, string arg) {
    if (time() - who->query_prop("gift_at") < 86400) {
        "/daemon/message_d"->send(who, "gift_again");
        return 1;
    }
    int gold = "/obj/rules"->tune("gift_gold", 20);
    who->set_prop("gift_at", time());
    who->receive_gold(gold);
    "/daemon/message_d"->send(who, "gift_given", ({ "/daemon/money_d"->text(gold) }));
    return 1;
}

// every system hears what happens in the world, by the name of the function
void on_login(object who) {
    if (time() - who->query_prop("gift_at") >= 86400)
        tell_object(who, "The mayor has a gift for you.\n");
}
```

The path in the code and in `commands.txt` leaves out `/game`: your folder stands in for `/systems/gift`. After a restart, `systems` lists it.

The top of `lib/daemon/event_d.c` lists every event a system can hear, refuse or change. `docs/making-your-game.md` has a chapter on each table.

## Staff ranks and every admin command

There are four ranks, and each has the tools of the ranks before it.

| Rank | May do | Given with |
| --- | --- | --- |
| Helper | Look someone up, mute, disconnect, announce, read reports | `helper add <player>` |
| Builder | Make rooms, monsters, things and quests with the online editors | `promote <player> builder` |
| Wizard | Write files and LPC code in a folder of their own | `promote <player> wizard` |
| Administrator | Everything, everywhere | `MUD_ADMIN`, when the server starts |

There is one administrator. Give the wizard rank only to people you trust: the sandbox guards players, but a wizard’s code can still talk to them.

Most commands show how they are written when you type them alone. Not shutdown: alone, it stops the game at once. `help admin` has the list in the game.

### Looking

| Command | What it shows | From rank |
| --- | --- | --- |
| `stat <player>` | Level, money, room, clan, standing, bans; the address for the administrator only | Helper |
| `reports`, `reports clear` | What players reported with `report` | Helper |
| `mutes` | Who is muted | Helper |
| `systems` | The systems, which are on, and what they miss | Helper |
| `errors` | The latest problems: a builder or wizard sees those of their own code, the administrator all of them | Builder |
| `audit` | The staff log: who changed what | Administrator |
| `memory` | Memory, number of objects, what wizards’ code holds | Administrator |
| `economy` | Money in purses, bank, clans and auctions; the richest players | Administrator |
| `houses`, `clanadmin`, `auctionadmin` | Homes let, clans, things on sale | Administrator |
| `lockerof <player>` | Someone’s inn locker | Administrator |
| `bans`, `ipbans` | Who is kept out | Administrator |

### People

| Command | What it does | From rank |
| --- | --- | --- |
| `announce <text>` | A message to everyone | Helper |
| `mute <player> <hours> [why]`, `unmute <player>` | Silence on channels, gestures and mail | Helper |
| `disconnect <player> [why]` | Ends the connection | Helper |
| `description clear <player>` | Takes away a description that is not fit | Helper |
| `ban <player> [days] [why]`, `unban <player>` | Keeps someone out | Administrator |
| `banip <online player> [days] [why]`, `unbanip <address>` | Keeps an address out. It hits everyone behind it, so use it last | Administrator |
| `resetpw <player or account>` | You type a temporary password; they choose a new one at sign-in | Administrator |
| `helper add\|remove\|list <player>` | Names helpers | Administrator |
| `promote <player> [builder\|wizard]`, `demote <player>` | Names builders and wizards; the player must be online | Administrator |
| `erase <player or account>` | Takes someone and all their data away for good; asks first | Administrator |

### Moving

| Command | What it does | From rank |
| --- | --- | --- |
| `goto <room path>`, `goto home` | Go to a room, or to your first own room | Builder |
| `goto <player>`, `summon <player>` | Go to someone, or call them to you | Administrator |
| `wizhall` | The staff’s own hall | Builder |
| `invis`, `vis` | Players do not see you; show yourself again | Helper |

Unseen staff who speak in a room are “Someone”. Channels and `tell` still show the name.

### Changing characters

All of these are for the administrator.

| Command | What it does |
| --- | --- |
| `advance <player> <level>` | Raises a level, never lowers it |
| `setclass <player> <class>`, `setrace <player> <race>` | Changes who they are |
| `setgold <player> <amount>` | Sets the purse; the player must be online |
| `giveitem <player> <path>` | Gives a thing from `/area/`; online |
| `takeitem <player> <thing>` | Takes something away; online |
| `mailpurge <player>` | Empties a mailbox |
| `evicthouse <player or group>` | Ends the rent of a house or hall |
| `clanadmin disband <clan>`, `treasury <clan> <gold>`, `leader <clan> <member>` | Mends a clan; each begins with `clanadmin` |
| `auctionadmin cancel <id>` | Takes a thing off the auction |

### The world and the server

| Command | What it does | From rank |
| --- | --- | --- |
| `worldevent <name>`, `worldevent stop` | Starts or ends a world event | Administrator |
| `caravans`, `caravans move` | Where the caravans are; send them on now | Builder; `move` administrator |
| `threat <monster>`, `aggro <monster> <way>` | Whom a monster is angry at, and how it chooses | Builder |
| `tactics <monster>` | What a monster weighs up, and what each move is worth now; with a style, gives it that one until it dies | Builder |
| `ls`, `cat` | List a folder, show a file | Builder |
| `ed`, `mkdir`, `rm` | Edit a file, make a folder, delete a file | Wizard |
| `clone <path>` | Makes a thing or monster here | Wizard |
| `update <path>` | Loads a file again after a change | Wizard |
| `saveall` | Saves everyone now | Administrator |
| `shutdown <seconds> [why]`, `shutdown cancel` | Countdown to a stop, with warnings for players | Administrator |
| `shutdown` | Stops at once, and saves | Administrator |

Builders and wizards reach only their own folder with these file commands; the administrator reaches every file.

What staff change is kept in the staff log. `audit` shows the last lines; the file is `lib/data/log/admin.log`.

## Admin tasks, step by step

These are the jobs that come back. Each can be done while the game runs, unless it says otherwise.

### Every day

1. `reports` shows what players reported.
2. `errors` shows what went wrong in code and tables.
3. `audit` shows what your staff did.
4. `memory` shows whether something keeps growing.

### Someone misbehaves

1. Look first: `stat <player>`, and `history chat 50` for what was said.
2. Silence them for some hours: `mute <player> 24 shouting`.
3. Or send them off: `disconnect <player> <why>`. They can come back.
4. Or keep them out for some days: `ban <player> 7 <why>`. Without a number it is until `unban <player>`.
5. Only if they return under other names: `banip <player> 7 <why>`, while they are online.

### Someone forgot their password

With a mail server set up, they type `forgot` at the sign-in. Otherwise:

1. Make sure it is really them.
2. Type `resetpw <player or account>`, then a temporary password of at least 8 characters.
3. Give it to them another way than through the game. They must choose a new one when they sign in.

### Someone lost something through a fault

1. `stat <player>` shows money and level; `lockerof <player>` shows the locker. `lib/data/log/bank.log` has every change at the bank.
2. Give it back while they are online: `giveitem <player> /area/<area>/item/<file>`, `setgold <player> <amount>` or `advance <player> <level>`.
3. If more is gone, put their save of an earlier day back. The next chapter says how.

### Naming staff

1. Start low: `helper add <player>`.
2. For someone who builds: `promote <player> builder`. They get a first room, and `goto home` takes them there.
3. For someone who writes code: `promote <player> wizard`.
4. To take it back: `demote <player>` while they are online, or `helper remove <player>`. Their files stay in `lib/wizards/<name>/`.

### Taking a wizard’s work into the game

What a wizard made is a toy outside their own rooms: it cannot be sold, and their quests pay nothing. To make it real, you move it.

1. Read the files, all of them. From here on the code has the game’s own rights.
2. Copy them from `lib/wizards/<name>/` to `lib/area/<area>/`, in `room/`, `mob/`, `item/` and `quest/`.
3. Change the paths inside: `/wizards/<name>/...` becomes `/area/<area>/...`.
4. Link a room of the game to it with `add_exit`.
5. Set rewards. A quest pays what `set_reward` says, up to `quest_xp_most` and `quest_gold_most` in `rules.txt`.
6. Run `python3 tools/check_rooms.py`, commit, and restart the game.

### Changing a file while people play

1. Edit the file on the server, or in the game with `ed /area/<area>/room/<file>.c`. In `ed`, type `h` for help.
2. Type `update /area/<area>/room/<file>`. It says what is wrong, if anything. Players in the room stay there.
3. Monsters and things that exist already keep the old code; new ones get the new code.

Keep the change in git too, or the next version of your game undoes it.

### Renaming or removing something that players have

Saves hold the paths of things and the names of classes, races, skills and quests. Write a row in `lib/game/etc/renamed.txt` before you change one:

```text
file|/area/mill/item/flail|/area/mill/item/old_flail
class|mage|conjurer
quest|mill_moths|moths
```

### Stopping and starting

1. `shutdown 300 an update` warns everyone for five minutes. `shutdown cancel` calls it off.
2. Everyone is saved, and the program ends. Docker or Kubernetes starts it again if you set it so.
3. A stop from outside (`docker stop`, a new pod) saves everyone too. `MUD_SHUTDOWN_WARNING` gives players some seconds of warning then.

### Someone wants to be forgotten

1. They must be offline.
2. `erase <player or account>` says what will go. `erase <player or account> yes` does it. This cannot be undone.
3. The daily copies still hold them until those are replaced, after a week as a rule. If you use Redis, their name also stays for a week in the list of what was removed (in `store.sqlite`), so that an old copy there cannot bring them back.

## Saves, backups and restoring

Everything that must not be lost is in `lib/data/`, `lib/wizards/` and `lib/area/built/`. The game saves every 60 seconds, when a player quits, after trades and money moves, and when it stops.

### What is where

| Place | What it holds |
| --- | --- |
| `lib/data/players/<name>.o` | A character: level, money, gear, bags, locker, quests |
| `lib/data/db/store.sqlite` | What the systems keep: accounts at the bank, mail, clans, houses, auctions, rankings |
| `lib/data/*.o` | What some daemons remember, such as the channels’ history |
| `lib/data/log/` | Logs |
| `lib/data/backup/<date>/` | The daily copies |
| `lib/wizards/<name>/` | The files of a wizard |
| `lib/area/built/` | What the administrator made with the online editors |

### The daily copy

The first start of a day, or the first minutes of it while the game runs, makes a copy of all of this but the logs. Seven are kept (`MUD_BACKUPS`). They stand on the same disk as the game, so also copy `lib/data/backup/` to another machine.

### Putting one player back

1. Stop the game.
2. Copy `lib/data/backup/<date>/data/players/<name>.o` to `lib/data/players/`.
3. If you use Redis, delete the key `mud:save:/data/players/<name>.o` there. The newer of the two copies counts, so Redis would bring the present back.
4. Start the game.

What the player has at the bank, in mail or in a house is not in this file and stays as it is.

### Putting everything back

1. Stop the game.
2. Delete everything in `lib/data/` except `backup` and `log`. The files next to `store.sqlite` that end in `-wal` and `-shm` must go too.
3. Copy the content of `lib/data/backup/<date>/data/` to `lib/data/`.
4. If you need them, copy `wizards/` and `area/built/` from the same copy over those in `lib/`.
5. If you use Redis, delete all keys that begin with `mud:save:` or `mud:store:`:

   ```sh
   for p in 'mud:save:*' 'mud:store:*'; do
     redis-cli --scan --pattern "$p" | xargs -r -n 100 redis-cli del
   done
   ```
6. Start the game, and look at `errors`.

Try this once on a copy of your game, before you need it.

### Starting again with nobody

`tools/wipe_characters.sh lib --yes` deletes every character, account, house and clan. It also deletes the daily copies, since they are in the same folder. Stop the game first.

If you use Redis, it has copies that would bring everyone back. Give its address, and they go too (it needs `redis-cli`):

```sh
REDIS_URL=redis://localhost:6379 tools/wipe_characters.sh lib --yes
```

## Logs, errors and trouble

Start with `errors` in the game: it has the last 50 problems of every kind. One that happens again is not a new line: `23x` in front of it says how often. What the server itself says goes to its own output, so to the terminal, `docker logs` or `kubectl logs`.

### Reading an error

```text
3 s ago  rung in /wizards/wendy/item/bell#75: *array index out of range in /wizards/wendy/item/bell#75->rung() (line 9)
```

This says when it was, which function failed in which file, what was wrong, and on which line. `#75` is the number of that one copy. When a wizard’s code was behind a problem elsewhere, the line ends with the wizard’s name.

### The logs in `lib/data/log/`

| Log | What is in it |
| --- | --- |
| `boot.log` | Daemons and systems that did not start, and what they miss |
| `data.log` | Rows in tables that do not fit, damaged saves |
| `events.log` | Handlers (`on_...`, `may_...`) and usable things that failed |
| `quests.log` | Quest files that do not load, and rewards that could not be given |
| `shops.log` | Things in a shop's stock that do not load |
| `schedule.log` | Timers that failed |
| `saves.log` | Things in saves that the game does not know any more |
| `admin.log` | What staff did |
| `reports.log` | What players reported |
| `bank.log` | Every change at the bank |
| `wizard-<name>.log` | What a wizard’s code writes with `log_file` |

A log moves to `<name>.old` at 1 MB.

### What to do when

| What you see | Why | What to do |
| --- | --- | --- |
| “another copy of the game uses the saves” | Two games on one `lib/data` | Stop the other. In Kubernetes: `Recreate` |
| The game refuses a public `MUD_BIND` | Plain telnet would send readable passwords | Use TLS or the web page, or set `MUD_ALLOW_PLAINTEXT=1` |
| A setting does nothing | Its name is spelled wrong | Look at `errors`; the server’s output names it too |
| A changed row does nothing | The row does not fit, or a later one wins | `tools/check_data.py`, then `errors` |
| Players stand in a waiting room | The start room does not load | `update <start room>` says why; they go on by themselves once it is mended |
| “evaluation cost exceeded” or “time limit exceeded” | A script does too much at once | Mend the loop, or spread the work with `call_out` |
| “slow LPC run” | A run took over 100 ms | Look at the function it names |
| Memory keeps growing | Things are made and left lying nowhere | `memory` lists the most copies, and those that look forgotten |
| “Saving goes wrong” | The disk is full, or not writable | Make room; the game tells everyone when it works again |
| A system is missing | It is off, broken, or misses something it needs | `systems` says which |
| “Redis does not answer”, “Redis takes no saves” | Redis is away, or full | The game goes on with its files. Mend Redis; `errors` says when it is back |
| “database is locked” | Another program has `store.sqlite` open and is changing it | Close that program. The game keeps what it could not save and tries again every second |
| “slow disk: saving took … ms” | Writing to the disk took long, and the whole game waits for it | Now and then is nothing. Often: look for a faster disk, or for what else uses this one |
| Everyone has the same address | The game stands behind a proxy | Pass the real address on, or raise `MUD_IP_CONNECTIONS` |
| Nobody can use sign-in or codes | No provider or mail server is set | See the settings above |

## Updating to a newer starter

`tools/update_game.py` puts a newer starter under your game and leaves what is yours alone. Your game must be in git with everything committed, so you can go back.

1. Get the newest starter: `cd mudforge-starter`, then `git pull`.
2. See what it would do. This changes nothing:

   ```sh
   python3 tools/update_game.py ../my-mud --look
   ```
3. Do it:

   ```sh
   python3 tools/update_game.py ../my-mud
   ```
4. Look in `update-review/` in your game. It holds the new version of each starter file that you had changed yourself. Take over what you want, then delete the folder.
5. In your game, run `python3 tools/check_data.py` and `python3 tools/check_rooms.py`. The first names settings and messages of yours that have another name now.
6. Build the engine again, and start the game on a copy of `lib/data`. Sign in, walk a little, and look at `errors`.
7. Commit, and put it live.

| Yours, never touched | The starter’s, replaced |
| --- | --- |
| `lib/game/` | `src/` and `Cargo.toml` |
| Your areas | `lib/std/`, `lib/daemon/`, `lib/obj/`, `lib/systems/`, `lib/etc/` |
| Saves, wizards’ files, what was built in the game | `docs/`, `tools/`, the tests |
| `README.md` |  |
| Any starter file that you changed or took out |  |

So keep your changes in `lib/game/`. A change in `lib/std/room.c` itself means comparing it by hand at every update; the same change in `lib/game/std/room.c` does not.

If it goes wrong, go back with git, and put the copy of that morning back: the first start of a day makes one before anything is touched.
