// A tutorial room: peaceful, with a voice that says what to try here.
inherit "std/room";

string lesson;

void set_lesson(string text) { lesson = text; }     // {cmd:look} in it is the word this game uses for that command

void create() {
    set_prop("no_combat", 1);
    set_prop("tutorial", 1);
}

void init() {
    add_action("skip", "skip");
    if (this_player() && this_player()->is_player() && lesson)
        call_out("teach", 1, this_player());
}

void teach(object who) {
    if (who && environment(who) == this_object())
        "/daemon/message_d"->send(who, "tutorial_guide", ({ "/daemon/message_d"->command_words(lesson) }));
}

// leave the tutorial at once, for those who know their way around
int skip(string arg) {
    tell_object(this_player(), "/daemon/message_d"->text("tutorial_you_leave_the_tutorial_help", ({  })) + "\n");
    this_player()->tutorial_done(0);
    return 1;
}
