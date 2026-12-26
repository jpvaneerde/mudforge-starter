// Someone who waits on a square of the overland map with work to give out. See /daemon/map_d (givers.txt).
inherit "std/foe";

string *jobs = ({ });

void configure(string title, string word, string text, string *quests, int level) {
    setup(title, word, level);
    set_long(text);
    set_ids(({ word, title[strsrch(title, " ") + 1..strlen(title) - 1] }));
    jobs = quests;
    add_topic("work|job|jobs|quest|quests|help|task|trouble|news", "@work_talk");
    set_topic_default("/daemon/message_d"->text("wayfarer_they_shrug_ask_me", ({ })));
}

string *query_work() { return jobs; }
string work_talk(object who) {
    string state;
    int open;
    foreach (string id in jobs) {
        state = "/daemon/system_d"->first("query_state", ({ who, id }));
        if (state == "none") {
            if (!"/daemon/system_d"->first("start", ({ who, id })))
                return "/daemon/message_d"->text("wayfarer_i_have_work_but", ({ }));
            return "/daemon/message_d"->text("wayfarer_since_you_ask_yes", ({ }));
        }
        if (state == "active")
            return "/daemon/message_d"->text("wayfarer_finish_what_i_asked", ({ }));
        open += 1;
    }
    return "/daemon/message_d"->text("wayfarer_you_have_done_all", ({ }));
}
