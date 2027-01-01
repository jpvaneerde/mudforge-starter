# MudForge reference

An LPMud-style MUD engine in Rust. The driver is Rust; login, commands, rooms, monsters and
items are LPC code in `lib/`.

## Run

    cargo build --release
    MUD_ADMIN=yourname ./target/release/mudforge
    telnet localhost 4000

Create the `yourname` character before anyone else can reach the server.

## Letting others connect

Plain telnet sends passwords in clear text, so it only listens on this computer by default.
For others, turn on TLS:

    MUD_ADMIN=yourname MUD_TLS_CERT=fullchain.pem MUD_TLS_KEY=privkey.pem ./target/release/mudforge

TLS listens on port 4443. Players need a TLS-capable client, for example:

    openssl s_client -quiet -connect your.host:4443

The server refuses a public `MUD_BIND` unless you set `MUD_ALLOW_PLAINTEXT=1`.
Behind a proxy, all players share one address, so raise the per-address limits.
A renewed certificate is taken up by itself within a minute (`MUD_TLS_CHECK`, seconds); nobody is disconnected.

| Variable           | Default        | Meaning                                  |
|--------------------|----------------|------------------------------------------|
| MUD_BIND           | 127.0.0.1:4000 | Plain telnet address                     |
| MUD_TLS_CERT, _KEY | (none)         | PEM files; setting them turns TLS on     |
| MUD_TLS_BIND       | 0.0.0.0:4443   | TLS address                              |
| MUD_ADMIN          | (none)         | The administrator's character            |
| MUD_ADMIN_CODE     | (made up)      | Lets that character be made from another machine: type `<name> <code>` as its name. Without this setting the server makes a code up and writes it in its log when someone asks for the name. On the machine itself no code is needed |
| MUD_LIB            | lib            | Mudlib directory (saves in lib/data)     |
| MUD_STATUS         | Alpha          | What MUD listings show as the state of the game (Alpha, Beta, Live) |
| MUD_WIZARD_SHARE   | 10             | Percent of the game's time that one wizard's code may take |
| MUD_WIZARD_MEMORY_MB | an eighth of MUD_MEMORY_MB (64) | Memory that one wizard's code may hold; all together half of MUD_MEMORY_MB |
| MUD_WIZARD_MB      | 20             | Megabytes of files that one wizard may keep |
| MUD_BACKUPS        | 7              | How many daily copies of the saves to keep (0: none) |
| MUD_LOCK_WAIT      | 30             | Seconds to wait at the start for another copy of the game to let go of the saves |
| MUD_TLS_CHECK      | 60             | Seconds between looks whether the certificate was renewed |
| MUD_AUTOSAVE       | 60             | Seconds between saves                    |
| MUD_MEMORY_MB      | 512            | Memory cap for the server                |
| MUD_GC             | 60             | Seconds between leak checks              |
| MUD_MAX_OBJECTS    | 20000          | Rooms, monsters and things the game may have loaded at once |
| MUD_CLEANUP        | 900            | Seconds of idleness before clean_up()    |
| MUD_CONNECTIONS    | 100            | Connections the game takes at once (see "A full game" below) |
| MUD_COMMANDS_PER_SECOND | 20        | The most commands one player can give in a second; the rest wait |
| MUD_LINE_LENGTH    | 1000           | The most letters of one typed line (80 to 10000) |
| MUD_COMMAND_WORK   | 1000000        | The work one command or timer may do before it is stopped ("evaluation cost exceeded") |
| MUD_LOGIN_IDLE     | 120            | Seconds someone may sit at the login screen |
| MUD_MAIL_PER_DAY   | 400            | Codes the game mails in a day (a free Gmail account allows 500) |
| MUD_MAIL_PER_ADDRESS | 5            | Codes to one mail address in an hour     |
| MUD_MAIL_PER_PLAYER | 10            | Codes asked for from one connection address in an hour |
| MUD_IP_CONNECTIONS | 5              | Open connections per address             |
| MUD_IP_PER_MINUTE  | 20             | New connections per address per minute   |

**A setting that does nothing.** A `MUD_` name that the server does not know, or a number that is none, is named in the server's log when it starts, and among the
`errors` in the game.

**A full game.** When all `MUD_CONNECTIONS` places are taken, someone who has not signed in yet makes way for the next: first of the address that
holds the most such places, so a crowd that only knocks does not keep players out. The last places (`staff_places` in `rules.txt`, 5) are only for
the administrator, helpers, wizards and builders, so with 100 connections 95 others can play; of a small server it is at most a quarter.
Everyone who is turned away is told why, and someone new hears that the game is full before choosing a name. For more than about 1000
connections the server also needs a higher limit of open files (`ulimit -n`).

**Who sits still.** After `idle_minutes` (30) without typing, a player's connection is closed, with a warning `idle_warning_minutes` (5) before. Their character
then waits `link_dead_minutes` (10), as after a lost connection, and leaves as `quit_drop` says. All of these are in `rules.txt`; `idle_minutes|0` lets everyone sit.

## Saving

Players, and the systems that have a `sync()` (achievements, crafting, standing, pets), are saved every MUD_AUTOSAVE seconds and on shutdown
(including SIGTERM); players on quit too. A typed line may be 1000 letters long (`MUD_LINE_LENGTH`); of a longer one the first 1000 are taken, and the player is told.
The save holds what they carry, the contents of containers, and each item's variables.
Object references inside saved variables come back as 0. Things left on the floor are not saved.

**One game at a time.** The game holds `lib/data/.lock` while it runs, so a second copy cannot write over its saves. A second one waits
`MUD_LOCK_WAIT` seconds for the first to stop, and then gives up. In Kubernetes use `strategy: { type: Recreate }`: with a rolling update the new
pod would wait for the old one, and the old one for the new.

**A copy every day** goes to `lib/data/backup/<date>/`: `data` (without the logs), `wizards` and what was built in the game. The first start of a day makes
it before anything is touched, so an update that goes wrong can be undone. Seven are kept (`MUD_BACKUPS`). To put one back, stop the game and copy the files
over the ones in `lib` (first take away what is in `lib/data` but `backup` and `log`); for one player that is `data/players/<name>.o`. With Redis on, take its copy away
as well, since the newer of the two counts: the key `mud:save:/data/players/<name>.o`, or for everything all keys that begin with `mud:save:` or `mud:store:`. The copies are on
the same disk, so keep one elsewhere too.

**When saving fails** (a full disk) everyone hears it, the administrator with the reason, and `quit` warns before anything is lost. A save that cannot be read is
left as it is; its player and `data.log` say so.

**When the start room does not load** players wait in `waiting_room` (game.txt) and go on by themselves once it is mended. The administrator hears it at login.

## Someone who wants to be forgotten

`erase <player or account>` (administrator; it asks first) takes away the saves, address, linked sign-ins, mail, house, bank, market, clan membership, records and channel lines
of a character, or of an account and all its characters, and takes the name out of the logs. The daily copies still hold them until those are replaced. What
others wrote about them, a guest book in the world, and a wizard's own folder are not touched. A daemon that keeps something by the name of a player needs a `void forget_player(string name)`.

## Login protection

After five wrong passwords each further one makes the wait before the next twice as long (`password_*` in
`rules.txt`, `/daemon/guess_d`); the engine itself has no lock of its own. Password hashing runs off
the game thread. A login must finish within two minutes.

## Memory

At the cap, scripts can no longer allocate or create objects, and new connections are refused.
Commands that need little memory keep working. SQLite's own memory is not counted.
Arrays and mappings that point to themselves and can no longer be reached are freed, and logged
with the object that made them. The admin's `memory` command shows usage, the biggest clone
counts and clones that look forgotten.

## Game features

| Area     | Commands and behaviour                                                        |
|----------|-------------------------------------------------------------------------------|
| Levels   | `score`; experience is split between those who fought and are still present   |
| Classes  | `classes`, `class <name>` (permanent), `skills`; see below                     |
| Gear     | `wield`, `wear`, `remove`; head, body and shield slots                        |
| Shops    | `list`, `buy`, `sell` (half price, `sell_percent`); the stall is east of the square |
| Quests   | `quests`, `accept`, `abandon`; rewards are paid automatically                 |
| Monsters | aggressive, wandering, fleeing, pack assist, loot drops, respawn              |
| Building | `dig <direction> <name>`, `dig <way> / <way back> = <name>`, `describe <text>`; wizards only in their own rooms  |

Skills are used by name, for example `bash goblin` or `heal ann`. The number is the level needed.

Characters choose a people (`race`, once: Human, Nomad, Stonekin, Islander or Marshfolk) and a class (`class`, once). A people sets
health and mana, a resistance and a trait, and limits the classes (`races`, `classes` and `help races` show what each follows).
A class may have other names too (the aliases in `classes.txt`): warrior is Guardian, cleric Healer.

| Class       | Role                         | Skills (level)                                                                                              |
|-------------|------------------------------|-------------------------------------------------------------------------------------------------------------|
| Guardian      | tank                         | bash 1, block 1, taunt 2, charge 3, disarm 4, guard 5, whirlwind 8, wall 10, rally 12, shieldbash 14, steadfast 18, unbreakable 25 |
| Duelist | melee damage                 | riposte 1, lunge 2, feint 3, disarm 4, parry 5, execute 6, cleave 8, focus 10, bladedance 15, perfectcut 25 |
| Rogue | stealth and burst            | backstab 1, dodge 1, sneak 2, trip 3, poison 4, flurry 5, parry 5, bleed 6, track 7, cheapshot 9, vanish 12, assassinate 25 |
| Mage    | fighting spellcaster           | fireball 1, frost 2, silence 3, aegis 3, burn 4, lightning 5, stun 7, inferno 10, shatter 15, rend 20, sunburst 25 |
| Healer   | healer and support           | heal 1, shield 2, smite 2, bless 3, silence 3, revive 5, cleanse 7, wall 10, renew 14, radiance 20, lifeweave 25; a discipline (`discipline`) from level 10 |
| Seer    | foresight and control        | foresee 1, thorn 1, hex 3, silence 3, calm 5, mend 4, herblore 9, warding 10, gale 12, dreamwalk 20, storm 25 |
| Ranger | ranged hunter                | shoot 1, snare 2, mark 5, track 7, bond 7, aimedshot 9, howl 15, volley 20, killshot 25                       |
| Bard     | songs: buffs and control     | jeer 1, courage 2, lullaby 4, soothe 5, discord 6, ballad 8, dazzle 10, march 18, requiem 22, anthem 25      |

Balance: `python3 tools/balance_sim.py [melee|caster] [elite] [race] [discipline]` simulates solo fights against monsters of your own
level and prints, for each class at five levels, how many fights in a row it wins before it must rest, the health each fight costs
and the seconds a kill takes. It reads the classes, races, skills, effects and formulas from the tables, your game's changes in
`/game` included, and uses whichever skill looks best each round. As shipped, a kill costs about 5 to 15% of a fighter's health, and
less for a caster, who rests for mana. Its last lines name what your tables use and it does not know (steps and words with code of your own).

Everyone with a class can `flee`. The skills are in `lib/etc/skills.txt`, and what they do in `skill_effects.txt`.

A player at 0 health falls senseless for 30 seconds. A Healer standing where they fell can
`revive` them, and then nothing hits them for three rounds and they can always walk away (`revive_rounds`); otherwise they wake in the square, or sooner with `release`.

## Levels

The highest level is 25, set to take about a year at 2 hours a day (730 hours).

| Level | Hours played | At 2 hours a day |
|-------|--------------|------------------|
| 5     | 4.5          | 2 days           |
| 10    | 42           | 3 weeks          |
| 15    | 151          | 11 weeks         |
| 20    | 368          | 6 months         |
| 25    | 730          | 1 year           |

These are estimates: they assume 100 fights an hour against monsters of your own level.
`max_level`, `hours_to_max` and `kills_per_hour` are in `lib/etc/rules.txt`: put yours in `lib/game/etc/rules.txt` and `update /obj/rules`. (`lib/obj/rules.c`
only holds what counts when the file says nothing.)
With another `max_level` the monsters and skills are spread over the new range: level 1 stays level 1 and the top stays the top. A weapon or
armour counts as written for someone of level 1, and grows with the range towards the top. A level always takes one fight at least.
Monsters more than 3 levels below you give less experience, and one kill can never give more than
twice what a monster of your own level is worth, so low characters can't be carried up.

The road to the high levels starts south of the stream: bandits (4), bog trolls (7), skeleton
knights (10), cave drakes (13), ogres (16), wraiths (19), hill giants (22) and dragons (25).

## Accounts, Google and Microsoft sign-in
Players log in with a character name or email address and a password. With a provider configured they
can also type `google` or `microsoft`: open the link shown, sign in, and type the code from the page
back into the game. A new account made this way must still set a password.

In game: `account`, `email <address>`, `link google|microsoft` then `link <code>`, `unlink <provider>`.

A sign-in is linked to an existing character automatically only when **both** sides have proved the
email address (the provider vouches for it, and the character's address was verified by an earlier
sign-in). If the character's address was only typed in, the player must give its password once.
Google addresses count as proven for Gmail and Workspace; Microsoft ones for personal accounts, your
own tenant, or tokens carrying `xms_edov`. Without a mail server there is no verification mail and no password reset.

### Setting up the providers
Redirect URI for both: `https://your.host/auth/callback`
- Google: Cloud console > APIs & Services > Credentials > OAuth client ID, type "Web application".
- Microsoft: Entra admin centre > App registrations > New registration. Platform "Web", add a client
  secret. Choose "any organizational directory and personal accounts" for public sign-up. For work or
  school accounts from other tenants to auto-link, add the optional claims `email` and `xms_edov`.

| Variable | Meaning |
|---|---|
| `MUD_GOOGLE_CLIENT_ID`, `MUD_GOOGLE_CLIENT_SECRET` | turns Google on |
| `MUD_MS_CLIENT_ID`, `MUD_MS_CLIENT_SECRET` | turns Microsoft on |
| `MUD_MS_TENANT` | `common` (default), `consumers`, or your tenant id to allow only your organisation |
| `MUD_WEB_URL` | public address of the sign-in page (https) |
| `MUD_WEB_BIND` | where the page listens, default `127.0.0.1:8080`; put a TLS proxy in front |

In Kubernetes, keep the secrets out of git:

    kubectl -n mudforge create secret generic mudforge-oidc \
      --from-literal=MUD_GOOGLE_CLIENT_ID=... --from-literal=MUD_GOOGLE_CLIENT_SECRET=... \
      --from-literal=MUD_MS_CLIENT_ID=... --from-literal=MUD_MS_CLIENT_SECRET=...

Then point `your.host` at the
ingress, and restart the pod. Test sign-in locally against a fake provider: `python3 test_oidc.py`.

## Email confirmation and password reset
With a mail server configured, a new address gets a code (`verify <code>` in game; `verify` sends a new
one), and typing `forgot` at the password prompt mails a reset code. Only confirmed addresses can
reset a password. Codes work once, last 15 minutes and allow few guesses. Sending is limited to one a
minute and 5 an hour per address, 10 an hour per player connection address, and 400 a day.

With Gmail: use a separate account, turn on 2-Step Verification, and create an app password at
<https://myaccount.google.com/apppasswords>. Then:

    kubectl -n mudforge create secret generic mudforge-smtp \
      --from-literal=MUD_SMTP_HOST=smtp.gmail.com \
      --from-literal=MUD_SMTP_USER=yourgame@gmail.com \
      --from-literal=MUD_SMTP_PASSWORD='xxxx xxxx xxxx xxxx'

Also optional: `MUD_SMTP_PORT` (587 with STARTTLS; 465 for TLS) and `MUD_SMTP_FROM`. Restart the pod
afterwards. Any other SMTP service works the same way.

## World chat

| Command                 | What it does                                  |
|-------------------------|-----------------------------------------------|
| `chat <message>`        | Speak to everyone online (one every 2 s)      |
| `chat off`, `chat on`   | Mute or unmute the channel; remembered        |
| `history [channel] [n]` | The last n messages (15 by default, up to 100)|

History is kept in `lib/data/chat.o`, so it survives restarts.

The admin can `mute <player> <hours>` (1 to 8760), `unmute <player>` and list them with `mutes`.

The admin can also `resetpw <player>`: type a temporary password (hidden), and pass it to the player.
It replaces the old one at once, logs the character out, and must be changed at the next login.
A muted player can't use `chat`, `say`, `tell` or party chat. Mutes apply to offline players too
and survive restarts.

## Parties

| Command                    | What it does                                        |
|----------------------------|-----------------------------------------------------|
| `invite <name>`            | Leader invites a player (up to 6 in a party)        |
| `join <name>`              | Accept an invitation                                |
| `party`                    | Members' class, health, mana and location           |
| `psay <text>` or `p <text>`| Party chat                                          |
| `follow <name>`, `follow`  | Walk with a party member in your room, or stop      |
| `leave`, `kick <name>`     | Leave, or remove someone (leader only)              |

Members in the same room as a kill share its experience and gold, and it counts for their quests,
even if they did not land a blow. Parties end when members log out.

The admin also has `advance <player> <level>` (a level only goes up), `setclass <player> <class>` and `setrace <player> <race>`.

## Aggro

Monsters keep a threat table. Damage builds threat, as does healing, shielding or blessing
someone they are fighting. Guardians build double; Rogues, Seers and Rangers 80%. A rival must reach 110% of the
current target's threat to pull the monster away, and `taunt` puts you on top for 3 rounds.

All of these numbers are in `lib/etc/rules.txt` (yours in `lib/game/etc/rules.txt`). After a change type `update /obj/rules`; no restart needed.
`aggro` there picks the behaviour: `"threat"`, `"first"`, `"weakest"` or `"random"`.
One monster can differ by setting these in its `create()`:

    aggro = "weakest";      // or "threat", "first", "random"
    aggro = "off";          // no threat table: never switches, ignores taunt
    switch_margin = 150;    // harder to pull than normal

Wizards can change a monster that is already there with `aggro <monster> <mode>`
(`default` returns it to the rules). This lasts until that monster dies.
Wizards can watch a monster's table with `threat <monster>`.

## Monsters with weapons and classes

In a monster's `create()`, after setting `level`:

    train("guardian");           // or duelist, rogue, mage, healer, seer, ranger, bard
    arm("/area/demo/item/quarter_staff");         // weapon
    dress("/area/demo/item/leather_cap");         // armour
    gear_drop = 30;            // percent chance each piece is left behind on death

A trained monster uses its class skills by itself, at 60% of a player's direct damage.
It does not use taunt, charge, sneak, backstab, revive or flee (use `flee_below` for running).
`disarm` knocks its weapon to the floor, where you can `get` it before it does.
The goblin has a club, the goblin shaman is a Mage, and the old monk at the stream is a Guardian.

How to write rooms, things, monsters and quests, with an example from start to finish and every function they can use: [world.md](world.md). Dug rooms are remembered in
`lib/data/built.o`, so include `lib/data` and `lib/area/built` (the folder `built_dir` names; rooms dug by an older version are in `lib/room/built`) in backups.

## Death
Everything you carry drops where you fall (anyone can pick it up, and it lasts an hour), a tenth of your gold spills there, and you lose half the
experience your current level took to reach, which usually drops you a level. Level 1 loses no experience, and gold in the bank is safe.
Experience stops at the top level. Dropped gear does not survive a server restart. What a death costs is in `rules.txt`: `death_drop`, `death_minutes`,
`death_xp_loss_percent`, `fall_gold_percent`, `death_wake`, `fallen_seconds` and `permadeath`.

## Keeping your things
If your connection drops, your character stays in the world for 10 minutes (`link_dead_minutes`), where it can still be
attacked; log in again to carry on where you were. What you carry when you quit, or when those 10
minutes run out, is left on the floor and crumbles after 10 minutes; `quit` says so first and wants to be typed again. In the middle of a fight it refuses
(`quit_in_fight|on` in `rules.txt` allows it). In `rules.txt` `quit_drop` can be `carried` (what is worn or wielded stays yours) or `none` (everything does), and `quit_warning|off` leaves out the
question. To keep something, take it to the inn (up from the village square) and `store` it:
that is free, and it stays in your locker for good (`locker` lists it, `retrieve` takes it out). `store all` puts everything away.
Anything dropped or looted and left lying also crumbles after 10 minutes (`litter_minutes`), and gear where you died
after an hour, except in the room that put it there. A server restart or a second login to the same
character does not count as leaving.

Signing out does not undo things: the wait before a skill or potion can be used again goes on, and poison, blessings and other effects
are still there with as many rounds left. `keep_waits|off` and `keep_effects|off` in `rules.txt` make every sign-in a fresh start.

Unique things (`set_unique()`, such as the crackling staff) exist once in the world. They cannot be
stored or shut in a container, are not saved, and return to their home room once lost.

## Changing the world without a restart
Set `MUD_CONTENT` to a `.tgz` made by `tools/pack_content.sh <mudlib> <archive>` (areas, rooms, `obj/rules.c` and every `rules.txt`). The running game
checks it every `MUD_CONTENT_EVERY` seconds (10 by default) and, when it changes, loads the changed rooms afresh (players stay in
them); new monsters and items use the new code, ones already in the world keep the old code until they are replaced. New numbers count at once. A change to a
file that only other files inherit shows in a room once that room is next loaded. In-game edits to area files are lost when the
archive changes the same file, or on restart.

## Mudlet: health bars and map
In Mudlet open the Package Manager, choose Install, and pick `client/mudforge.mpackage` (built from `mudforge.xml` by `tools/make_mudlet_package.py`, which can name your server and you), then reconnect.
The map draws itself as you walk; no `start mapping` is needed. Ways with a name of their own ("old mine") are on it as special exits. Mudlet's own interface shows the health
and mana bars.
The server sends `Char.Vitals`, `Room.Info`, `Char.Status` (fighting or not, target health, potion cooldowns, pvp) and `Comm.Channel.Text` (world chat) over GMCP.

## Properties and no-magic rooms

Anything that inherits `std/object` (rooms, items, monsters, players) carries named values,
saved with the object: `set_prop("name", value)`, `query_prop("name")`, `has_prop("name")`,
`remove_prop("name")`, `query_props()`. Use them for quest flags, timed buffs and room rules.

A room with `set_prop("no_magic", 1)` stops magic spells there (fireball, frost, silence, burn,
lightning, heal, shield, bless), for players and monsters.

A room with `set_prop("no_combat", 1)` allows no fighting: `kill` and attack skills are refused,
monsters will not attack there, fights already under way stop, and poison and bleeding pause.
Healing and buffs still work. The village inn has both flags.

`assess <monster>` runs a few dozen pretend fights between you and it, using current health, gear
and level, and says roughly how likely you are to die. Skills and party help are not counted.

## Potions, bags, hands and the locker

The innkeeper (the inn is also a shop: `list`, `buy`) sells healing and mana potions, greater
ones, and a leather bag. `drink <potion>` restores health or mana. A potion is not used up if it
would do nothing, and after one you wait `potion_cooldown` seconds (`rules.txt`; 50,
which is 25 rounds) before the next of the same kind; health and mana have separate timers.
Potions are built on `std/potion.c`: `set_potion(health, mana)` in `create()`.

You have two hands. A weapon takes one (`set_hands(2)` for a staff or other two-hander takes both)
and anything else you carry loose takes one each. A full hand means you can't `get` more: put it
straight in your bag instead (`put <thing> in bag` works on things lying in the room) or `wear`
armour from the floor. Buying or retrieving with full hands puts the thing in your bag if it fits.

A bag is any container with `set_capacity(10)`. It is carried on your back and takes no hand; you
can carry one, and it holds ten things but no other container. `inventory` lists what is in it
and `look in bag` does too. `unwield` stops wielding: a two-hander then takes one hand instead of both. Things in the bag can be dropped, sold and stored without taking them
out; to drink a potion or wield something, take it out first (`get <thing> from bag`).

Each player's locker holds fifty things (`locker_slots` in `rules.txt`); a bag with things in it
counts as one. `locker` shows it from anywhere, storing and taking out is done at the inn. The
admin sees anyone's with `lockerof <player>`, online or not.

## Language additions

- Default and rest arguments: `int add(int a, int b = 10, mixed ...more)`; `varargs` is accepted.
- A call on an array calls every element and gives an array of the answers:
  `all_inventory(room)->short()`.
- `call_other(ob, "fn", args...)` and `apply(ob, "fn", ({ args }))` when the function name is a variable.
- `map` and `filter` also work on mappings (the callback gets key and value); `unique(array)`.
- Introspection: `function_exists("fn"[, ob])`, `inherit_list([ob])`, `functions([ob])`, `variables([ob])`.
- Text: `wrap_text(text, width[, indent])`, `columns(list[, width])`, `format_table(rows[, headers])`,
  `ansi_strip(text)`; `sprintf` knows `%|10s` (centre) and `%05d` (zero pad).
- Debugging: `dump_value(x)`, `trace()` (the objects on the call stack),
  `log_file("name.log", "text")` which appends a stamped line to `data/log/name.log` (1 MB per file). A wizard's code always writes to `wizard-<name>.log`.
- `save_data(key, value)`, `load_data(key)`, `delete_data(key)`, `data_keys()` keep values for the
  object's own uid: a wizard's code reaches that wizard's data only, root code reaches the mudlib's.
  Up to 100 keys of 64 KB each, under `data/store/<uid>/`, and mirrored in Redis when it is on (the newer copy wins).

## Events

`/daemon/event_d` announces what happens and any object can react by defining a function:
`on_enter(who, from)`, `on_leave(who, to)`, `on_death(victim, killer, fighters)`,
`on_hit(attacker, victim, damage)`, `on_give(giver, taker, item)`, `on_attack(attacker, victim)`, `on_skill(who, skill, target)`,
`on_level(who, level)`, `on_quest_done(who, id)`, `on_get`/`on_drop`/`on_wear`/`on_wield(who, item)`,
`on_buy`/`on_sell(who, item, price)`, `on_gather(who, material)`, `on_craft(who, item)`, `on_login(who)` and `on_quit(who)`.
Everyday things too: `on_say(who, text)`, `on_emote`, `on_social(who, word, target)`, `on_ask(who, monster, topic)`, `on_look(who, thing, words)`, `on_open`/`on_close`/`on_lock`/`on_unlock(who, direction or box)`,
`on_light`/`on_douse`/`on_eat`/`on_drink`/`on_remove(who, item)`, `on_put(who, item, container)`, `on_use(who, thing, target)`, `on_rest`/`on_stand`/`on_sleep`/`on_wake(who)`. The thing that it is about hears it as well.
`skill`, `attack`, `buy` and the other player events come from players only. A room and everything in it hear
the room's events. `"/daemon/event_d"->listen("phase", this_object())` hears an event anywhere (the
clock sends `phase` and `weather`). A handler that fails is logged to `data/log/events.log`, shown by `errors`, and
nothing else is affected. What a wizard made hears the events of the wizards' own rooms, and `phase`, `weather`, `world_event` and `chat`; never what is said or done elsewhere, nor mail.
Functions `may_<what>` and `adjust_<what>` can refuse what is about to happen or change a number; they are listed at the top of
`event_d.c`, and only the game's own code is asked, never a wizard's. `give <thing> to <someone>` is the new command behind `on_give`.

## Story quests

Quest files live in `/area/<area>/quest/` and inherit `systems/quests/quest` (see its header for the format):
steps of the types in `steps.txt` (`kill`, `visit`, `get`, `deliver`, `talk`, `gather`, `level`...), a reward in experience, money and things (`set_items`),
a quest that must come first (`set_after`) and hours after which it may be done again (`set_repeat`). `/systems/quests/quest_d` loads them at start,
follows the events, and keeps progress in the player's `story` property. Start one with
`"/daemon/system_d"->ask("quest_d", "start", ({ player, id }))` (the old monk does it on arrival); `quests` lists progress.
Only trusted code (no wizard code in the call chain) can start or advance quests, and rewards are
capped (`quest_xp_most`, `quest_gold_most`), so a wizard's script cannot hand them out. A notice board offers the same quests (`accept <id>`).

## Timers and the clock

`/daemon/schedule_d` runs a function at a time and survives restarts:
`schedule(file, fn, delay_seconds, arg)`, `schedule_every(file, fn, seconds, arg)`, `cancel(id)`.
A wizard's jobs may only call that wizard's own files, 20 at a time. A job that fails is in `schedule.log` and among the `errors`.
`/daemon/time_d` is the game clock: a game hour is 2 real minutes. The parts of the day, the seasons and the weather are
tables (`phases.txt`, `seasons.txt`, `weather.txt`). `time` shows it. Players in rooms with `set_prop("outdoors", 1)` are
told when the phase or weather changes.

## Monster states

Every monster has a state: `idle` (the usual), `sleep`, `guard`, `patrol` or `flee`, and your own.
`set_state("sleep")`; `set_route(({ rooms }))` for patrol; `wake_chance` and `wake_state`.
Transitions are rules: `add_transition("idle", "sleep", "night", 0)`; the conditions are `hurt`,
`rested` (health percent), `enemy`, `calm`, `player_near`, `alone`, `dawn`/`day`/`dusk`/`night`, or a
function `cond_<name>(value)` of your own. Define `enter_<state>()` and `leave_<state>()` to act on
changes, and `do_<state>()` for something it does every few seconds. States and conditions for any monster are in `behaviours.txt`. A sleeper wakes when hurt or by chance when a player arrives; a guard steps in when a
player attacks anyone.

## Monsters that think

Without more, a monster strikes each round, or uses a skill of its class. Give it one or more styles in `create()` and it weighs up what it does:

    set_tactics("pack");            // or several: "caster,grudge"
    set_kin("goblins");             // who counts as its kind; without it, its pack, or else its word in setup()

| Style | What it does |
|---|---|
| `pack` | surrounds its foe (who then walks away less easily and takes more), goes for the weakest, calls others, comes after who runs |
| `coward` | runs for help and comes back with others, flees when it loses, keeps out of the way of who hurt it before |
| `gang` | calls one of its kind when it is hurt, goes for who is nearly down |
| `caster` | steps back: blows barely reach it, spells do. Slow it, and it cannot |
| `healer` | heals its kind, and itself (give it mana: `train("healer")`) |
| `protector` | takes half the blows for one of its kind that is hurt worse |
| `grudge` | attacks who hurt it before, and comes after them for a room or two |
| `cunning` | against a party: the caster first, and whoever is nearly down |

The styles are rows of `lib/etc/tactics.txt`: when (`fight`, `sight`, `gone`), a move, a formula that says what the move is worth now, and the
seconds before it may do it again. An ordinary round is worth 50; the best move above that is made. Change them, or add styles, in
`lib/game/etc/tactics.txt`; after that, `update /daemon/tactics_d`. One monster can have a row of its own, and a move of its own:

    add_tactic("fight", "flee", "if(hp < 30, 80, 0)", 20);
    add_tactic("fight", "stomp", "if(foes > 2, 70, 0)", 15);
    int move_stomp(object foe, string rest) { ...; return 1; }      // 1: that was its round, 2: it took no time, 0: nothing came of it

The moves and the numbers for the formulas are in `behaviours.txt`, each a function, so a game can add both. A wizard types `tactics <monster>` to see what
each move is worth at this moment, and `tactics <monster> pack,grudge` to try another style until it dies.

One that left its place by such a move goes home when it is over. Nobody is followed through a shut door or a gate, into a room with `no_combat`, or
further than `tactics_rooms_most` rooms. A taunt comes before its own choice of a target. Who it has killed it bears no grudge. The numbers
(`tactics_...`) are in `rules.txt`, and `tactics|off` there makes every monster fight the plain way again.

## Redis
Set `MUD_REDIS_URL` (for example `redis://mudforge-redis:6379`) and every save is also written to Redis,
under `mud:save:`. When a character is loaded, the newer of the file and the Redis copy is used, so a
Redis that was down or emptied cannot bring old data back. The files stay the safe copy: with Redis down
the game carries on (it stops trying for 5 seconds after a failure) and saves still reach the files. `errors` says when Redis stops answering or takes no saves (it is full, say), and when that is over.
What is removed while Redis is away (a sold thing, a lifted ban, an erased character) is remembered in `data/db/store.sqlite` and removed there as soon as it is back, so an old copy never returns. That note goes a week later.
`MUD_REDIS_SAVES=0` keeps Redis for scripts only.

Trusted code (not wizards) can use it from scripts: `redis_enabled()` and `redis_cmd(({ "INCR", "kills" }))`.
Only a list of simple commands is allowed (strings, counters, hashes, lists, sets, sorted sets), and the
key always gets `mud:app:` in front, so scripts cannot touch the saves. Run Redis with
a volume of its own and writing to disk (`appendonly yes`), and let only the game connect to it.

## Limits that keep one bug from hurting everyone
The game holds 20,000 objects at once (`MUD_MAX_OBJECTS`; rooms nobody visits are cleared away, so a world may be much larger). One command may make
1,000 objects, a wizard may own 2,000 and have their code load 2,000 places of the game, and 500 places are kept back so people can
always log in. A command that fails throws away what it made and left nowhere. Wizard code cannot log
players out, save them, or pay out more than a monster is worth (`trusted()` is true only when no
wizard's code is in the chain of calls). An engine error drops one command and the game carries on.
A connection that types nothing at the login screen for 2 minutes (`MUD_LOGIN_IDLE`) is closed.

## Scripting
Beyond the basics the interpreter has `*= /= %= &= |= ^= <<= >>=`, `<< >> ~`, `do while`,
`foreach (i in 1..10)`, commas in `for`, `'a'` and `0x1f` constants, and `min`, `max`, `abs`,
`trim`, `repeat_string`, `range`, `sort_array(list, 1)`, `room_id` and `gmcp`.
For lists of everyone: `top_by(board, "gold", 10)` gives the ten names with the highest number in a mapping of mappings, `sum_by(board, "gold")` adds them up. One array or
mapping holds 200,000 things in the game's own code and 10,000 in a wizard's.

## Colour and emphasis
**Long lines** are broken between words to fit the window of a plain telnet program (`wrap_text|auto` in `rules.txt`; `off`: never). Clients with GMCP (Mudlet, the
web page) fold them themselves, and a screen reader gets them whole. Players choose with `wrap on`, `wrap off`, `wrap 80` or `wrap usual`. So write a room's text as one long
line, without breaks of your own.

Rooms, monsters, combat and chat are coloured; players can type `colour off`. In world files use
`style(text, styles)`, with any of `bold italic underline red green yellow blue magenta cyan white grey`:

    set_long("A worn " + style("well", "bold") + ". " + style("It hums.", "italic cyan"));

Players cannot inject codes: control characters are removed from everything they type.

## World layout
    lib/area/<area>/room/   places          lib/obj/    game services: login, player, chat, ...
    lib/area/<area>/mob/    monsters        lib/std/    base classes
    lib/area/<area>/item/   things          lib/room/   limbo, and rooms dug in game

See `lib/area/demo/README.md`. To add an area, copy that folder and link one of its rooms to the village. The folders of the world are named in
`content_dirs` (`game.txt`); `lib/etc/` has the tables, `lib/systems/` the optional systems and `lib/game/` what a game changes.

## Test

    cargo build --release && python3 tools/run_tests.py -j 2

Some tests need `openssl`, `redis-server` or the Python packages `websockets`, `cryptography` and `playwright`. `python3 tools/check_data.py` and
`python3 tools/check_rooms.py` check the files without playing.

## The driver

The admin can `clone <path>`, `update <path>`, `goto <room>`, `memory` and `shutdown`.
`clone /test/selftest` checks the driver.

The language and every function the engine gives to LPC code are in [functions.md](functions.md).

**Permissions** follow call_out, heart_beat, input_to, add_action, sockets and closures.

### Wizards and the editor

The admin runs `promote <player>`. A wizard gets `ls`, `cat`, `mkdir`, `rm`, `ed <file>`,
`clone`, `update` and `goto` (the last two say what is wrong with a file that does not work), limited to `/wizards/<name>/` (the admin can use any path).
In `ed`, type `h` for help.

### Limits to know about

- Not there: MySQL. What LPC of other engines has and this one has not is in [functions.md](functions.md).
- `catch` cannot catch running out of evaluation cost.
- Closures capture local variables by value.
- `private` hides functions from other objects. Variables are only reachable inside their object
  anyway, and parents that declare the same variable name share it.
- Public functions can be called by anyone. Permissions follow the code that runs, not data that
  a wizard stored in another object, and wizard code can still prompt players for input.
  Give wizard rights only to people you trust.
- Driver callbacks must check `called_by_driver()`. `previous_object()` is also 0 when the
  caller has destructed itself.
- Wands can hit other players, although `kill` refuses them.

## Running the server

- **Restart countdown:** the admin types `shutdown 120 an update` (1 to 3600 seconds). Players are told at 5 and 2 minutes, 1 minute, 30 and 10 seconds, and in the last five seconds, and are saved when the server stops. `shutdown cancel` calls it off; plain `shutdown` is at once. A SIGTERM from Kubernetes still gives `MUD_SHUTDOWN_WARNING` seconds of warning.
- **Time limit:** one run of LPC (a command, call-out or heart beat) may take 1 second (`MUD_LPC_MS`). What the game's own code waits for Redis or the disk does not count (up to ten times as long), so a sale is not cut off halfway. Beyond that it is stopped with "time limit exceeded" and cannot be caught. Runs slower than `MUD_SLOW_MS` (100) are logged as "slow LPC run".
- **Metrics:** set `MUD_METRICS_BIND` (such as `0.0.0.0:9100`) for a Prometheus page at `/metrics`: players, connections, objects, memory, commands, errors, timeouts, slow runs, tick time and uptime. Keep that port away from the internet.

## Players

- **PvP** is off by default. `pvp on` from both players allows fighting outside safe rooms; it can't be switched off for a minute after a blow, and winning gives nothing.
- **Talking:** `ask monk` lists topics, `ask monk about well` answers. Monsters set them with `add_topic("a|b", "text")`, `"@func"` for an answer that calls a function, and `set_topic_default`.
- **Gathering and crafting:** a room with prop `gather` ([ "herb": ({ path }) ]) lets `gather` find materials. A room with prop `crafting` ({ "alchemy" }) is a station: `recipes` lists them, `craft <recipe>` makes the thing for materials and a gold fee. Recipes are in `lib/systems/crafting/recipes.txt`.
- **Help and hints:** `help <topic>` reads `lib/help/<topic>.txt`. Characters below level 7 get a one-time hint at the first fight, pickup, purchase, fall and level; `hints off` silences them.

## The world's mechanics: doors, light, food, attributes, weather, standing

**Doors and keys.** `add_door("north", "closed")` or `add_door("north", "locked", "iron key")` in a room's `create()`; the room beyond is kept in step. Players `open`, `close`, `lock` and `unlock <direction>`; a key is a `std/key` with `set_key_id("iron key")`. Monsters wander only through open doors. Whoever flees, player or monster, takes a way that is open to them: not through a shut door (`flee_through_doors|on` in `rules.txt` allows it), a gate that keeps them out, or where a `may_move` refuses.

**Secret ways.** `hide_exit("crack", "panel")`: the exit is there for monsters and staff, and for each player once they have looked at the panel, or followed a friend through it. They keep it (`found_ways` in the save).
In the game: `redit hide crack = panel`.

**Holding on to people.** A prison, a maze: a room with `may_move` and `may_recall` lets nobody out before it wants to, not by walking, fleeing, `recall`, `home`, `visit`
or a skill that recalls or teleports, and who signs out there comes back there. `may_rest`, `may_sleep`, `may_store` and `may_quit` refuse those commands. Each returns the text to show, or 0:
`string may_recall(object who, string path) { return who->query_prop("pardoned") ? 0 : "The bars hold."; }`. Falling in a fight and the staff's `summon` still get someone out,
and who closes the window instead of typing `quit` leaves after `link_dead_minutes`.

**A toll.** `may_move` is asked last, once, when nothing else is in the way, so it may take its price: `string may_move(object who, string way, string path) { return who->is_player() && !who->pay(5) ? "The ferryman holds out his hand." : 0; }`

**Light.** `set_prop("dark", 1)` makes a room dark: `look` shows nothing and players miss four blows in ten. A lit `std/torch` (torch 10 minutes, lantern an hour; `light`, `douse`) carried or lying in the room, or the `light` effect, lights it for everyone there. The inns sell both. What is burnt stays burnt, in a locker and after signing out too (`keep_fuel|off` in `rules.txt`: it is full again); `set_fuel(seconds)` on one fills it up.

**Food.** `std/food` (`set_food(health, regen per beat, seconds)`; a `drink` prop for drinks). One meal at a time, no hunger: it is a comfort, not a chore.

**Attributes.** Might, Agility, Vigor, Intellect, Spirit: 10 plus people plus class, and a point to `train` each level (`/std/skills`). Might adds to damage, Agility to dodging, Vigor to health, Intellect to mana, Spirit to recovery. Skill unlock levels follow the game's top level (`scale_skill_level` in `/obj/rules`).

**Weather and damage types.** Storm adds two seconds to every step on the overland map, rain and fog one. Out of doors, rain and storm take a quarter off fire and a storm adds a quarter to lightning (`weather_shift` in `std/living`). Fog hides the land out of doors: a smaller overland map, no named places in the square text, an empty `scan`, and 40% of aggressive strikes lost (`std/overland`, `qol_d`, `std/monster`). Wild creatures get natural resistances by kind (`std/foe`).

**Roads and directions.** Roads are the squares whose letter has the tag `road` in `lib/map/ground.txt` (`=`, and `#` for a bridge or ford). They are quick to walk and kept clear of wild creatures. A square beside or on a road says where it goes on. `where <place>` (or asking a person) gives a compass bearing and a rough distance.

**Caravans.** Bands listed in `lib/systems/caravans/caravans.txt` camp on the overland map, each on two neighbouring squares: a wagon of wares (a shop) and a mending fire. The camp is no-combat ground. Once a real day a band moves on a day's travel and its place is saved. An empty file means no bands.

**Standing.** `/systems/factions/faction_d`: a group's own creatures do not attack someone it holds dear (`friendly`); `add_gate(dir, faction, points, why)` closes an exit to those it doesn't; a quest can ask for standing (`set_requires`); the village's shops refuse the Hated.

**Staff.** Ranks: helper, builder (the online editors), wizard (files and code too), administrator (`promote <player> [builder|wizard]`). Each has the tools of the ranks before it. A new builder or wizard gets a first room, `/wizards/<name>/rooms/home`; `goto home` goes there. `invis` and `vis` hide staff from players in rooms, `scan`, `who` and `tell`: what they do is not seen, and what they say or act out comes from "Someone". A `tell` and the channels keep their name, and whoever gets a `tell` can `reply`. By name nobody finds them: `look`, `finger`, `invite`, `trade` and the rest answer as if they were away.

**Builder tools without LPC** (`lib/obj/builder.c`, `lib/systems/quests/qedit.c`): `redit` sets darkness, no-combat, no-magic, details, doors and ambient lines on the room you stand in; `shedit` makes it a shop; `qedit` writes quests (a wizard's pay nothing; the administrator's pay as written) and `medit <monster> quest <id>` has a monster give one. Help: `help wizard`, `help builders`, `help world`, `help attributes`. Tests: `test_world_mechanics.py`, `test_attributes.py`, `test_effects.py`, `test_staff.py`, `test_builders.py`.

## Building in the game

Wizards (the admin anywhere, others in rooms of their own directory, starting from `goto home`) have `dig <dir> <name>`, `describe <text>`, `title <name>` (rename the room), `addmob <path>` and `additem <path>` (put out whenever the room loads, up to 10), `unstock <path>` and `undig <dir>` (close a dug exit). Everything is kept in `data/built`.

## Gold sinks: houses, clans, vanity

Prices are counted in **play days**: the gold an average day of play earns over the first six months at the designed pace (100 fights an hour against monsters of your own level, 2 gold per level each, 2 hours a day). `play_day` in `lib/obj/rules.c` works it out from the levelling settings, so prices follow them (the prices themselves are in the `rules.txt` of each system); today a play day is about 5,800 gold. A player who saves half of what they earn buys a house in about six months; the dearest vanity takes years. Change a number, then `update /obj/rules`.

| | play days | gold now |
|---|---|---|
| House (rent 1 day per 7 days) | 90 | 523,000 (rent 5,800) |
| Clan founding | 6 | 34,800 |
| Clan hall, from the clan treasury (rent 4 days per 7) | 600 | 3,484,000 (rent 23,200) |
| Pet | 30 | 174,000 |
| Colours (gold colour 40 days) | 4 | 23,200 (232,000) |
| Titles: Wanderer, Hearthkeeper, Lorekeeper, The Bold, Slayer, Dragonbane, Wyrmlord | 8, 10, 14, 30, 90, 240, 600 | 46,500 up to 3,484,000 |
| Furniture: chair, lantern, table, rug, bed, banner, bookshelf, fireplace, chandelier, statue | 0.5 up to 30 | 2,900 up to 174,000 |

- **Houses.** At the Estate Office (south of the square) `house buy`. Rent comes out of your purse while you are here, and else, or when the purse is too light, out of your account at the bank, also when you are away. `home` goes there from the town rooms; the south door leads back. Up to 8 things can be placed (`house place X`, `house unplace X`): furniture from the Boutique (east of the Estate Office) and trophies such as a wolf pelt. Selling furniture back to the shop pays half.
- **Eviction.** Only when there is no gold for the rent, in the purse or the bank, and it is more than 14 days overdue (`grace_days`) does the lease end; whoever is away with the gold in their purse pays when they are back. The placed things wait for 30 days in a claim box at the Estate Office; `house claim` hands them back for a small fee each, as far as your hands and bag allow. `house give up` ends a lease yourself.
- **Clans.** `clan create <name>`, `invite`, `join`, `leave`, `kick`, `leader <member>` (hands the clan over), `info`, `disband confirm`; `cc <text>` is the clan channel. Gold put in with `clan deposit <n>` goes to the treasury; the leader can take out a quarter of it a day (`clan withdraw`). The leader rents a hall with `clan hall buy` (20 things); rent also comes from the treasury. Members enter with `hall`; only the leader decorates. A hall overdue past the grace period is closed and its things go to the leader's claim box.
- **Vanity.** `vanity list/buy/set/off` at the Boutique, shown in `who` with the clan tag. Pets are a system of their own (`systems/pets`): `pet buy <cat|dog|fox|owl|rabbit> <name>` gives a companion that follows you and does small things.
- **Where it is kept.** Ownership of homes, clans, titles and pets is held by the daemons (`housing_d`, `clan_d`, `vanity_d`, `pet_d`) with `save_data`, never in player properties, so wizard code cannot hand them out. Only the game's own code can take gold from a player (`pay`).
- Furniture, trophies: any item inheriting `std/furniture` (price with `set_price_pm`, in thousandths of a play day), or with `query_trophy()` returning 1, can be placed.

## Trading, mail, gear, progress and moderation

- **Trade, auction, mail** (`trade_d`, `auction_d`, `mail_d`): safe two-sided trades, a Market Hall auction house (5% fee, 10% cut, a week), and mail that the game also uses for sales and evictions. All ownership is kept in daemon data.
- **Gear wear** (`std/weapon.c`, `std/armour.c`, `smith_d`, the Smithy room): wear in use, break at 0, repaired and enchanted (to +5, `enchant_most`; each level three times the last, `enchant_days`) at the Smithy. Prices are in play days.
- **Achievements, rankings, reputation** (`achievement_d`, `faction_d`): counters, free titles, `top`; standing with the villagers changes shop prices.
- **Ascension** (`legacy_d`): `ascend` at the top level restarts at level 1 for +4% health/mana and +2% damage per rank (max 10).
- **World events** (`world_event_d`, `etc/world_events.txt`): a raid boss and a festival (+50% experience) to start with; the administrator can start one with `worldevent <name>` and end them with `worldevent stop`.
- **Comfort** (`qol_d`, player.c): `map`, `scan`, `recall`, `brief`, `prompt`, `alias`, `afk`, `report`.
- **Moderation** (`mod_d`): `ban <name> [days] [why]`, `unban`, `bans`, `audit` (the administrators' action log), `report`.
- Tests: `test_market.py`, `test_world.py`.
- **Professions** (`profession_d`): gathering and crafting levels (1-5) from use. Gathering 3+ sometimes finds a second item; recipes need a crafting level. Potions, bags, gear, crafting fees and the quest reward are now priced in thousandths of a play day like everything else.
- **Guests and treasury**: `allow <player>` / `disallow` / `guests` in your house or clan hall, `visit <player|clan>` from town (two-hour invitations, guests can't change anything); `clan withdraw <gold>` lets the leader take up to a quarter of the treasury a day (logged in the admin log). The Mudlet package (1.1) now shows world chat in a corner window and a ready/fighting/down bar with a PvP mark.

## Administrator and helper tools

The administrator is the character named in `MUD_ADMIN`. Everything below is in `lib/daemon/admin_d.c` and `mod_d.c`, is refused to anyone else, and is written to the administrators' log (`audit`).

- **Moving:** `goto <player>` (the admin; a path still works for wizards), `summon <player>` calls a player to your room.
- **Looking:** `stat <player>` (online or not: level, class, gold, room, clan, home, standing, bans, mutes; the address for the admin only), `economy` (gold in purses, treasuries and the auction house, the richest players), `houses`, `clanadmin list`, `auctionadmin list`, `reports`, `errors` (the engine's latest problems and slow scripts; builders and wizards see those of their own code), `ipbans`.
- **Fixing:** `setgold <player> <gold>`, `giveitem <player> <path under /area/>`, `takeitem <player> <thing>`, `evicthouse <player|clan>`, `clanadmin disband <clan>` / `treasury <clan> <gold>` / `leader <clan> <member>`, `auctionadmin cancel <id>`, `mailpurge <player>`, `reports clear`, `saveall`.
- **People:** `disconnect <player> [why]`, `announce <text>`, `mute`/`unmute`/`mutes`, `ban`/`unban`/`bans`, `banip <online player> [days] [why]` / `unbanip <address>`, `promote` and `demote`, `helper add|remove|list`.
- **Helpers** (named with `helper add`) get only `stat`, `disconnect`, `announce`, `reports`, `mute`, `unmute` and `mutes`, and can never act on the administrator. They need not be wizards; builders and wizards have these tools as well.
- Address bans catch everyone behind the same address, so they are the last resort; in Kubernetes the game sees real addresses with `externalTrafficPolicy: Local`. The administrator is never locked out by one.
- `setgold`, `giveitem` and `takeitem` need the player online. `erase` takes a character or an account away for good. There is no `rename`: homes, clans, mail and auctions are kept by name.
- Tests: `test_admin.py` (it uses a second loopback address to play another player's computer).

## The wizard sandbox, and how daemons keep their data

**Wizard code** (anything under `/wizards/<name>/`) is held in by the engine, not by each function remembering a guard:

- It may change a game object only if the object is the wizard's own (by program, or because the wizard's code made it), is the wizard's own character, or is in one of the wizard's own rooms. Elsewhere it may only call functions that look (`query_*`, `is_*`, `id`, `short`, `long`). So a wizard's monster can fight players in the wizard's arena, but nothing a wizard writes can hurt, move, rob or change players in the game's own rooms.
- `move_object` follows the same rule for both the thing moved and where it goes. What a visitor carries stays with them: a wizard's code cannot take it, not in its own rooms either.
- A thing of the game's stays as it is, also in a wizard's own room or in someone's hands: a wizard's code can look at it, not change it. Rooms, map squares and houses are protected wherever their files are.
- What a player is given in a wizard's room (gathered, bought, dropped by a monster) counts as made by that wizard, so outside it is a toy.
- Falling in a wizard's room costs no gear, gold or experience. A wizard's monster outside its maker's rooms leaves nothing when it dies.
- A wizard's code gets a tenth of the game's time (`MUD_WIZARD_SHARE`, percent), all wizards together three tenths. Whoever takes more waits: first its timers and heartbeats, then its commands.
- A wizard's code holds at most 64 MB of memory (`MUD_WIZARD_MEMORY_MB`), all wizards together half of what the game may use. Past that only their code fails (its timers first; a command may go a little over, and the admin's commands are free of it); `memory` shows who holds what, and an `update` of the file that holds it, by the admin, lets it go.
- A wizard may keep 20 MB of files (`MUD_WIZARD_MB`), and on a player 50 props of 1000 letters each.
- A system that turns one thing into another asks `/daemon/event_d->maker_of(ob)` of what goes in: a wizard's toy may not come out as a real thing.
- It may not copy the game's services (daemons, `/obj/...`); it may copy world things in the folders of `content_dirs` and in `/room/`.
- `input_to` from wizard code works only on that wizard, so no false password prompts.
- `query_ip` and `recent_errors` are for the game's own code, and so is a player's save (`query_save()` gives nothing).
- Who a player is (name, words, looks) cannot be changed by a wizard's code anywhere, its own rooms included.
- When it calls one of the game's own functions with a wrong kind of value, the call fails there, and the error names the wizard's file and line. When its code was behind an error elsewhere, `errors` adds whose it was.
- That holds for the wizard's own character too. In a wizard's rooms its code may give effects, heal and arm players as it likes. Outside them (`meddled()` and `is_toy()` in `/std/living.c`) such effects end, a weapon or armour a wizard made counts as bare hands or bare skin, and its food and potions can't be used.
- On a player, a wizard's code can only keep props that begin with its own name, such as `mallory_found_key`. Where someone is in a quest, their settings and their bans are the game's. A plugin's daemon may write there for a wizard's code, so it has to look at `trusted()` itself: the quest daemon only starts and moves on wizards' own quests then.
- What a wizard made (a monster killed, a thing found, someone spoken to) counts for that wizard's own quests only, and not for achievements or standing (`/daemon/event_d->is_wizards(ob)`).
- Anything a wizard's code made is marked (`query_maker`), and the mark survives saves. The shop won't buy it, it can't be traded or auctioned, and killing a monster a wizard made pays nothing. The shop also never pays more than 30 play days for one thing.
- Daemon timers (`tick`, `hourly`, `sweep`), event listeners, world events and `die()` can't be triggered from outside.

**One command, one step.** Everything a command saves (the records of the systems and the players in it) is written together when the command is over, before its answer is shown (`src/driver/saves.rs`). A game that is killed knows all of it or nothing, so nothing is lost or doubled between two saves; what it was still writing to the players' files, it finishes at the next start. Redis gets its copies after that. Saves that do not work are tried again every second.

**Daemon data** lives in the record store (`store_sync(name, mapping)`, `store_load(name)`): one SQLite row per record in `data/db/store.sqlite`, mirrored to Redis hashes (`mud:store:<uid>/<name>`) when Redis keeps saves, newest copy winning. Only changed records are written, there is no size limit on a store (1 MB per record), and old `save_data` files are moved in on first start. After any command that moves gold or items between a player and a daemon (trade, auction, house, clan, vanity, smithy, ascend), the player is saved at once so a crash can't duplicate or lose things.

**Limits on players:** mail is 10 letters an hour and 3 a day to one player, muted players can't mail, and a player's letter never pushes another out of a full box (the game's own letters, such as eviction warnings, always arrive). Reports are 5 a day and one a minute per player. Logs move to `<name>.old` at 1 MB instead of stopping. Gold that can't arrive (over a billion at once) stays where it was instead of vanishing.

Places the game's code sends people to (the start room, raid rooms, the raid boss) are set in `game.txt`.

Arrays and mappings that pass between the game's code and a wizard's (as arguments or as an answer) are copies, so asking for a table never gives a
hold on it. Text that a wizard's code sends to a player who is
somewhere else starts with `[wizard <name>]`, also when it goes through one of the game's services. A wizard's code can read the files of other wizards
only in `/wizards/<name>/public/`.

**Wrong passwords** (`guess_d`): after five for one account each further try has to wait: 5 seconds, 10, 20 and so on, up to an hour. An address that signed in
to the account before has a count of its own, so a stranger cannot keep the owner out. Twenty wrong ones from one address slow that address down
for every account. The numbers are `password_...` in `rules.txt`.

Tests: `test_sandbox.py`, `test_security.py`, and the store checks in `test_redis.py`.

## Clients, the web client, and everyday play

**What players type.** Capitals do not count, nor does a "the" or "a" before a name (`engine_articles` in `messages.txt`; a game in another language
writes its own). `goblin 2` or `2.goblin` is the second goblin. `all`, `all bread` (`word_all`) works with get, get from, put, drop, give, wear, remove,
store, retrieve and sell; it leaves what is worn and wielded alone. The small words between (`from`, `in`, `to`, `at`, `about`) are messages too, `word_from` and so on. A sign among a command's words in `commands.txt` needs no space after it: `'hello`.
A word that is nothing gets "Did you mean 'look'?" when it is one slip away from a command, direction, skill or social the player knows.
In code, `id()` and `present()` do all this by themselves: `present("goblin 2", room)`; the second argument may also be a list of things. `simplify(text)`
gives a name as it is compared, and `is_meant(arg)` asks a thing whether it is the one, for a command of its own.

**MUD clients** (`src/telnet.rs`): the game asks for the window size (NAWS) and terminal type (TTYPE, read three times for the MTTS flags: colour depth, UTF-8, screen reader), and offers GMCP, compressed output (MCCP2), end-of-prompt marks (EOR) and server status for MUD lists (MSSP: set `MUD_NAME`, `MUD_HOSTNAME`, `MUD_PORT`, `MUD_TLS_PORT`, `MUD_WEBSITE`, `MUD_CONTACT`, `MUD_WEB_CLIENT`). The mudlib reads what a client said with `query_client(player)`; `client` shows it to the player. A client that reports a screen reader turns on screen reader mode (no colour or drawings, the map in words).

**Web client** (`web/client.html`, served by the engine): `/play` on `MUD_WEB_BIND`, talking to `/play/ws`. It renders ANSI (16, 256 and true colour), keeps command history, hides passwords, walks with the arrow keys (up, down, right, left = north, south, east, west; PageUp/PageDown = up/down; only with an empty input box, and Ctrl+Up/Down for history; switchable), shows health, mana, the target and status from GMCP, the exits as buttons and the channels beside the game, works on a phone, and has a screen reader setting and text size. Browsers count against the same per-address limits as telnet; behind the ingress, `MUD_WEB_TRUST_PROXY=1` takes the player's address from `X-Forwarded-For`. Only the page of the game's own site may connect (a browser says where a page came from; compared with `Host`, and with `X-Forwarded-Host` behind a trusted proxy) or show the page in a frame. Name other sites in `MUD_WEB_ALLOW`, such as `https://my-mud.example https://www.my-mud.example`. Programs that are no browser are not affected. 

**Fighting:** damage types (physical, fire, cold, lightning, poison, shadow, holy) with resistances and weaknesses on monsters and armour; `consider` shows them. `rest` and `sleep` (two, three or, at the inn or home, four times the recovery; a sleeper is caught off guard), `stand`/`wake`, `wimpy <percent>`, and the Healer's `smite`. A fall spills a tenth of the purse, at most a play day, where anyone can pick it up.

**People:** about 50 socials (`socials`, alone or at someone) and `emote`, through the engine's new `unknown_command` hook rather than one command each. Channels `chat`, `newbie`, `market` and `ooc`, each with history and on/off, staff marked. `ignore` (tells, channels, socials, mail; kept for offline players), `reply`, `finger`/`last`/`seen`.

**The bank** (north of the Market Hall, `bank_d`): `balance`, `deposit`, `withdraw`, `transfer <gold> to <player>`, one record per account, every change in `bank.log`.

**Building online:** `medit` and `oedit` make monsters and items from a description kept in the record store, write the LPC file again on every change (text cleaned, so nothing typed becomes code) and reload it. Wizards' files go to `/wizards/<name>/mob|item`, the administrator's to `/area/built` (kept on the data volume). Rooms can describe scenery with `add_detail()`.

**Help** (`help_d`): an index by category, `help <command>`, `help <class>` and `help <skill>` built from the skill table, `help search <word>`, and `commands`.

**New players** start in a six-room tutorial (`/area/tutorial`): looking, gear, a class and a training dummy, resting and potions, talking, and a gate to the village with 20 gold and a welcome on the newbie channel. `skip` leaves at once. Characters from before it are not sent there; without a `tutorial_room` in `game.txt` there is none.

Tests: `test_protocols.py`, `test_web.py`, `test_basics.py`, `test_combat.py`, `test_olc.py`.

**Arrow keys:** in the web client the arrows walk (see above). Over telnet, a client that sends arrow keys as plain escape sequences (`ESC [ A/B/C/D` or `ESC O A/B/C/D`) on a line of their own gets the same: the driver turns them into north, south, east and west (`telnet::arrows`, unit-tested).

**Roads are kept clear:** no wild animals or monsters are placed on road, bridge or ford squares (their wild percent in `ground.txt` is 0).
