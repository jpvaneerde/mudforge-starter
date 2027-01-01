# Rooms, things, monsters and quests

How to write a place of your own, from an empty folder to a finished quest, and then every function that these files can use.
Everything here can also be made while you play, without files: `redit`, `medit`, `oedit` and `qedit` (see `help builders`).

## An example from start to finish: the old mill

A yard with a miller who wants to be rid of the moths in his loft. The loft is locked and he has the key. Make a folder `lib/area/mill` with
the folders `room`, `item`, `mob` and `quest` in it, and put these eight files there. A file is loaded when something first needs it.

**The yard.** A room says what it looks like and where one can go. A path like `/area/mill/room/loft` is the file without `lib` in front and
`.c` behind.

```c
// lib/area/mill/room/yard.c
inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_short("Mill Yard");
    set_long("The wheel turns slowly in the race, and white dust lies on everything. A narrow stair leads up to a door under the roof.");
    add_detail("wheel", "Moss hangs from every board, but it still turns.");
    add_detail("stair|door", "The miller keeps the loft locked these days.");
    add_exit("up", "/area/mill/room/loft");
    add_door("up", "locked", "mill key");
    add_spawn("/area/mill/mob/miller", 1);
    add_ambient(60, "Something heavy rumbles inside the mill.");
}
```

**The loft.** Its door is the other side of the same one. `add_spawn` keeps three moths here: a minute after the last fight new ones come.

```c
// lib/area/mill/room/loft.c
inherit "std/room";

void create() {
    set_short("Mill Loft");
    set_long("Sacks are piled up to the rafters. Many have been eaten through, and the flour has run out over the boards.");
    add_exit("down", "/area/mill/room/yard");
    add_door("down", "locked", "mill key");
    add_spawn("/area/mill/mob/moth", 3);
    add_item("/area/mill/item/flail");
}
```

**Three things.** What they are worth is a share of a day of play (`days_pm(5)`: five thousandths), so the prices follow your settings.

```c
// lib/area/mill/item/mill_key.c
inherit "std/key";

void create() {
    set_short("a mill key");
    set_long("Iron, and as long as a hand.");
    set_key_id("mill key");
}
```

```c
// lib/area/mill/item/flail.c
inherit "std/weapon";

void create() {
    ::create();
    set_short("a threshing flail");
    set_long("Two staves and a strap. It was not made for fighting, but it will do.");
    set_ids(({ "flail", "threshing flail" }));
    set_damage(5);
    value = "/obj/rules"->days_pm(5);
}
```

```c
// lib/area/mill/item/millers_cap.c
inherit "std/armour";

void create() {
    ::create();
    set_short("a miller's cap");
    set_ids(({ "cap", "miller's cap" }));
    slot = "head";
    points = 1;
    set_resist("fire", 5);
    value = "/obj/rules"->days_pm(4);
}
```

**A monster.** `setup` gives it a title, the word players use for it (which is also what quests count) and a level; health, blows and pay follow
from the level. The functions after it change that.

```c
// lib/area/mill/mob/moth.c
inherit "std/foe";

void create() {
    ::create();
    setup("a pale moth", "moth", 1);
    set_long("As big as a cat, and grey with flour.");
    set_mod("hp", 70);
    set_mod("damage", 60);
    loot = ([ "/area/mill/item/millers_cap": 5 ]);
}
```

**Someone to talk to.** He is a monster too, one who answers. `set_quest` makes him offer the quest when he is asked about work.

```c
// lib/area/mill/mob/miller.c
inherit "std/foe";

void create() {
    ::create();
    setup("the old miller", "miller", 8);
    set_long("Broad, stooped and white from head to foot.");
    set_quest("mill_moths");
    add_topic("mill|flour", "My grandfather built it. Ask me about work, if you have strong arms.");
    add_topic("moths|loft|key", "@lend_key");
    set_topic_default("He scratches his head, and a little cloud comes off.");
}

// "@lend_key" above calls this, with whoever asks
string lend_key(object who) {
    if ("/daemon/system_d"->first("query_state", ({ who, "mill_moths" })) != "active")
        return "They eat my sacks. Ask me about work first, then we shall talk about the key.";
    if (present("mill key", who))
        return "You have the key. Up the stair with you!";
    who->receive(clone_object("/area/mill/item/mill_key"));
    return "Here is the key to the loft. Mind the dust.";
}
```

**The quest.** Its steps are done one after the other. Any file in a folder `quest` of an area is found when the game starts.

```c
// lib/area/mill/quest/moths.c
inherit "systems/quests/quest";

void create() {
    set_id("mill_moths");
    set_title("Moths in the mill");
    set_intro("The miller says: \"Three of them, as big as cats! Ask me about the key when you go up.\"");
    add_step(([ "text": "Drive three moths out of the loft.", "type": "kill", "target": "moth", "need": 3 ]));
    add_step(([ "text": "Tell the miller.", "type": "talk", "target": "miller" ]));
    set_reward(40, 25);
    set_items(({ "/area/mill/item/millers_cap" }));
}
```

**The way there.** In a room that people know, add `add_exit("mill", "/area/mill/room/yard");` and in the yard one that leads back. On the
overland map it is a row in `entries.txt` instead, or a place you draw in the map editor.

**Try it.** `python3 tools/check_rooms.py` looks at every exit and every path. In the game the administrator types `goto /area/mill/room/yard`; that
says what is wrong when a file does not work. After a change to a file: `update /area/mill/mob/moth`. Quests are found at the start of the game, so
for a new one start it again, or type `update /systems/quests/quest_d`. As a player:

    ask miller about work
    ask miller about key
    unlock up
    open up
    up
    kill moth
    down
    drop key
    ask miller about mill

## Everything a file can use

Call these in `create()`. The fields (`loot = ...`) are set there too. Begin with `::create();`, which does what the file you inherit does in its own `create()`
(a monster needs it; in the others it does no harm).

### Every thing, room and monster (`std/object`)

| | |
|---|---|
| `set_short(text)` `set_long(text)` | the name in a list ("a tin cup"), and what `look` shows |
| `set_ids(({ words }))` | what players may call it; "the" and "a" do not count |
| `value = n` | what a shop asks; 0: it cannot be traded. `"/obj/rules"->days_pm(n)` is n thousandths of what a day of play earns |
| `set_prop(name, value)` | anything you want to remember on it; saved with a player's things |
| `set_unique()` | one in the world: it cannot be stored, and never leaves the game with a player |

### Rooms (`std/room`)

| | |
|---|---|
| `add_exit(way, path)` | a way out: a word of `directions.txt` (they have short words and opposites), or a name of its own, like "mill" (players type `mill` or `go mill`, with any capitals; when a command has that name too, only `go`). In the game: `dig mill / village = Mill Yard` |
| `add_detail(word, text)` | something to look at that is no thing; several words with `\|` between |
| `add_spawn(path, number)` | so many of this monster live here; new ones come |
| `set_respawn(seconds)` | so long after one died (60) |
| `add_item(path)` | a thing that lies here when the room loads |
| `add_unique(path)` | the same for the only one there is |
| `add_door(way, state, key)` | `"open"`, `"closed"` or `"locked"`; the key is the `set_key_id` of the thing that opens it. Write it in both rooms |
| `set_door(way, state)` | later, from your own code: both sides move |
| `hide_exit(way, "panel\|wall")` | a secret way: each player finds it by looking at one of these words. Without words your code shows it: `reveal_exit(who, way)`; `show_exit(way)` ends the secret |
| `remove_exit(way)` `remove_door(way)` `remove_gate(way)` `remove_detail(words)` | a boat that leaves, a bridge that falls |
| `add_gate(way, faction, points, text)` | only for those with so much standing with the faction; the text is for the others |
| `add_ambient(seconds, text)` | now and then, about that often, everyone here sees the text |
| `set_prop("dark", 1)` | nobody sees or reads anything without a light |
| `set_prop("no_combat", 1)` `set_prop("no_magic", 1)` | no fights, no magic |
| `set_prop("outdoors", 1)` | the weather and the time of day are told here |
| `set_prop("town", 1)` | `home` and `hall` work here |
| `set_prop("inn", 1)` | lockers, and sleep heals faster |
| `set_prop("gather", ([ "herb": ({ path }) ]))` | what `gather` finds |
| `set_prop("crafting", ({ "alchemy" }))` | the workbenches |

A shop inherits `std/shop` and has `add_stock(path)` for each thing it sells. More props for services: `auction`, `boutique`, `pets`, `enchanting`; see the rooms in `lib/area`.

### Things

| | |
|---|---|
| `std/weapon` | `set_damage(n)` (for a game of 25 levels; it scales), `set_hands(2)`, `set_damage_type("fire")` |
| `std/armour` | `slot = "head"` (the places are in `body.txt`), `points = n`, `set_resist(type, percent)` |
| `std/container` | `set_capacity(n)`: how many things fit (0: any number). With `is_fixed()` returning 1 nobody can take it along. `set_lid("closed")` or `set_lid("locked", "brass key")`: players open and unlock it like a door, and while it is shut nobody sees what is in it |
| `std/food` | `set_food(health, health a round, seconds)` |
| `std/potion` | `set_potion(health, mana)`, `set_restore(pool, n)` for another pool, `set_effect("strength")` for anything else (also for food) |
| `std/torch` | `set_fuel(seconds)`; it burns while it is lit, and what is burnt stays burnt |
| `std/key` | `set_key_id("mill key")` |
| `std/furniture` | `set_price_pm(n)`: for houses |

**Things to use.** Any thing can do something when it is used: a scroll, a sword, a lever on the wall. It is carried, or fixed in the room.

| | |
|---|---|
| `set_use("read", "fire_scroll")` | `read scroll at rat` does what the row `fire_scroll` of `etc/item_effects.txt` says. More words: `"wave,point"` |
| `set_use("pull", "@pulled")` | calls `string pulled(object who, object target, string words)` in the thing: the text to show, or 0 when nothing came of it |
| `set_charges(3)` `set_charges(3, 1)` | gone after three times; or it stays, empty, until `recharge()` |
| `set_use_wait(60)` | seconds before the same player can use one again |

`item_effects.txt` is written with the same steps as `skill_effects.txt`, without a class, a level or a cost, so most scrolls, wands and strong drinks need no code:
`rage|self|give bless 30 5; msgself You see red.` In the game `oedit new horn usable` makes one, with the fields `word`, `effect`, `charges` and `wait`.

```c
// a horn to blow
inherit "std/object";

void create() {
    set_short("a brass horn");
    set_ids(({ "horn" }));
    set_use("blow", "strength");
    set_charges(5, 1);
}
```

A command of its own: `void init() { add_action("ring_it", "ring"); }` and `int ring_it(string arg) { ...; return 1; }`; return 0 when it was not meant for this thing.

### Monsters and people (`std/foe`)

| | |
|---|---|
| `setup(title, word, level)` | first; the word is what players type and what quests count |
| `set_mod(what, value)` | after it: `"hp"`, `"damage"`, `"xp"`, `"gold"` in percent, `"level"` added. A text is a formula: `set_mod("hp", "100 + players * 40")` |
| `set_aggressive(1)` | attacks whoever comes in |
| `set_aggro(mode)` | whom it hits: `"threat"`, `"first"`, `"weakest"`, `"random"`, `"off"` |
| `flee_below = n` | runs when it has this much health left |
| `pack = "wolves"` | monsters of one pack help each other |
| `set_tactics("pack")` `set_kin("goblins")` | how it thinks in a fight (`pack`, `coward`, `gang`, `caster`, `healer`, `protector`, `grudge`, `cunning`), and who is of its kind: "Monsters that think" in [reference.md](reference.md) |
| `wander_every = 60; roam = ({ rooms })` | walks about |
| `loot = ([ path: percent ])` `gear_drop = 30` | what it leaves; and the chance for what it wears and wields |
| `train(class)` `arm(path)` `dress(path)` | it fights like that class, with this weapon, in this armour |
| `set_resist(type, percent)` `set_damage_type(type)` | what hurts it less (below 0: more), and what its own blows do |
| `set_state(state)` `set_route(({ rooms }))` `add_transition(from, to, when, n)` | sleeping, guarding, patrolling: see "Monster states" in [reference.md](reference.md) |
| `add_topic(words, answer)` `set_topic_default(answer)` | for `ask`; `"@name"` calls your function `string name(object who)` |
| `set_quest(id)` | offers this quest when asked about work |
| `add_talk(point, text)` `add_choice(point, words, next, needs, does)` `load_talk(file)` | a conversation with choices, for `talk`: see "Conversations" in [making-your-game.md](making-your-game.md) |

### Quests (`systems/quests/quest`)

| | |
|---|---|
| `set_id(id)` `set_title(text)` `set_intro(text)` | its name in saves (see `renamed.txt` before you change it), in the log, and what is said at the start |
| `add_step(([ "text": ..., "type": ..., "target": ..., "need": n ]))` | the types are in `lib/systems/quests/steps.txt`: kill, visit, get, deliver, talk, buy, wear, gather, craft... |
| `set_reward(experience, money)` `set_items(({ paths }))` | at the end; at most `quest_xp_most` and `quest_gold_most` |
| `set_after(id)` `set_requires(faction, points)` | only after another quest, or with some standing |
| `set_repeat(hours)` | may be done again |

### What your code may ask of a player, and do

| | |
|---|---|
| `query_name()` `query_level()` `query_race()` `query_profession()` | who it is |
| `query_hp()` `query_max_hp()` `query_gold()` `query_prop(name)` | how it stands |
| `receive(thing)` | into the hands, the bag, or on the floor when both are full |
| `receive_gold(n)` `pay(n)` | gives; takes, and is 0 when there is not enough |
| `set_prop(name, value)` | kept in the player's save |
| `write(text)` `say(text)` `tell_object(who, text)` `tell_room(room, text, but)` | to whoever acts, to the others here, to one, to a room |

What happens in the game can be heard and changed too (`on_enter`, `on_say`, `on_open`, `on_death`, `may_move`, `may_recall`, `adjust_damage`...): the list is at the head of `lib/daemon/event_d.c`.
A room, a monster or a thing hears what is said and done beside it. A door that opens on a password:

```c
void on_say(object who, string text) {
    if (lower_case(text) == "friend" && query_door("east") == "locked") {
        set_door("east", "open");
        tell_room(this_object(), "The stone door swings open.\n");
    }
}
```

The game itself uses `set_rent`, `set_belongs`, `set_home`, `set_placed`, `set_door_quietly` and `set_camp`; your files need not.

## Names that players already have

A character's save holds the paths of its things and the names of its class, race, skills and quests. When you change one of these, write a row
in `lib/game/etc/renamed.txt`, and the saves follow at the next sign-in or start:

    file|/area/mill/item/flail|/area/mill/item/old_flail
    file|/area/mill/|/area/watermill/
    class|mage|conjurer
    quest|mill_moths|moths

The head of `lib/etc/renamed.txt` lists the kinds. What is taken out without a row stays in the save untouched. Its owner is told at the next sign-in,
the administrator finds it under `errors`, and it comes back when the file does. Who loses a class or a race that way may choose again (`class`, `race`), or the
administrator chooses (`setclass`, `setrace`).
