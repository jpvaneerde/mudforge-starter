# MudForge wizard guide

## What a wizard is, and may do

A wizard makes places, creatures, things and quests for the game, in a workshop of their own. There are two ranks that build:

|  | Builder | Wizard |
| --- | --- | --- |
| Make rooms, monsters, things and quests with the online editors | yes | yes |
| Look at your own files | yes | yes |
| Write files, and code in LPC | no | yes |
| Look someone up, mute, disconnect, announce | yes | yes |

The administrator gives a rank with `promote`, and it works at once.

### Your workshop is a sandbox

Everything you make lives in `/wizards/<you>/`. In your own rooms your code may do nearly anything: fight, heal, move people, open doors. Outside them it may only look. The engine guards this, so you cannot break the game by mistake.

|  | In your own rooms | Elsewhere |
| --- | --- | --- |
| Your weapons and armour | work | count as bare hands and bare skin |
| Your food and potions | work | “It is only a toy” |
| Your monsters | fight, and drop things | leave nothing when they die |
| Your code changing players or rooms | allowed | refused |
| Your code looking at things | allowed | allowed |
| Falling in a fight | costs nothing | as the game says |

Anywhere at all:

- What you made cannot be sold, traded or auctioned, and kills of your monsters pay nothing.
- Your quests pay nothing, and are given and done in your own rooms.
- Your code cannot change who a player is, read their save, ask for a password, or take what they carry.

When the administrator takes your work into the game, all of this falls away. It is then as real as everything else.

### Your share

| What | Limit |
| --- | --- |
| Files | 20 MB |
| Memory for your code | 64 MB |
| Time | A tenth of the game’s; if you use more, your code waits |
| Objects | 2,000 |
| What you keep on one player | 50 values, 1,000 letters each |

These are the usual numbers; the administrator can change the first three.

## Your workshop: first steps

`goto home` takes you to your first room, and makes it if it is not there. From there you build outward.

### Your folder

| Folder | What goes in it |
| --- | --- |
| `rooms/` | Rooms; `rooms/home.c` is your workshop |
| `mob/` | Monsters and people |
| `item/` | Things |
| `quest/` | Quests, made with `qedit` |
| `public/` | Files that other wizards may read |

### Files

| Command | What it does |
| --- | --- |
| `ls`, `ls item` | Lists a folder |
| `cat item/horn.c` | Shows a file |
| `ed item/horn.c` | Edits it, or starts a new one |
| `mkdir item` | Makes a folder |
| `rm item/horn.c` | Deletes a file |
| `update item/horn` | Loads it again after a change, and says what is wrong |
| `clone item/horn` | Puts one in the room you are in |
| `goto /wizards/<you>/rooms/tower` | Goes to a room; write the whole path |

A name without `/` in front starts in your own folder. Files need their `.c` in `ls`, `cat`, `ed` and `rm`. `update`, `clone`, `goto` and paths inside code go without it.

### Your first thing

1. Type `mkdir item`, then `ed item/horn.c`.
2. Type `a` to add lines, then the file:

   ```c
   inherit "std/object";
   
   void create() {
       set_short("a brass horn");
       set_long("Dented, but it still blows.");
       set_ids(({ "horn", "brass horn" }));
   }
   ```
3. Type a single `.` on a line of its own to stop adding.
4. Type `w` to save, and `q` to leave.
5. Type `update item/horn`. It answers `Updated`, or names the line with the mistake.
6. Type `clone item/horn`, then `look horn` and `get horn`.

You can paste a whole file after `a`.

### The editor `ed`

| Type | What it does |
| --- | --- |
| `p` | Shows the file with line numbers |
| `a` | Adds lines at the end |
| `i 5` | Adds lines before line 5 |
| `c 5` | Replaces line 5 |
| `d 5` | Deletes line 5 |
| `w` | Saves |
| `q`, `Q` | Leaves; `Q` without saving |
| `h` | Shows this list |

If you may reach the server’s files yourself, any editor on your computer works too. `update` is needed in both cases.

## How the driver runs your code

The driver is the part of the engine that reads your files and calls the functions in them. Each file is a small program, and it is loaded when something first needs it.

### From file to thing

1. Something needs `/wizards/anna/item/horn`: a player walks into a room that has it, or you type `clone`.
2. The driver reads the file, and the file it inherits, and turns them into a program. A spelling mistake stops here, and `update` shows the line.
3. It makes one object of the file, the original, and calls its `create()`. That is where you say what it looks like.
4. For a thing or a monster it makes a copy, and calls `create()` in the copy. Copies are called `/wizards/anna/item/horn#75`.

A room has no copies: it is the original itself. So there is one of each room, and as many horns as you like.

### When your functions are called

| Function | Called when |
| --- | --- |
| `create()` | The object is made |
| `init()` | A player and this object come together: they walk into the room, or get the thing |
| `on_<event>()` | Something happens nearby; see the chapter on events |
| A function you named | The game needs it: `"@ring_it"` in `set_use`, `"@give_key"` in `add_topic` |
| A function in `call_out` | The time you gave is over |
| `heart_beat()` | Every round, after `set_heart_beat(1)`; monsters have this already |

### Who is who

| In your code | Means |
| --- | --- |
| `this_object()` | The object this code is in |
| `this_player()` | The player whose command is running; 0 in a timer |
| `environment(ob)` | What `ob` is in: a room, a player, a chest |
| `all_inventory(ob)` | What is in `ob` |

### After a change

`update` loads the file again. A room is fresh at once, and players in it stay. Copies that exist keep the old program, so `clone` a new thing, or `update` the room that puts it there.

If you change a file that others inherit, update those too.

### What is remembered

| What | How long |
| --- | --- |
| Variables in a room | Until it is loaded again. A room nobody visits for 15 minutes is cleared away |
| Variables in a thing a player carries | Saved with the player; not those marked `nosave` |
| Things lying on the floor | Ten minutes, and not over a restart |
| `save_data("name", value)` | For good; `load_data("name")` gives it back |

`save_data` belongs to you, not to one file: two rooms that use the same name share the value.

### Limits

One command or timer may do 1,000,000 steps of work and take one second. A loop that never ends is stopped, and `errors` says where. Spread long work over time with `call_out`.

## LPC in short

LPC looks like C, without the hard parts. You can write good rooms with ten lines of it.

### A file

```c
inherit "std/object";          // start from what a thing can do already

int rung;                      // a variable of this object

void create() {                // called when it is made
    set_short("a small bell");
    set_ids(({ "bell" }));
}

int times() { return rung; }   // others may ask: bell->times()
```

### Kinds of values

| Kind | Example | Good to know |
| --- | --- | --- |
| `int` | `42` | 0 also means “nothing” and “no” |
| `float` | `2.5` | `to_int()` cuts it off |
| `string` | `"a bell"` | Glue with `+`; `\n` ends a line |
| `object` | `this_player()` | 0 when it is gone |
| array: `int *`, `string *` | `({ 1, 2, 3 })` | `list[0]` is the first, `sizeof(list)` how many |
| `mapping` | `([ "oak": 3, "elm": 1 ])` | `trees["oak"]` is 3; `keys(trees)` lists the names |
| `mixed` | anything |  |

### Choices and loops

```c
if (level > 5 && !tired)
    write("You feel strong.\n");
else
    write("You feel weak.\n");

foreach (object ob in all_inventory(environment()))
    if (ob->is_player())
        tell_object(ob, "The bell looks at you.\n");

for (int i = 0; i < 3; i++)
    write("Bong! ");
```

### Calling another object

```c
string who = this_player()->query_name();
int hour = "/daemon/time_d"->query_hour();
```

If the other object has no such function, you get 0, not an error.

### The functions you will use most

| Function | What it does |
| --- | --- |
| `write(text)` | Tells the player whose command this is |
| `say(text)` | Tells the others in the room |
| `tell_object(who, text)` | Tells one |
| `tell_room(room, text)` | Tells everyone there |
| `random(n)` | A number from 0 to n - 1 |
| `present("bell", where)` | The thing of that name there, or 0 |
| `clone_object(path)` | Makes a copy |
| `move_object(ob, where)` | Puts it somewhere |
| `destruct(ob)` | Takes it out of the game |
| `call_out("function", seconds)` | Calls that function later |
| `capitalize(text)`, `lower_case(text)` | Letters |
| `explode(text, ", ")`, `implode(list, ", ")` | Text to list, and back |
| `catch(...)` | 0 when it went well, else the error |

### Mistakes everybody makes

- A missing `;`. The error names the line after it: look one line up.
- Text without `\n` at the end: the next text sticks to it.
- `=` where you mean `==`.
- A function used above the place where it stands. Move it up, or put a line like `int times();` at the top.
- Changing a list that came from somewhere else: `b = a` is the same list, `b = a + ({ })` is a copy.
- Forgetting `::create();` in a monster, a weapon or armour.

`docs/functions.md` in the repository lists the whole language and every function.

## Rooms

A room says what it looks like, where one can go, and who and what is in it. The next chapters use a bell tower as their example; write your own name where it says `anna`.

### The bell tower

`rooms/tower.c` has a door that no key opens:

```c
inherit "std/room";

void create() {
    set_short("The Bell Tower");
    set_long("Wind whistles through the arrow slits. Stone steps wind up into the dark, and an iron door leads west.");
    add_detail("steps|stone steps", "Hollow in the middle, from hundreds of years of feet.");
    add_detail("door|iron door", "No handle, no keyhole. A single word is scratched in it: LISTEN.");
    add_exit("down", "/wizards/anna/rooms/home");
    add_exit("up", "/wizards/anna/rooms/loft");
    add_exit("west", "/wizards/anna/rooms/vault");
    add_door("west", "locked", "no key fits");
    add_spawn("/wizards/anna/mob/ringer", 1);
    add_ambient(60, "The tower creaks.");
}
```

`rooms/loft.c` has a secret way. Players see `gap` once they have looked at the plank:

```c
inherit "std/room";

void create() {
    set_short("The Bell Loft");
    set_long("One great bell hangs under the roof. The floor is white with droppings, and a plank by the wall sits loose.");
    add_detail("droppings", "Jackdaws, by the look of it. Many jackdaws.");
    add_detail("plank", "It turns on one nail. Behind it is a gap you could squeeze through.");
    add_exit("down", "/wizards/anna/rooms/tower");
    add_exit("gap", "/wizards/anna/rooms/ledge");
    hide_exit("gap", "plank");
    add_item("/wizards/anna/item/bell");
    add_spawn("/wizards/anna/mob/jackdaw", 2);
}
```

`rooms/ledge.c` holds the word for the door:

```c
inherit "std/room";

void create() {
    set_short("A Narrow Ledge");
    set_long("The whole valley lies below. Someone has carved a word into the parapet.");
    set_prop("outdoors", 1);
    add_detail("word|parapet", "MIDNIGHT, in small neat letters.");
    add_exit("gap", "/wizards/anna/rooms/loft");
    add_item("/wizards/anna/item/horn");
}
```

`rooms/vault.c` is dark, and is the other side of the door:

```c
inherit "std/room";

void create() {
    set_short("The Vault");
    set_long("Dust, and a long silence.");
    set_prop("dark", 1);
    add_exit("east", "/wizards/anna/rooms/tower");
    add_door("east", "locked", "no key fits");
}
```

Put `add_exit("tower", "/wizards/anna/rooms/tower");` in `rooms/home.c`, or go there with `goto`.

### What a room can have

| Function | What it does |
| --- | --- |
| `add_exit(way, path)` | A way out. The way may be a direction or a word of your own, like `gap` |
| `add_detail(words, text)` | Something to look at that is no thing; `\|` between the words |
| `add_door(way, state, key)` | `"open"`, `"closed"` or `"locked"`. Write it in both rooms |
| `hide_exit(way, words)` | Each player finds the way by looking at one of the words |
| `add_spawn(path, number)` | So many of this monster live here; new ones come after a minute |
| `set_respawn(seconds)` | Another time than that minute |
| `add_item(path)` | A thing that lies here when the room loads |
| `add_ambient(seconds, text)` | Now and then, everyone here reads this |
| `add_gate(way, faction, points, text)` | Only for who has standing with the faction |

| `set_prop(...)` | What it does |
| --- | --- |
| `"dark", 1` | Nobody sees without a light |
| `"outdoors", 1` | Weather and time of day are told here |
| `"no_combat", 1`, `"no_magic", 1` | No fights; no magic |
| `"inn", 1` | Lockers, and better sleep |
| `"gather", ([ "herb": ({ path }) ])` | What `gather` finds |
| `"crafting", ({ "alchemy" })` | A workbench |

### Changing a room while it runs

These work at any time, from the room’s own code:

| Function | What happens |
| --- | --- |
| `set_door("west", "open")` | Both sides of the door move |
| `reveal_exit(who, "gap")` | This player knows the way from now on |
| `show_exit("gap")` | Everybody does |
| `remove_exit`, `remove_door`, `remove_detail` | A boat leaves, a bridge falls |

A shop inherits `std/shop` and has `add_stock(path)` for each thing it sells.

## Monsters and people

A person is a monster that talks. Both inherit `std/foe` and begin with `setup`: a title, the word players type, and a level. Health, blows and pay follow from the level.

### A monster

`mob/jackdaw.c`:

```c
inherit "std/foe";

void create() {
    ::create();
    setup("a ragged jackdaw", "jackdaw", 1);
    set_long("Grey-eyed and bad-tempered.");
    set_aggressive(1);
    set_mod("hp", 60);
    flee_below = 5;
    pack = "jackdaws";
    loot = ([ "/wizards/anna/item/beak": 50 ]);
}
```

### Someone to talk to

`mob/ringer.c`. An answer that begins with `@` calls a function of yours:

```c
inherit "std/foe";

void create() {
    ::create();
    setup("the bell ringer", "ringer", 5);
    set_long("Old, and quite deaf in one ear.");
    add_topic("bell|loft", "I have not been up since the jackdaws came. It wants ringing.");
    add_topic("door|vault", "Never seen it open. My father knew the word. He went out on the ledge to think, he said.");
    add_topic("horn", "@about_horn");
    set_topic_default("Eh? Speak up!");
}

string about_horn(object who) {
    return present("horn", who) ? "Where did you find that? Keep it. Three blows, and then it needs a rest." : "My father's horn? Lost for years.";
}
```

### Handing something over

`mob/smuggler.c` has a conversation with choices (`talk smuggler`), and gives a key:

```c
inherit "std/foe";

void create() {
    ::create();
    setup("a thin smuggler", "smuggler", 3);
    set_long("He keeps his back to a pillar.");
    add_talk("start", "Looking for something?");
    add_choice("start", "What do you sell?", "goods", 0, 0);
    add_choice("start", "Nothing.", "end", 0, 0);
    add_talk("goods", "Keys. This one is free, for a friendly face.");
    add_choice("goods", "How do I get it?", "ask", 0, 0);
    add_choice("goods", "No, thanks.", "end", 0, 0);
    add_talk("ask", "Ask me about the key, quietly.");
    add_topic("key|keys", "@give_key");
}

string give_key(object who) {
    if (present("brass key", who))
        return "One is enough.";
    who->receive(clone_object("/wizards/anna/item/brass_key"));
    return "Something cold slides into your hand.";
}
```

The last two parts of `add_choice` say what a choice needs and does, such as `"level 5"` and `"give /area/mill/item/key"`. What it does only happens once your work is part of the game. In your workshop, use a topic with a function, as here.

### Day and night

`mob/guard.c` stands guard by day and sleeps at night:

```c
inherit "std/foe";

void create() {
    ::create();
    setup("a gate guard", "guard", 6);
    set_long("Bored, but awake. In the daytime, at least.");
    set_state("guard");
    add_transition("guard", "sleep", "night", 0);
    add_transition("sleep", "guard", "dawn", 0);
    add_topic("gate|wall", "The wall went first. Nobody told me to leave.");
}
```

### Everything you can set

| Setting | What it does |
| --- | --- |
| `set_mod(what, value)` | `"hp"`, `"damage"`, `"xp"`, `"gold"` in percent; `"level"` is added. A text is a formula: `"60 + players * 40"` |
| `set_aggressive(1)` | Attacks whoever comes in |
| `set_aggro(way)` | Whom it hits: `"threat"`, `"first"`, `"weakest"`, `"random"`, `"off"` |
| `flee_below = 5` | Runs when it has this much health left |
| `pack = "wolves"` | Those of one pack help each other |
| `set_tactics("pack")` | How it thinks in a fight: see below |
| `set_kin("goblins")` | Who counts as its kind, for calling and fetching help |
| `wander_every = 60; roam = ({ rooms })` | Walks about between these rooms |
| `set_state("patrol"); set_route(({ rooms }))` | Walks a round |
| `loot = ([ path: percent ])` | What it leaves |
| `arm(path)`, `dress(path)`, `gear_drop = 30` | A weapon, armour, and the chance that it leaves them |
| `train("mage")` | Fights like that class |
| `set_resist("fire", 50)` | Half of that damage; below 0 it hurts more |
| `set_damage_type("cold")` | What its own blows are |
| `set_quest(id)` | Offers the quest when asked about work |

States are `idle`, `sleep`, `guard`, `patrol`, `flee`, `follow`, `hunt` and `beg`. `add_transition(from, to, when, number)` moves between them; `when` is `hurt`, `rested`, `enemy`, `calm`, `player_near`, `alone`, a part of the day, or a function of yours named `cond_<name>`.

Wandering and patrolling begin when a room puts the monster out. So use `add_spawn` in the room’s file, or `addmob`; one you made with `clone` stays where it is. Your monsters walk only through your own rooms.

### How it fights

`set_tactics` gives a monster a style, or several with a comma between: `"caster,grudge"`.

| Style | What it does |
| --- | --- |
| `pack` | Surrounds you, goes for the weakest, comes after you |
| `coward` | Runs for help, and flees when it loses |
| `gang` | Calls one more of its kind |
| `caster` | Steps back out of reach of blades |
| `healer` | Heals its kind |
| `protector` | Takes blows for another |
| `grudge` | Knows who hurt it, and comes after them |
| `cunning` | Goes for the caster of a party |

A row of your own is `add_tactic(when, move, score, seconds)`. When is `"fight"`, `"sight"` (someone came in) or `"gone"` (its foe left). The score is a formula, and a move is made when it is worth more than 50:

```c
    add_tactic("fight", "flee", "if(hp < 30, 80, 0)", 20);
```

The move can be one of yours: for `"stomp"`, write `int move_stomp(object foe, string rest)` and return 1 when that was its round. All moves and numbers are in the first lines of `/etc/tactics.txt` and in `/etc/behaviours.txt`. In your workshop it walks only through your own rooms.

`tactics <monster>` shows what each move is worth at this moment, and `tactics <monster> coward` tries another style until it dies.

### Before you let it loose

Try one before players do: `consider <monster>` shows how hard it is, `threat <monster>` whom it is after, and `aggro <monster> off` makes it harmless while you look around.

## Things, and things to use

Pick the file that fits, inherit it, and say what is special. Every thing has a name (`set_short`), a description (`set_long`) and the words players may use for it (`set_ids`).

| Inherit | For | What to set |
| --- | --- | --- |
| `std/object` | Anything |  |
| `std/weapon` | Weapons | `set_damage(5)`, `set_hands(2)`, `set_damage_type("fire")` |
| `std/armour` | Armour | `slot = "head"`, `points = 2`, `set_resist("cold", 10)` |
| `std/container` | Bags and chests | `set_capacity(5)`, `set_lid("locked", "brass key")` |
| `std/food` | Food and drink | `set_food(10, 2, 30)`: health now, health each round, for how many seconds |
| `std/potion` | Potions | `set_potion(20, 0)`: health and mana |
| `std/torch` | Lights | `set_fuel(600)` seconds |
| `std/key` | Keys | `set_key_id("brass key")` |

Damage is written for a game of 25 levels, and follows if yours has another number. `value = "/obj/rules"->days_pm(5);` sets a price that follows the game’s pace: five thousandths of what a day of play earns.

### A weapon

`item/beak.c`, what the jackdaws leave. Weapons, armour, food and monsters begin with `::create();`:

```c
inherit "std/weapon";

void create() {
    ::create();
    set_short("a jackdaw's beak on a stick");
    set_ids(({ "beak", "stick" }));
    set_damage(3);
}
```

### A chest with a lock

`item/chest.c`. Nobody can carry it off, because `is_fixed` says so:

```c
inherit "std/container";

void create() {
    set_short("an oak chest");
    set_long("Iron bands, and a small brass keyhole.");
    set_ids(({ "chest", "oak chest" }));
    set_capacity(5);
    set_lid("locked", "brass key");
    move_object(clone_object("/wizards/anna/item/cup"), this_object());
}

int is_fixed() { return 1; }
```

`item/brass_key.c` opens it, and so does any key with the same id:

```c
inherit "std/key";

void create() {
    set_short("a brass key");
    set_key_id("brass key");
}
```

`item/cup.c` is what lies in it:

```c
inherit "std/object";

void create() {
    set_short("a silver cup");
    set_ids(({ "cup", "silver cup" }));
}
```

### A thing that does something

`set_use` gives a thing its own words. `item/bell.c` can be rung and pulled, and counts:

```c
inherit "std/object";

int rung;

void create() {
    set_short("a great bronze bell");
    set_long("Taller than you are. A rope hangs from the clapper.");
    set_ids(({ "bell", "great bell", "rope" }));
    set_use("ring,pull", "@ring_it");
}

int is_fixed() { return 1; }

string ring_it(object who, object target, string words) {
    rung++;
    tell_room(environment(), capitalize(who->query_name()) + " rings the bell.\n", who);
    if (rung % 3 == 0)
        return "The third stroke goes right through you. Dust falls from the roof.";
    return "The bell booms. You feel it in your teeth.";
}
```

The text your function returns is what the player reads; 0 means that nothing happened. For `use wand at rat`, the rat is `target`.

A thing works when it is carried, or when it is fixed in the room.

### Effects without code

Instead of `@function` you can name a row of the table `item_effects.txt`: `strength`, `fire_scroll`, `homeward`, `antidote`, or one the administrator adds. `item/horn.c`:

```c
inherit "std/object";

void create() {
    set_short("a brass horn");
    set_long("Dented, but it still blows.");
    set_ids(({ "horn", "brass horn" }));
    set_use("blow", "strength");
    set_charges(3, 1);
    set_use_wait(10);
}
```

`set_charges(3)` makes it disappear after three times; with the `1` it stays, empty. `set_use_wait` is the number of seconds before the same player can use one again.

These effects only work once your thing is part of the game. In your workshop it says “It works once it is part of the game”. A function of your own works right away.

### A command of its own

For a command in a room, add it in `init()`. This one gives a yard the command `weed yard`:

```c
void init() {
    add_action("weed_it", "weed");
}

int weed_it(string arg) {
    if (arg != "yard")
        return notify_fail("Weed what? The yard, perhaps.\n");
    write("You pull up a handful of weeds. There are more.\n");
    say(capitalize(this_player()->query_name()) + " pulls up some weeds.\n");
    return 1;
}
```

Return 1 when the command was meant for you. The words of the game itself, such as `dig` for staff, come first, so choose another one.

## Events: let your world react

When something happens, the game calls `on_<event>()` in the room, in everything that lies or stands there, and in the thing it is about. You only write the function; there is nothing to sign up for.

### A door that listens

Add this to `rooms/tower.c`. Whoever says the word from the ledge gets in:

```c
void on_say(object who, string text) {
    if (lower_case(text) == "midnight" && query_door("west") == "locked") {
        set_door("west", "open");
        tell_room(this_object(), "The iron door swings open without a sound.\n");
        call_out("shut_again", 60);
    }
}

void shut_again() {
    set_door("west", "locked");
    tell_room(this_object(), "The iron door falls shut.\n");
}
```

### A room that greets

In `rooms/loft.c`:

```c
void on_enter(object who, object from) {
    if (who->is_player())
        tell_object(who, "Wings beat in the dark above you.\n");
}
```

Monsters come in too, so ask `is_player()`. Staff who arrive with `goto` do not set this off.

### Someone who takes gifts

In `mob/smuggler.c`:

```c
void on_give(object giver, object taker, object item) {
    if (taker == this_object()) {
        tell_object(giver, "He makes " + item->short() + " disappear, and grins.\n");
        destruct(item);
    }
}
```

In your workshop `destruct` works on your own things only. A sword from the game stays in his hands.

### A fight with a turn in it

`mob/troll.c` calls out once, when it is half dead. Its health grows with the number of players:

```c
inherit "std/foe";

int warned;

void create() {
    ::create();
    setup("a moss troll", "troll", 2);
    set_long("Mostly moss.");
    set_mod("hp", "60 + players * 40");
    set_resist("fire", -50);
    loot = ([ "/wizards/anna/item/cup": 100 ]);
}

void on_hit(object attacker, object victim, int damage) {
    if (victim != this_object() || warned || query_hp() * 2 > query_max_hp())
        return;
    warned = 1;
    tell_room(environment(), "The troll shakes itself, and moss flies everywhere.\n");
}
```

### A room that remembers, and hears the clock

`rooms/gate.c` counts visitors, also after a restart. Day and night have no room, so it asks for them with `listen`:

```c
inherit "std/room";

int visitors;

void update_plate() { add_detail("plate", "It says: " + visitors + "."); }

void create() {
    set_short("The Old Gate");
    set_long("Two pillars and no wall. A plate counts whoever passes.");
    add_exit("north", "/wizards/anna/rooms/yard");
    visitors = load_data("visitors");
    update_plate();
    "/daemon/event_d"->listen("phase", this_object());
}

void on_enter(object who, object from) {
    if (!who->is_player())
        return;
    visitors++;
    save_data("visitors", visitors);
    update_plate();
}

void on_phase(string name) {
    tell_room(this_object(), name == "night" ? "The gate is only a shape now.\n" : "The light on the pillars changes.\n");
}
```

### The events

| Event | When |
| --- | --- |
| `on_enter(who, from)`, `on_leave(who, to)` | Someone comes or goes |
| `on_say(who, text)`, `on_emote`, `on_social(who, word, target)` | Someone speaks or gestures |
| `on_ask(who, monster, topic)` | A question to someone here |
| `on_look(who, thing, words)` | Someone looks at something |
| `on_get`, `on_drop`, `on_wear`, `on_wield`, `on_remove(who, item)` | Things change hands |
| `on_put(who, item, container)`, `on_give(giver, taker, item)` |  |
| `on_open`, `on_close`, `on_lock`, `on_unlock(who, what)` | A direction, or the chest |
| `on_light`, `on_douse`, `on_eat`, `on_drink(who, item)`, `on_use(who, thing, target)` | Something is used |
| `on_rest`, `on_stand`, `on_sleep`, `on_wake(who)` |  |
| `on_attack(attacker, victim)`, `on_hit(attacker, victim, damage)`, `on_skill(who, skill, target)` | In a fight |
| `on_death(victim, killer, fighters)` | Someone falls |
| `on_gather`, `on_craft`, `on_buy`, `on_sell` | Work and trade |
| `phase`, `weather`, `world_event`, `chat`, with `listen` | Anywhere in the world |

What a wizard made hears the wizards’ own rooms and the last row of this table. It hears nothing of what is said or done elsewhere.

### Refusing and changing

Functions named `may_...` can refuse something, and `adjust_...` can change a number. For example, a ferry that asks a toll:

```c
string may_move(object who, string way, string path) {
    return who->is_player() && !who->pay(5) ? "The ferryman holds out his hand." : 0;
}
```

The game asks these only of its own files, never of a wizard’s. Write them if you like, and mention them when you hand your work in: they start to work in `/area`. The same goes for `pay` and `receive_gold`.

The top of `lib/daemon/event_d.c` lists every event, every `may_` and every `adjust_`.

## Building without code

Builders and wizards can make rooms, creatures, things and quests by typing commands. Each command writes a normal file in your folder, so you can go on in code later.

### A mill from start to finish

Type these in your workshop. First the rooms:

```text
goto home
title The Old Mill
describe The wheel turns slowly in the race, and white dust lies on everything.
dig up Mill Loft
dig small hatch / back = Under the Wheel
redit detail wheel = Moss hangs from every board, but it still turns.
redit hide small hatch = wheel
redit ambient 60 Something heavy rumbles inside the mill.
redit door up locked mill key
```

Then a weapon and a key:

```text
oedit new flail weapon
oedit flail short a threshing flail
oedit flail damage 5
oedit new millkey key
oedit millkey short a mill key
oedit millkey opens mill key
additem millkey
```

A moth in the loft, which leaves the flail:

```text
medit new moth
medit moth short a pale moth
medit moth aggressive on
medit moth mod hp 70
medit moth loot /wizards/anna/item/flail 100
get mill key
unlock up
open up
up
addmob moth
down
```

And a miller with a quest:

```text
qedit new moths
qedit moths title Moths in the mill
qedit moths intro As big as cats!
qedit moths step kill moth 2 Drive two moths out of the loft.
qedit moths step talk miller Tell the miller.
qedit moths publish
medit new miller
medit miller short the old miller
medit miller level 8
medit miller topic mill,flour = My grandfather built it.
medit miller quest anna_moths
addmob miller
```

Now play it: `ask miller about work`, go up, `kill moth` twice (a new one comes after a minute), and tell him.

Monsters and things that stand there already keep what they were. After a change with `medit` or `oedit`, type `unstock miller` and `addmob miller`.

### Rooms: `dig` and `redit`

| Command | What it does |
| --- | --- |
| `dig <direction> <name>` | A new room, linked both ways |
| `dig <way> / <way back> = <name>` | The same, with ways of your own |
| `undig <way>` | Closes a way you dug |
| `title <name>`, `describe <text>` | Name and description of this room |
| `addmob <id>`, `additem <id>`, `unstock <id>` | What this room puts out, at most 10 |
| `redit info` | What is set here |
| `redit dark on`, `nocombat on`, `nomagic on` | Darkness, no fights, no magic |
| `redit detail <word> = <text>` | Something to look at; `redit detail remove <word>` |
| `redit door <way> open\|closed\|locked [key id]` | A door; `redit door <way> remove` |
| `redit hide <way> = <word>` | A secret way, found by looking at that word |
| `redit ambient <seconds> <text>` | A line now and then; `redit ambient clear` |
| `shedit open`, `shedit add <id>`, `shedit list`, `shedit close` | Makes this room a shop |

### Monsters: `medit`

`medit new <id>` makes one, `medit <id>` shows it, `medit <id> <field> <value>` changes it, and `medit` alone lists yours.

| Field | Value |
| --- | --- |
| `short`, `long`, `ids` | Name, description, words with commas between |
| `level`, `class` | How strong, and how it fights |
| `aggressive on\|off`, `flee <percent>`, `pack <name>` | How it behaves |
| `tactics <style,style>\|none` | How it thinks in a fight |
| `wander <seconds>`, `roam here\|clear` | Walks about between the rooms where you typed `roam here` |
| `xp`, `gold` | What it pays |
| `loot <path> <percent>`, `weapon <path>` | What it leaves, what it wields |
| `resist <type> <percent>` | Hurts less, or more below 0 |
| `topic <words> = <answer>` | What it says when asked |
| `quest <id>` | The quest it gives |
| `mod hp\|damage\|xp\|gold\|level <number or formula>` | Stronger or weaker than its level |

### Things: `oedit`

`oedit new <id> <kind>`, with these kinds:

| Kind | Its own fields |
| --- | --- |
| `weapon` | `damage`, `hands`, `damage_type` |
| `armour` | `slot`, `armour`, `resist` |
| `potion` | `heal`, `mana`, `effect` |
| `food` | `heal`, `regen`, `seconds`, `effect` |
| `container` | `capacity`, `lock` |
| `light` | `fuel` |
| `key` | `opens` |
| `usable` | `word`, `effect`, `charges`, `wait` |
| `item` | none |

All of them have `short`, `long`, `ids` and `value`.

### Quests: `qedit`

Steps are done one after the other. `qedit <id> step` lists the kinds: `kill`, `visit`, `get`, `deliver`, `talk`, `buy`, `wear`, `wield`, `use`, `gather`, `craft`, `skill`, `level`, and `manual` for one that your own code finishes.

| Command | What it does |
| --- | --- |
| `qedit <id> step <kind> ... <text>` | Adds a step |
| `qedit <id> step remove <number>` | Takes one out |
| `qedit <id> after <quest>` | Only after another quest |
| `qedit <id> repeat <hours>` | May be done again |
| `qedit <id> publish` | Players can get it from now on |

Your quest’s full name has yours in front: `moths` becomes `anna_moths`.

The editors write the whole file again at every change. Once you have changed such a file by hand, leave the editor alone, or make a copy first.

## Testing, errors, and getting your work into the game

Test in small steps: change a little, `update`, look. Most mistakes then sit in the few lines you just wrote.

### When something goes wrong

| What you see | What it means | What to do |
| --- | --- | --- |
| `line 4: expected ';'` after `update` | A spelling mistake in the file | Look at that line and the one above it |
| “Something went wrong.” | Your code failed while it ran | Type `errors` |
| “Nothing happens.” | The function behind `set_use` failed, or returned 0 | Type `errors` |
| `permission denied` | Your code touched something that is not yours | Do it in your own rooms, or leave it to the game |
| `argument 2 of ... should be a number` | You gave a function the wrong kind of value | The line stands behind it |
| “evaluation cost exceeded” | A loop goes on too long | Mend it, or use `call_out` |
| Your change does not show | A copy of the old version is still there | `clone` a new one, or `update` the room |

`errors` shows what went wrong lately in your own code:

```text
3 s ago  rung in /wizards/anna/item/bell#75: *array index out of range in /wizards/anna/item/bell#75->rung() (line 9)
```

That is the function, the file, what was wrong, and the line.

### Looking inside

Put a line in your code that tells you what it sees, and take it out later:

```c
tell_object(who, "rung is " + dump_value(rung) + "\n");
```

`log_file("bell.log", "text")` writes it to `wizard-<you>.log`, which the administrator can read.

### Before you hand it in

- [ ] Every exit leads somewhere, and leads back.
- [ ] Every noun in a description can be looked at.
- [ ] Doors stand in both rooms, with the same key.
- [ ] A player who loses the key or dies halfway can still go on.
- [ ] Nothing in a dark room is needed to find a light.
- [ ] Someone else has played it, without your help.
- [ ] `errors` is empty after that.

### Letting others in

Other staff come with `goto /wizards/<you>/rooms/tower`. Players only get in when the administrator brings them with `summon`, or links a room of the game to yours.

### Into the game

1. Tell the administrator that it is ready, and which room is the entrance.
2. Say what you want it to pay, and which `may_` and `adjust_` functions it has.
3. The administrator reads your files, copies them to `/area/`, changes the paths, sets the rewards, and links the entrance.

From then on it is the game’s. Gear works everywhere, monsters pay, and quests give their reward. Your own copy stays in your folder to work on.

## All wizard commands

Most commands show how they are written when you type them alone. In the game, `help wizard`, `help building` and `help builders` say the same in short.

### Building

| Command | What it does | Builder too |
| --- | --- | --- |
| `goto home`, `goto <room path>` | Go to your workshop, or to a room | yes |
| `dig`, `undig`, `title`, `describe` | Make and name rooms | yes |
| `addmob`, `additem`, `unstock` | What a room puts out | yes |
| `redit`, `shedit` | What a room is like; make it a shop | yes |
| `medit`, `oedit`, `qedit` | Monsters, things and quests | yes |
| `ls`, `cat` | List a folder, show a file | yes |
| `ed`, `mkdir`, `rm` | Edit, make a folder, delete | no |
| `update <file>` | Load it again, and hear what is wrong | no |
| `clone <file>` | Make one here | no |
| `errors` | What went wrong lately in your own code | yes |

### Looking at monsters

| Command | What it does |
| --- | --- |
| `consider <monster>` | How hard it is, and what hurts it |
| `threat <monster>` | Whom it is angry at |
| `aggro <monster> threat\|first\|weakest\|random\|off\|default` | How it chooses whom to hit, until it dies |
| `tactics <monster>`, `tactics <monster> <style,style>\|off\|default` | What each of its moves is worth now; another style, until it dies |

### As staff

| Command | What it does |
| --- | --- |
| `invis`, `vis` | Players do not see you; show yourself again |
| `wizhall` | The hall where staff meet |
| `stat <player>` | Everything about a player |
| `announce <text>` | A message to everyone |
| `mute <player> <hours> [why]`, `unmute <player>`, `mutes` | Silence someone |
| `disconnect <player> [why]` | End a connection |
| `reports`, `reports clear` | What players reported |
| `caravans`, `systems` | Where the caravans are; which systems are on |

Unseen, you speak in rooms as “Someone”, and players do not find you by name. Channels and `tell` still show who you are.

Commands for bans, levels, money and the server belong to the administrator. They are in the [admin guide](admin-guide.md).
