// The world's clock. A game hour is 2 real minutes (seconds_per_hour in /etc/game.txt), so a game day lasts 48 minutes.
// Phases are dawn (5-7), day, dusk (18-20) and night; the weather changes now and then.
// Players outdoors are told when the phase changes. Other objects can listen for the events
// "phase" and "weather" with "/daemon/event_d"->listen("phase", this_object()) and define
// on_phase(name) or on_weather(name).

string *conditions = ({ "clear" });   // the weather chances, from /etc/game.txt
nosave string weather = "clear";
nosave string last_phase;
nosave int weather_until;

nosave int hour_secs;
int hour_len() {
    if (!hour_secs)
        hour_secs = "/daemon/config_d"->get_int("seconds_per_hour", 120);
    return hour_secs;
}
int query_hour() { return (time() / hour_len()) % 24; }
int query_minute() { return (time() % hour_len()) * 60 / hour_len(); }

string query_phase() {
    int h = query_hour();
    if (h >= 5 && h < 7)
        return "dawn";
    if (h >= 7 && h < 18)
        return "day";
    if (h >= 18 && h < 20)
        return "dusk";
    return "night";
}

string query_weather() { return weather; }
int is_dark() { return query_phase() == "night"; }

string query_season() {
    return ({ "winter", "spring", "summer", "autumn" })[(time() / 86400 / 7) % 4];
}

string clock() {
    return sprintf("%02d:%02d, %s, %s, %s", query_hour(), query_minute() / 6 * 6, query_phase(), weather, query_season());
}

private void tell_outdoors(string text) {
    foreach (object who in users())
        if (environment(who) && environment(who)->query_prop("outdoors"))
            tell_object(who, "/daemon/message_d"->tint(text, "faint") + "\n");
}

void tick() {
    string phase = query_phase();
    if (!trusted())
        return;
    call_out("tick", 20);
    if (phase != last_phase) {
        mapping words = ([ "dawn": "The sky grows pale in the east.", "day": "The sun climbs high.",
                           "dusk": "The light fades toward evening.", "night": "Night falls." ]);
        if (last_phase)
            tell_outdoors(words[phase]);
        last_phase = phase;
        "/daemon/event_d"->emit("phase", 0, phase);
    }
    if (time() > weather_until) {
        string was = weather;
        weather = conditions[random(sizeof(conditions))];
        weather_until = time() + 900 + random(900);
        if (weather != was && last_phase) {
            tell_outdoors(([ "clear": "The clouds part.", "cloudy": "Clouds roll in.", "rain": "Rain begins to fall.",
                             "fog": "A thick fog settles.", "storm": "A storm breaks overhead." ])[weather]);
            "/daemon/event_d"->emit("weather", 0, weather);
        }
    }
}

void create() {
    string *w = "/daemon/config_d"->get_list("weather");
    if (sizeof(w))
        conditions = w;
    call_out("tick", 1);
}
