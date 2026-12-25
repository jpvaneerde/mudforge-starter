// Resting, sitting and sleeping. Inherited by the player.

string name;

// ---------- resting and sleeping ----------
private int rest_cmd(string arg) {
    string verb = query_verb(), no;
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (verb == "stand" || verb == "wake") {
        if (position == "standing")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_up", ({  })) + "\n");
        write(position == "sleeping" ? "/daemon/message_d"->text("resting_you_wake_and_get", ({ })) + "\n" : "/daemon/message_d"->text("resting_you_get_up", ({ })) + "\n");
        "/daemon/message_d"->say("resting_gets_up", ({ capitalize(name) }));
        no = position == "sleeping" ? "wake" : "stand";
        position = "standing";
        "/daemon/event_d"->emit(no, environment(), this_object());
        return 1;
    }
    if (attacker && environment(attacker) == environment())
        return notify_fail("/daemon/message_d"->text("player_not_while_you_are", ({  })) + "\n");
    if (verb == "rest") {
        if (position == "resting")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_resting", ({  })) + "\n");
        if ((no = "/daemon/event_d"->may("rest", this_object())))
            return notify_fail(no);
        position = "resting";
        write("/daemon/message_d"->text("player_you_sit_down_and", ({  })) + "\n");
        "/daemon/message_d"->say("resting_sits_down_to_rest", ({ capitalize(name) }));
        "/daemon/event_d"->emit("rest", environment(), this_object());
        return 1;
    }
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("player_you_are_already_asleep", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("sleep", this_object())))
        return notify_fail(no);
    position = "sleeping";
    write("/daemon/message_d"->text("resting_you_lie_down_and", ({ (environment()->query_prop("inn") || environment()->is_home() ? "four" : "three") })) + "\n");
    "/daemon/message_d"->say("resting_lies_down_and_falls", ({ capitalize(name) }));
    set_heart_beat(1);
    "/daemon/event_d"->emit("sleep", environment(), this_object());
    return 1;
}

private int wimpy_cmd(string arg) {
    int n;
    if (!arg) {
        write(wimpy ? "/daemon/message_d"->text("resting_you_flee_on_your", ({ wimpy })) + "\n" : "/daemon/message_d"->text("resting_wimpy_is_off_you", ({ "/obj/rules"->tune("wimpy_most", 50) })) + "\n");
        return 1;
    }
    if (arg == "off")
        n = 0;
    else if (sscanf(arg, "%d", n) != 1 || n < 0 || n > "/obj/rules"->tune("wimpy_most", 50))
        return notify_fail("/daemon/message_d"->text("player_usage_wimpy_or_wimpy", ({ "/obj/rules"->tune("wimpy_most", 50) })) + "\n");
    wimpy = n;
    write(n ? "/daemon/message_d"->text("resting_you_will_flee_on", ({ n, skill_table()["flee"] && skill_table()["flee"][3] > 0 ? skill_table()["flee"][3] : "" })) + "\n" : "/daemon/message_d"->text("resting_wimpy_off", ({ })) + "\n");
    return 1;
}

