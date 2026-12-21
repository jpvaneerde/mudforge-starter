// Resting, sitting and sleeping. Inherited by the player.

string name;

// ---------- resting and sleeping ----------
private int rest_cmd(string arg) {
    string verb = query_verb();
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (verb == "stand" || verb == "wake") {
        if (position == "standing")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_up", ({  })) + "\n");
        write(position == "sleeping" ? "You wake and get up.\n" : "You get up.\n");
        say(capitalize(name) + " gets up.\n");
        position = "standing";
        return 1;
    }
    if (attacker && environment(attacker) == environment())
        return notify_fail("/daemon/message_d"->text("player_not_while_you_are", ({  })) + "\n");
    if (verb == "rest") {
        if (position == "resting")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_resting", ({  })) + "\n");
        position = "resting";
        write("/daemon/message_d"->text("player_you_sit_down_and", ({  })) + "\n");
        say(capitalize(name) + " sits down to rest.\n");
        return 1;
    }
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("player_you_are_already_asleep", ({  })) + "\n");
    position = "sleeping";
    write("You lie down and fall asleep. You recover " + (environment()->query_prop("inn") || environment()->is_home() ? "four" : "three") +
        " times as fast, but anything that finds you catches you off guard. 'wake' gets you up.\n");
    say(capitalize(name) + " lies down and falls asleep.\n");
    set_heart_beat(1);
    return 1;
}

private int wimpy_cmd(string arg) {
    int n;
    if (!arg) {
        write(wimpy ? "You flee on your own below " + wimpy + "% of your health.\n" : "Wimpy is off: you fight to the end. 'wimpy <percent>' (up to 50) changes it.\n");
        return 1;
    }
    if (arg == "off")
        n = 0;
    else if (sscanf(arg, "%d", n) != 1 || n < 0 || n > 50)
        return notify_fail("/daemon/message_d"->text("player_usage_wimpy_or_wimpy", ({  })) + "\n");
    wimpy = n;
    write(n ? "You will flee on your own below " + n + "% of your health (once every 10 seconds).\n" : "Wimpy off.\n");
    return 1;
}

