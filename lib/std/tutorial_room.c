// A tutorial room: peaceful, with a voice that says what to try here.
inherit "std/room";

string lesson;

void set_lesson(string text) { lesson = text; }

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
        tell_object(who, style("Guide: " + lesson, "bold cyan") + "\n");
}

// leave the tutorial at once, for those who know their way around
int skip(string arg) {
    tell_object(this_player(), "You leave the tutorial. 'help newbie' has the short version of everything.\n");
    this_player()->tutorial_done(0);
    return 1;
}
