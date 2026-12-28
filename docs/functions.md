# The language and its functions

What the engine gives to code written in LPC: the files in `lib`, and what a wizard writes under `/wizards/<name>/`.
What rooms, things, monsters and quests offer is in [world.md](world.md), with an example; the rest of the mudlib (events, messages) is in the heads of `lib/std/*.c`, `lib/daemon/event_d.c` and
`lib/daemon/system_d.c`, and in [making-your-game.md](making-your-game.md).

An error names the function and the line: `cannot index that in /area/village/mob/miller->create() (line 12)`. When that function is one
the file inherits, the file is named too: `(/std/monster.c line 240)`. Errors are in `lib/data/log/`, and `errors` shows the last ones: to the administrator all of them, to a wizard those of their own code.

## The language

- **Types** are for the reader; they are not checked (but for a wizard's code that calls one of the game's own functions: a text where a number belongs is an error there): `int`, `float`, `string`, `object`, `mapping`, `mixed`, `closure`, `function`, `void`, a `*`
  for an array (`int *n`) and `class Name { int a; }` with `new(class Name, a: 1)`. A number is 64 bits. 0 is "nothing": of an unknown key, of a
  function without `return`, of an object that is gone, and of a call to a function that the other object does not have.
- **Arrays** `({ 1, 2 })`: `a[0]`, `a[<1]` (the last), `a[1..]`, `a[1..<2]`, `+`, `-` (without these), `&` (only these), `+=`.
  They are shared, not copied: `b = a; b[0] = 5;` changes `a` as well, and `a + ({ })` is a copy.
- **Mappings** `([ "a": 1 ])`: `m["a"]`, `m["b"] += 1`, `+`, `m_delete(m, "a")`.
- **Texts**: `+`, `s[0]` (the number of a letter), `s[0..2]`; `'a'` is that number too.
- **Steps**: `if`, `while`, `do`, `for` (with `a, b` in its parts), `foreach (string s in list)`, `foreach (int i, string s in list)` (the place and the
  thing), `foreach (string key, mixed value in m)`, `foreach (int i in 1..10)`, `switch` with texts, numbers and `case 1..5:`, `break`, `continue`.
- **Functions**: `private` hides one from other objects, `int n = 5` in the brackets is used when it is left out, `mixed ...rest` takes the others.
  A function must stand above its first use, or have a line `int name(int a);` above it.
- **Small functions**: `(: $1 * 2 :)`, `function(int x) { return x * 2; }`, `(: name, first :)`; run one with `evaluate(f, 5)` or `(*f)(5)`. They
  keep the values that the variables around them had when they were made.
- **Other files**: `inherit "std/room";` (more than one may be), `::create()` and `room::create()` for the inherited one, `ob->name(1)` or
  `"/daemon/time_d"->query_hour()` for another object's.
- **When it goes wrong**: `string err = catch(something());` gives 0 or the error; `error("text")` and `throw(value)` make one. Running
  out of time or memory cannot be caught.
- **Before it is read**: `#include`, `#define` (with parts too), `#undef`, `#ifdef`, `#ifndef`, `#else`, `#endif`.

Not there: `#'name`, `#if`, references (`&x`), `...` in a call, mappings with several values for a key, `sprintf` columns and `%x`.

## Objects

| Function | What it does |
|---|---|
| `this_object()` `this_player()` `previous_object()` | me, the player whose command this is, and who called me (0 for the engine) |
| `load_object(path)` `find_object(path)` `clone_object(path)` `new(path)` | the one of that file, loading it if needed; the same or 0; a copy of it |
| `destruct(ob)` | takes it out of the game |
| `file_name(ob)` | `/area/village/item/cup#12`; a copy has the `#` |
| `move_object(ob, to)` `environment(ob)` | puts it somewhere; where it is |
| `all_inventory(ob)` `first_inventory(ob)` | what is in it |
| `present(what, where)` | the thing a player means by "the red cup" or "cup 2", in an object, in a list of objects, or here |
| `call_other(ob, "name", 1, 2)` `apply(ob, "name", ({ 1, 2 }))` | `ob->name(1, 2)` when the name is in a variable |
| `function_exists("name", ob)` `functions(ob)` `variables(ob)` `inherit_list(ob)` | what an object has |
| `shadow(ob)` `unshadow()` `query_shadowing(ob)` | stand before an object and answer its calls |
| `update(path)` | load a file again |
| `query_maker(ob)` `set_maker(ob, name)` | the wizard whose code made it, or "root" |

## Players and commands

| Function | What it does |
|---|---|
| `users()` `find_player(name)` `interactive(ob)` `living(ob)` | who is connected; a player by name; is someone connected to it; can it act |
| `enable_commands()` `disable_commands()` `set_living_name(name)` | makes this object someone who can act; the name `find_player` knows |
| `add_action("function", "verb")` | in `init()`: a command that players here have. It returns 1 when it was meant for it |
| `query_verb()` `notify_fail(text)` | the word that was typed; what is said when nothing took the command |
| `notify_fail_mild(text)` | the same, unless something else already gave a reason: for "Drink what?" |
| `input_to("function", hidden)` | the next line this player types goes to that function; 1 hides it |
| `query_client(ob)` `query_ip(ob)` | what the player's program told us (width, terminal, screen reader); their address |
| `query_idle(ob)` | seconds since they last typed something; -1 when nobody is connected |
| `free_places()` `all_places()` | how many more players the server takes, and how many in all (`MUD_CONNECTIONS`) |
| `exec(to, from)` | hands a connection to another object |
| `save_soon()` | in a player: save when this command is over |

## Saying things

Use `/daemon/message_d` for what the game says, so that it can be changed and translated ("Writing messages" in making-your-game.md).

| Function | What it does |
|---|---|
| `write(text)` `tell_object(ob, text)` | to this player; to someone |
| `say(text)` `tell_room(room, text, but)` | to everyone else here; to everyone in a room but one, or but a list |
| `style(text, "bold red", "danger")` | a colour; with a name, players may change it for themselves |
| `gmcp("Char.Vitals", mapping)` `room_id(path)` | for programs that show it: data, and a number for a room |
| `custom_prompt(1)` `set_colour(1)` `own_colours(mapping)` | in a player: what `query_prompt()` gives is the prompt; colours on; their own colours |
| `set_wrap(n)` | in a player: break lines longer than n letters between words; 0 not, -1 as wide as the window of a plain telnet program, -2 as the window of any |

## Time

| Function | What it does |
|---|---|
| `time()` | seconds since 1970 |
| `call_out("function", seconds, 1, 2)` `remove_call_out("function")` `find_call_out("function")` | calls it later; not after all; in how many seconds, or -1 |
| `set_heart_beat(1)` | calls `heart_beat()` each round (`round_ms` in game.txt) |
| `eval_cost()` | how much work this command may still do |

## Numbers

| Function | What it does |
|---|---|
| `random(n)` | 0 up to n - 1 |
| `min(a, b, c)` `max(a, b, c)` `abs(n)` | of as many as you like, or of an array: `max(list)` |
| `to_int(x)` `to_float(x)` | `to_int(7.9)` is 7; `to_int("12")` is 12, and 0 when the text is not a number |
| `floor(x)` `ceil(x)` `sqrt(x)` `pow(x, y)` | always a float |

## Texts

| Function | What it does |
|---|---|
| `strlen(s)` `lower_case(s)` `upper_case(s)` `capitalize(s)` `trim(s)` `repeat_string(s, n)` | |
| `strsrch(s, part)` | where it starts, or -1; a letter (`'a'`) works too |
| `replace_string(s, from, to)` `explode(s, ", ")` `implode(list, ", ")` | |
| `sscanf(s, "%s is %d", name, n)` | takes a text apart and says how many parts it filled; `%*s` skips one |
| `sprintf("%-10s %3d", s, n)` | `%s` `%d` `%f` `%O` (anything), with a width, `-` for left, `%.2f`, `%05d` |
| `regexp(list, pattern)` `regexp(s, pattern)` `regreplace(s, pattern, to)` | the texts that match; the parts of one match; `$1` is a part |
| `simplify(s)` | as names are compared: small letters, no "the" |
| `looks(s)` | the same for two names that could be taken for each other, such as one with a letter of another alphabet |
| `to_string(x)` `dump_value(x)` | anything as text |
| `wrap_text(s, width, indent)` `columns(list, width)` `format_table(rows, heads)` `ansi_strip(s)` | layout |

## Arrays and mappings

| Function | What it does |
|---|---|
| `sizeof(x)` `allocate(n)` `range(from, to)` | |
| `member(list, x)` `member_array(x, list)` | where it is, or -1. In a mapping: 1 or 0. In a text: where that letter or part is |
| `filter(list, f, extra)` `map(list, f, extra)` | those for which f says yes; what f makes of each. f gets the element, then the extras: `filter(n, (: $1 > $2 :), 5)`. A mapping gives f the key and the value. Also `filter_array`, `map_array`; with a name: `map(list, "function", ob, extra)` |
| `sort_array(list, 1)` | upwards; -1 downwards; or a function of two that says 1 when they must change places |
| `unique(list)` | each once |
| `keys(m)` `values(m)` `m_delete(m, key)` | also `m_indices`, `m_values`, `map_delete` |
| `top_by(m, "gold", 10)` `sum_by(m, "gold")` | for `([ name: ([ "gold": 5 ]) ])`: the ten with the most, and all together |

## What kind of thing it is

`intp` `floatp` `stringp` `objectp` `arrayp` (or `pointerp`) `mapp` `functionp` `classp`

## Files and saving

A wizard's code reaches only its own folder and its own data.

| Function | What it does |
|---|---|
| `read_file(path)` `file_lines(path)` | a text of at most 64 KB; the lines of a larger one; 0 when there is none |
| `write_file(path, text, 1)` | adds to the file; with 1 replaces it |
| `file_exists(path)` `get_dir(path)` `mkdir(path)` `rm(path)` | a folder in the list ends in `/` |
| `save_data(name, value)` `load_data(name)` `delete_data(name)` `data_keys()` | one value under a name: the easiest way to keep something |
| `store_sync(name, mapping)` `store_load(name)` | a mapping with a row for each key: only what changed is written |
| `save_object(path)` `restore_object(path)` `save_variables()` `restore_variables(mapping)` | all variables of this object but the `nosave` ones |
| `save_now(path)` | everything a command saves is written in one step when the command is over; the game's own code can have it done now, and gets an error when `path` could not be written |
| `log_file("shop.log", text)` | a line in `data/log/` |

## Safety

`trusted()` is 1 when no wizard's code is in the chain of calls, `authors()` names the wizards that are, and `called_by_driver()` is 1 when the engine called. A
function that gives something away starts with `if (!trusted()) return 0;`. `trace()` lists the objects that called each other.

## Only for the game's own code

`admin_code`, `auth_confirm`, `auth_providers`, `auth_start`, `check_password`, `engine_panic`, `erase_from_logs`, `hash_password`, `legacy_login`, `mail_check`, `mail_code`,
`mail_enabled`, `memory_report`, `note_error`, `query_admin`, `recent_errors`, `redis_cmd`, `remove_interactive`, `redis_enabled`, `shutdown`, `socket_connect`, `socket_listen`, `socket_udp`,
`socket_write`, `socket_sendto`, `socket_close` (this machine only), `db_open`, `db_exec`, `db_close` (SQLite). The notes beside each in `src/driver/efun/` say what it does.
