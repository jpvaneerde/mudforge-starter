// Someone who waits on a square of the overland map with work to give out. See /daemon/map_d (givers.txt).
inherit "std/foe";

string *jobs = ({ });

void configure(string title, string word, string text, string *quests, int level) {
    setup(title, word, level);
    set_long(text);
    set_ids(({ word, title[strsrch(title, " ") + 1..strlen(title) - 1] }));
    jobs = quests;
    add_topic("work|job|jobs|quest|quests|help|task|trouble|news", "@work_talk");
    set_topic_default("They shrug. \"Ask me about work, if you are looking for some.\"");
}

string work_talk(object who) {
    string state;
    int open;
    foreach (string id in jobs) {
        state = "/daemon/system_d"->ask("quest_d", "query_state", ({ who, id }));
        if (state == "none") {
            if (!"/daemon/system_d"->ask("quest_d", "start", ({ who, id })))
                return "I have work, but not for someone I don't trust yet. Earn the goodwill of my people first.";
            return "Since you ask: yes. Your quest log has the details.";
        }
        if (state == "active")
            return "Finish what I asked first. 'quests' will remind you.";
        open += 1;
    }
    return "You have done all I asked, and I thank you. Come back some day; there is always more trouble.";
}
