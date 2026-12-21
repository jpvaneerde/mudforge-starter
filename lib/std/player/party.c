// Parties and following. Inherited by the player.
inherit "std/player/social";

nosave object following;

// ---------- parties ----------

private int invite_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_invite_whom", ({  })) + "\n");
    write("/obj/party"->invite(lower_case(who)));
    return 1;
}

private int join_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_join_whom", ({  })) + "\n");
    write("/obj/party"->join(lower_case(who)));
    return 1;
}

private int kick_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_kick_whom", ({  })) + "\n");
    write("/obj/party"->kick(lower_case(who)));
    return 1;
}

private int party_leave(string arg) {
    if (!"/obj/party"->query_leader(name))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in", ({  })) + "\n");
    following = 0;
    "/obj/party"->leave_party();
    write("/daemon/message_d"->text("player_you_leave_the_party", ({  })) + "\n");
    return 1;
}

private int party_cmd(string arg) {
    object *group = "/obj/party"->members_of(name);
    if (!sizeof(group))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in2", ({  })) + "\n");
    foreach (object who in group) {
        string mark = "/obj/party"->query_leader(name) == who->query_name() ? " (leader)" : "";
        string where = who->query_hp() > 0 ? environment(who)->short() : "fallen";
        write(sprintf("  %s%s: level %d %s, health %d/%d, mana %d/%d, %s\n", capitalize(who->query_name()), mark,
                      who->query_level(), who->class_name(who->query_profession()),
                      who->query_hp(), who->query_max_hp(), who->query_mana(), who->query_max_mana(), where));
    }
    return 1;
}

private int party_say(string text) {
    object *group = "/obj/party"->members_of(name);
    if (hushed())
        return 1;
    if (!sizeof(group))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in", ({  })) + "\n");
    if (!text)
        return notify_fail("/daemon/message_d"->text("player_say_what", ({  })) + "\n");
    foreach (object who in group)
        "/daemon/message_d"->send(who, "player_party_says", ({ capitalize(name), text }));
    return 1;
}

private int follow_cmd(string who) {
    object target;
    if (!who) {
        following = 0;
        write("/daemon/message_d"->text("player_you_stop_following", ({  })) + "\n");
        return 1;
    }
    target = present(lower_case(who), environment());
    if (!target || target == this_object() || !interactive(target))
        return notify_fail("/daemon/message_d"->text("player_they_are_not_here", ({  })) + "\n");
    if (member("/obj/party"->members_of(name), target) < 0)
        return notify_fail("/daemon/message_d"->text("player_you_can_only_follow", ({  })) + "\n");
    following = target;
    write("/daemon/message_d"->text("player_you_now_follow", ({ capitalize(target->query_name()) })) + "\n");
    tell_object(target, "/daemon/message_d"->text("player_starts_following_you", ({ capitalize(name) })) + "\n");
    return 1;
}

