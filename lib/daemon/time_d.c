// The world's clock. A game hour is 2 real minutes (seconds_per_hour in /etc/game.txt), so a game day lasts 48 minutes.
// The parts of the day, the seasons and the kinds of weather are in /etc/phases.txt, seasons.txt and weather.txt.
// Players outdoors are told when the phase changes. Other objects can listen for the events
// "phase" and "weather" with "/daemon/event_d"->listen("phase", this_object()) and define
// on_phase(name) or on_weather(name).

nosave mapping kinds = ([ ]);       // weather : ({ chance, chances by season, tags, resistances, slows, message, note })
nosave string *kind_order = ({ });
nosave mixed *phases = ({ });       // ({ name, from hour, dark, message }) in the order of the hours
nosave mixed *seasons = ({ });      // ({ name, days })
nosave int day_hours = 24;
nosave string weather = "clear";
nosave string last_phase;
nosave int weather_until;

nosave int hour_secs;
int hour_len() {
    if (!hour_secs)
        hour_secs = "/daemon/config_d"->get_int("seconds_per_hour", 120);
    return hour_secs;
}
int query_hour() { return (time() / hour_len()) % day_hours; }
int query_minute() { return (time() % hour_len()) * 60 / hour_len(); }

// the part of the day it is: the last one that has begun (before the first of the day it is still yesterday's last)
private mixed *phase() {
    mixed *now = sizeof(phases) ? phases[<1] : ({ "day", 0, 0, "" });
    int h = query_hour();
    foreach (mixed *p in phases)
        if (h >= p[1])
            now = p;
    return now;
}
string query_phase() { return phase()[0]; }
int is_phase(string name) {
    foreach (mixed *p in phases)
        if (p[0] == name)
            return 1;
    return 0;
}

string query_weather() { return weather; }
int is_dark() { return phase()[2]; }
int weather_is(string tag) { return kinds[weather] ? member(kinds[weather][2], tag) >= 0 : 0; }
int weather_slow() { return kinds[weather] ? kinds[weather][4] : 0; }
int weather_resist(string type) { return kinds[weather] ? kinds[weather][3][type] : 0; }
string weather_note() { return kinds[weather] && kinds[weather][6] != "" ? "/daemon/message_d"->text(kinds[weather][6], ({ })) : ""; }

string query_season() {
    int total, day;
    foreach (mixed *one in seasons)
        total += one[1];
    if (!total)
        return "";
    day = time() / 86400 % total;
    foreach (mixed *one in seasons) {
        if (day < one[1])
            return one[0];
        day -= one[1];
    }
    return "";
}

// the next weather, by the chances of this season
private string draw_weather() {
    string season = query_season();
    int total, at;
    mapping chance = ([ ]);
    foreach (string name in kind_order) {
        chance[name] = member(kinds[name][1], season) ? kinds[name][1][season] : kinds[name][0];
        total += chance[name];
    }
    if (total < 1)
        return weather;
    at = random(total);
    foreach (string name in kind_order) {
        if (at < chance[name])
            return name;
        at -= chance[name];
    }
    return weather;
}

string clock() {
    string out = sprintf("%02d:%02d", query_hour(), query_minute() / 6 * 6);
    // (a game may have no seasons, or no weather)
    foreach (string what in ({ query_phase(), weather, query_season() }))
        if (what && what != "")
            out += ", " + what;
    return out;
}

private void tell_outdoors(string key) {
    foreach (object who in users())
        if (environment(who) && environment(who)->query_prop("outdoors"))
            "/daemon/message_d"->send_tinted(who, key, ({ }), "faint");
}

void tick() {
    mixed *now = phase();
    if (!trusted())
        return;
    call_out("tick", 20);
    if (now[0] != last_phase) {
        if (last_phase && now[3] != "-")
            tell_outdoors(now[3]);
        last_phase = now[0];
        "/daemon/event_d"->emit("phase", 0, last_phase);
    }
    if (time() > weather_until) {
        string was = weather;
        int least = "/daemon/config_d"->get_int("weather_seconds", 900);
        weather = draw_weather();
        weather_until = time() + least + random(least);
        if (weather != was && last_phase) {
            tell_outdoors(kinds[weather][5]);
            "/daemon/event_d"->emit("weather", 0, weather);
        }
    }
}

private mapping pairs(string text) {
    mapping m = ([ ]);
    foreach (string part in explode(text, ",")) {
        string *kv = explode(part, "=");
        if (sizeof(kv) == 2)
            m[kv[0]] = to_int(kv[1]);
    }
    return m;
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/weather.txt")) {
        kinds[f[0]] = ({ to_int(f[1]), pairs(f[2]), explode(f[3], ","), pairs(f[4]), to_int(f[5]), f[6], f[7] });
        kind_order += ({ f[0] });
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/phases.txt"))
        phases += ({ ({ f[0], to_int(f[1]), f[2] == "dark", f[3] }) });
    phases = sort_array(phases, (: $1[1] - $2[1] :));
    foreach (string *f in "/daemon/data_d"->table("/etc/seasons.txt"))
        seasons += ({ ({ f[0], to_int(f[1]) }) });
    day_hours = "/daemon/config_d"->get_int("hours_per_day", 24);
    if (sizeof(kind_order))
        weather = kind_order[0];
    call_out("tick", 1);
}
