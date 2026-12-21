// Game settings. Edit, then type: update /obj/rules
// Changes apply at once, including to monsters already in the world.

// How monsters choose whom to hit, unless the monster sets its own "aggro":
//   "threat"   whoever has built the most threat
//   "first"    whoever attacked first, until they are gone
//   "weakest"  the fighter with the least health
//   "random"   a different fighter from round to round
string aggro = "threat";

int damage_threat = 100;    // percent of damage done that becomes threat
int heal_threat = 50;       // percent of healing, shielding and blessing
int switch_margin = 110;    // a rival needs this percent of the target's threat to pull it
int taunt_bonus = 20;       // percent above the leader that a taunt puts you
int taunt_rounds = 3;       // rounds a taunted monster cannot change target

// ----- things left lying about -----
int litter_minutes = 10;    // dropped, looted or left behind at log out, and all unique things
int death_minutes = 60;     // gear lying where its owner fell

int potion_cooldown = 50;   // seconds before the next potion of the same kind: 25 rounds (a round is 2 seconds)
int locker_slots = 50;      // how many things the inn keeps for one player (one locker, the same at every inn)
int link_dead_minutes = 10; // a character stays in the world this long after its connection drops

// ----- levelling settings (used below, and by xp_for) -----
int max_level = 25;
int design_max_level = 25;  // the top level the shipped monsters and items were written for; they scale to max_level
int hours_to_max = 730;     // 2 hours a day for a year
int kills_per_hour = 100;   // fights against monsters of your own level, rests included

// ----- housing, clans and vanity: the gold sinks -----
// Prices are counted in "play days": the gold an average day of play earns over the first six months
// (play_day below, worked out from the levelling settings, so it follows them when they change).
// A day is play_hours_per_day hours. A player who saves half of what they earn buys a house in about six
// months; the dearest vanity takes years.
int play_hours_per_day = 2;
int gold_per_kill_per_level = 2;    // what a monster pays: this times its level (see std/foe)

int house_days = 90;                // buying a house
int house_rent_pm = 1000;           // rent per rent period, in thousandths of a play day
int hall_days = 600;                // a clan hall, paid from the clan treasury
int hall_rent_pm = 4000;
int clan_days = 6;                  // founding a clan
int rent_days = 7;                  // length of a rent period, in real days
int grace_days = 14;                // days overdue before eviction
int claim_days = 30;                // days an evicted home's things wait in the claim box
int claim_fee_pm = 100;             // per thing to claim it back, thousandths of a play day
int house_slots = 8;                // things placed in a house
int hall_slots = 20;                // things placed in a clan hall
int pet_days = 30;
int colour_days = 4;                // plain colours; special ones cost more (see vanity_d)

// The numbers above are only defaults. /etc/rules.txt (key|value, with # for notes) overrides each one by name.
mapping cfg = ([ ]);

private int n(string key, int fallback) {
    string v = cfg[key];
    return v && v != "" ? to_int(v) : fallback;
}

// any other number or word in rules.txt, asked by name: "/obj/rules"->tune("spawn_default", 38)
int tune(string key, int fallback) { return n(key, fallback); }

// a formula from rules.txt if the game gives one for this figure, else the built-in number
int formula(string key, mapping vars, int built_in) {
    if (!cfg[key] || cfg[key] == "")
        return built_in;
    return "/daemon/formula_d"->calc(cfg[key], vars);
}
string tune_text(string key, string fallback) { return cfg[key] && cfg[key] != "" ? cfg[key] : fallback; }

void create() {
    string text = read_file("/etc/rules.txt");
    if (text)
        foreach (string line in explode(text, "\n")) {
            int at = strsrch(line, "|");
            int hash;
            string v;
            if (line == "" || line[0] == '#' || at < 1)
                continue;
            v = line[at + 1..];
            hash = strsrch(v, "#");
            if (hash >= 0)
                v = v[0..hash - 1];
            while (strlen(v) && v[<1] == ' ')
                v = v[0..<2];
            cfg[line[0..at - 1]] = v;
        }
    if (cfg["aggro"] && cfg["aggro"] != "")
        aggro = cfg["aggro"];
    damage_threat = n("damage_threat", damage_threat);
    heal_threat = n("heal_threat", heal_threat);
    switch_margin = n("switch_margin", switch_margin);
    taunt_bonus = n("taunt_bonus", taunt_bonus);
    taunt_rounds = n("taunt_rounds", taunt_rounds);
    litter_minutes = n("litter_minutes", litter_minutes);
    death_minutes = n("death_minutes", death_minutes);
    potion_cooldown = n("potion_cooldown", potion_cooldown);
    locker_slots = n("locker_slots", locker_slots);
    link_dead_minutes = n("link_dead_minutes", link_dead_minutes);
    max_level = n("max_level", max_level);
    design_max_level = n("design_max_level", design_max_level);
    hours_to_max = n("hours_to_max", hours_to_max);
    kills_per_hour = n("kills_per_hour", kills_per_hour);
    play_hours_per_day = n("play_hours_per_day", play_hours_per_day);
    gold_per_kill_per_level = n("gold_per_kill_per_level", gold_per_kill_per_level);
    house_days = n("house_days", house_days);
    house_rent_pm = n("house_rent_pm", house_rent_pm);
    hall_days = n("hall_days", hall_days);
    hall_rent_pm = n("hall_rent_pm", hall_rent_pm);
    clan_days = n("clan_days", clan_days);
    rent_days = n("rent_days", rent_days);
    grace_days = n("grace_days", grace_days);
    claim_days = n("claim_days", claim_days);
    claim_fee_pm = n("claim_fee_pm", claim_fee_pm);
    house_slots = n("house_slots", house_slots);
    hall_slots = n("hall_slots", hall_slots);
    pet_days = n("pet_days", pet_days);
    colour_days = n("colour_days", colour_days);
}

// ----- scaling the world to the levelling settings -----
// Monsters and items are written for a game that tops out at design_max_level. Change max_level and they follow:
// a dragon written for the top level is still the top level, and a weapon keeps the same share of a fighter's damage.
int scale_level(int rank) {
    int n = (rank * max_level + design_max_level / 2) / design_max_level;
    return n < 1 ? 1 : n;
}
// the level a skill is learned at, written for design_max_level, stretched to the game's cap (level 1 stays 1)
int scale_skill_level(int lvl) {
    int n = (lvl * max_level + design_max_level / 2) / design_max_level;
    return lvl <= 1 ? 1 : n < 1 ? 1 : n;
}
int scale_stat(int base) {
    int n = (base * max_level + design_max_level / 2) / design_max_level;
    return base > 0 && n < 1 ? 1 : n;
}
// experience a monster of this level is worth: the same figure xp_for assumes for each kill
int xp_per_kill(int level) { return formula("xp_per_kill", ([ "level": level ]), 10 + 5 * level); }
int query_gold_per_kill(int level) { return formula("gold_per_kill", ([ "level": level ]), gold_per_kill_per_level * level); }
int monster_health(int level) {
    int hp = formula("monster_health", ([ "level": level ]), 12 + 9 * level);
    return hp < 1 ? 1 : hp;
}

int squares() {
    int total;
    for (int n = 1; n < max_level; n += 1)
        total += n * n;
    return total;
}

// gold earned by playing this many hours straight through the levels, at the designed pace
int gold_after(int hours) {
    int left = hours * 1000;
    int total;
    int sq = squares();
    for (int n = 1; n < max_level && left > 0; n += 1) {
        int span = hours_to_max * 1000 * n * n / sq;
        int use = span < left ? span : left;
        total += use * kills_per_hour * query_gold_per_kill(n) / 1000;
        left -= use;
    }
    if (left > 0)
        total += left * kills_per_hour * query_gold_per_kill(max_level) / 1000;
    return total;
}

// the gold one day of play earns, averaged over the first six months
int play_day() { return gold_after(180 * play_hours_per_day) / 180; }

// a price: so many thousandths of a play day, rounded to a tidy number
int days_pm(int thousandths) {
    int gold = play_day() * thousandths / 1000;
    int step = gold >= 100000 ? 1000 : gold >= 10000 ? 100 : gold >= 1000 ? 50 : 5;
    return gold < step ? step : (gold + step / 2) / step * step;
}
int days(int n) { return days_pm(n * 1000); }

int query_house_price() { return days(house_days); }
int query_house_rent() { return days_pm(house_rent_pm); }
int query_hall_price() { return days(hall_days); }
int query_hall_rent() { return days_pm(hall_rent_pm); }
int query_clan_price() { return days(clan_days); }
int query_rent_days() { return rent_days; }
int query_grace_days() { return grace_days; }
int query_claim_days() { return claim_days; }
int query_claim_fee() { return days_pm(claim_fee_pm); }
int query_house_slots() { return house_slots; }
int query_hall_slots() { return hall_slots; }
int query_pet_price() { return days(pet_days); }
int query_colour_price() { return days(colour_days); }

int query_link_dead_minutes() { return link_dead_minutes; }

// ---------- places the game's own code sends people to ----------
// A new world changes these, not the daemons.
string query_start_room() { return "/daemon/config_d"->get("start_room"); }   // where everyone begins once the tutorial is done
string *query_raid_rooms() { return "/daemon/config_d"->get_list("raid_rooms"); }
// where each people begins once the tutorial is done: its "start room" in /etc/races.txt, else the game's start room
string query_race_start(string race) { return usable_room("/daemon/class_d"->query_race_start(race) || query_start_room()); }

int room_loads(string path) {
    object room;
    if (!path || catch(room = load_object(path)))
        return 0;
    return room != 0;
}

// the room asked for, or if it is missing or broken the next best one, so nobody is left nowhere
string usable_room(string path) {
    foreach (string each in ({ path, query_start_room(), "/daemon/config_d"->get("staff_room"), "/daemon/config_d"->get("limbo_room"), "/room/limbo" }))
        if (room_loads(each)) {
            if (each != path)
                write_file("/data/log/data.log", "start room " + path + " does not load; using " + each + " (run tools/check_rooms.py)\n");
            return each;
        }
    return path;
}
string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }   // where new characters begin
string query_raid_boss() { return "/daemon/config_d"->get("raid_boss"); }
string query_game_name() { return "/daemon/config_d"->get("name") || "MudForge"; }
int query_potion_cooldown() { return potion_cooldown; }
int query_locker_slots() { return locker_slots; }
int query_litter_minutes() { return litter_minutes; }
int query_death_minutes() { return death_minutes; }

// ----- levelling -----
// The XP needed is worked out from how long you want the climb to take. Early levels are
// quick, each later one takes longer (by the square of the level).

int query_max_level() { return max_level; }

// total experience needed to reach a level
int xp_for(int level) {
    int total;
    int squares;
    // "xp_needed" in rules.txt: the total experience for a level, from level and maxlevel
    if (cfg["xp_needed"] && cfg["xp_needed"] != "")
        return level <= 1 ? 0 : formula("xp_needed", ([ "level": level, "maxlevel": max_level ]), 0);
    for (int n = 1; n < max_level; n += 1)
        squares += n * n;
    for (int n = 1; n < level; n += 1)
        total += hours_to_max * n * n * kills_per_hour * xp_per_kill(n) / squares;
    return total;
}

string query_aggro() { return aggro; }
int query_damage_threat() { return damage_threat; }
int query_heal_threat() { return heal_threat; }
int query_switch_margin() { return switch_margin; }
int query_taunt_bonus() { return taunt_bonus; }
int query_taunt_rounds() { return taunt_rounds; }
int query_class_threat(string id) { return "/daemon/class_d"->query_threat(id); }
