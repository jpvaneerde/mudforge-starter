// Help: topics (the files in /help), every command, the classes and their skills, and a search.
//
//   help                 the index, by category          help <topic>     a topic file
//   help <command>       how to use a command            help <class>     a class and its skills
//   help <skill>         one skill                       help search <word>
//   commands             every command, by category
// Skills and socials come from their own tables, so this help can't fall behind them.

// category : ({ topic files }), from /etc/help_topics.txt
mapping topics = ([ ]);
mapping staff_topics = ([ ]);


// command : ({ category, usage, what it does }), from /etc/help_commands.txt
mapping commands = ([ ]);

// staff commands, shown to wizards
mapping staff = ([ ]);

private void load_help() {
    foreach (string *f in "/daemon/data_d"->table("/etc/help_commands.txt")) {
        if (sizeof(f) > 4 && f[4] == "staff")
            staff[f[0]] = ({ f[1], f[2], f[3] });
        else
            commands[f[0]] = ({ f[1], f[2], f[3] });
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/help_topics.txt")) {
        if (sizeof(f) > 2 && f[2] == "staff")
            staff_topics[f[0]] = (staff_topics[f[0]] || ({ })) + explode(f[1], ",");
        else
            topics[f[0]] = (topics[f[0]] || ({ })) + explode(f[1], ",");
    }
}

void create() { load_help(); }

int is_command(string word) { return commands[word] || staff[word] ? 1 : 0; }

// the help text of a command, under the words this game uses for it
private string entry(string name, mixed *e) {
    string usage = e[1], word = "/daemon/command_d"->word(name);
    string *also = "/daemon/command_d"->aliases(name);
    if (word != name) {
        string *parts = explode(usage, " ");
        for (int i = 0; i < sizeof(parts); i += 1)
            if (parts[i] == name)
                parts[i] = word;
        usage = implode(parts, " ");
    }
    return usage + "\n    " + replace_string(e[2], "{coin}", "/daemon/money_d"->word()) + (sizeof(also) ? " (also: " + implode(also, ", ") + ")" : "") + "\n";
}

// the skill table and classes live in /std/skills; a copy of it is asked
private object skills() { return find_object("/std/skills") || load_object("/std/skills"); }

// is this command switched off, or removed in commands.txt?
private int off(string verb) {
    mixed *row = "/daemon/command_d"->row(verb);
    // no row: it has been deleted from commands.txt, unless it is a direction or a skill, which have tables of their own
    if (!row)
        return verb != "north" && !skills()->query_skill_table()[verb];
    return "/daemon/command_d"->word(verb) == "-" || row[3] != "" && !"/daemon/config_d"->feature(row[3]);
}

// is this help topic about a system that is switched off?
private int off_topic(string topic) {
    mixed systems = ([ "bank": ({ "bank" }), "crafting": ({ "crafting" }), "housing": ({ "housing" }), "clans": ({ "clans" }),
                       "quests": ({ "quests" }), "market": ({ "trade", "auction", "mail" }) ])[topic];
    if (!systems)
        return 0;
    foreach (string system in systems)
        if ("/daemon/config_d"->feature(system))
            return 0;
    return 1;
}

// {coin} in a help file is what the game calls money
private string money_words(string text) { return replace_string(text, "{coin}", "/daemon/money_d"->word()); }

// {directions}, {attributes} and {hands} in a topic file follow the data files
private string filled(string text) {
    string *ways = "/daemon/direction_d"->query_names();
    string list = "";
    foreach (string a in "/daemon/body_d"->query_attributes())
        list += sprintf("  %-10s %s\n", capitalize(a), "/daemon/body_d"->note(a));
    text = money_words(text);
    text = replace_string(text, "{directions}", implode(ways, " "));
    text = replace_string(text, "{attributes}\n", list);
    return replace_string(text, "{hands}", "" + "/daemon/body_d"->query_hands());
}

private string topic_file(string topic) {
    string text;
    if (!sizeof(regexp(({ topic }), "^[a-z]{2,20}$")) || off_topic(topic))
        return 0;
    text = read_file("/help/" + topic + ".txt");
    foreach (string dir in "/daemon/system_d"->folders())
        text = text || read_file(dir + "help/" + topic + ".txt");
    return text ? filled(text) : 0;
}


private string class_help(string id) {
    object probe = skills();
    mapping all, info;
    string out;
    int lvl;
    info = probe->query_professions();
    all = probe->query_skill_table();
    if (!info || !info[id])
        return 0;
    out = info[id][5] + ": " + info[id][4] + ".\n" + sprintf("Health %d + %d a level, mana %d + %d a level.\nSkills:\n", info[id][0], info[id][1], info[id][2], info[id][3]);
    for (lvl = 1; lvl <= "/obj/rules"->query_max_level(); lvl++)
        foreach (string skill in sort_array(keys(all), 1))
            if (all[skill][1] == lvl && member(all[skill][0], id) >= 0)
                out += sprintf("  level %2d  %-10s %2d %s, %2d s   %s\n", all[skill][1], skill, all[skill][2], "/daemon/pool_d"->query_name(all[skill][5]), all[skill][3], all[skill][4]);
    return "/daemon/message_d"->text("help_choose_with_class", ({ out, id })) + "\n";
}

private string race_help(string id) {
    mapping all = skills()->query_races();
    string *names = ({ });
    if (!all || !all[id])
        return 0;
    foreach (string c in all[id][4])
        names += ({ skills()->class_name(c) });
    return all[id][5] + ": " + all[id][2] + ".\nHealth " + (all[id][0] >= 0 ? "+" : "") + all[id][0] + "%, mana " + (all[id][1] >= 0 ? "+" : "") + all[id][1] + "%.\nClasses: " + implode(names, ", ") + ".\n";
}

private string skill_help(string id) {
    mapping all = skills()->query_skill_table();
    if (!all || !all[id])
        return 0;
    return sprintf("%s: %s.\nFor: %s, from level %d. Costs %d %s; then wait %d seconds.\n", id, all[id][4], implode(all[id][0], ", "), all[id][1], all[id][2], "/daemon/pool_d"->query_name(all[id][5]), all[id][3]);
}

private string index(int wizard) {
    string out = "Help topics ('help <topic>'):\n";
    mapping all = wizard ? topics + staff_topics : topics;
    foreach (string cat in ({ "Starting out", "Fighting", "Living there", "People", "Going further", "Staff" }))
        if (all[cat]) {
            string *shown = ({ });
            foreach (string t in all[cat])
                if (!off_topic(t))
                    shown += ({ t });
            out += sprintf("  %-14s %s\n", cat, implode(shown, ", "));
        }
    return out + "Also: 'help <command>' (help kill), 'help <class>' (help mage), 'help <skill>' (help fireball),\n" +
        "'help search <word>', and 'commands' for every command. New here? 'help newbie'.\n";
}

private string search(string word, int wizard) {
    string out = "";
    int n;
    word = lower_case(word);
    foreach (string c in sort_array(keys(commands), 1))
        if (!off(c) && (strsrch(c, word) >= 0 || strsrch(lower_case(commands[c][2]), word) >= 0)) {
            out += sprintf("  command %-12s %s\n", "/daemon/command_d"->word(c), commands[c][2]);
            n++;
        }
    if (wizard)
        foreach (string c in sort_array(keys(staff), 1))
            if (!off(c) && (strsrch(c, word) >= 0 || strsrch(lower_case(staff[c][2]), word) >= 0))
                out += sprintf("  command %-12s %s\n", "/daemon/command_d"->word(c), staff[c][2]);
    foreach (string cat in keys(topics) + (wizard ? keys(staff_topics) : ({ })))
        foreach (string t in (topics[cat] || staff_topics[cat]))
            if (t != "classes" && topic_file(t) && strsrch(lower_case(topic_file(t)), word) >= 0)
                out += "  topic   " + t + "\n";
    return out == "" ? "Nothing about '" + word + "'.\n" : "Help about '" + word + "':\n" + out;
}

string help(object who, string arg) {
    int wizard = objectp(who) && who->is_wizard();
    string text, word, name;
    if (!arg || arg == "")
        return index(wizard);
    arg = lower_case(arg);
    if (sscanf(arg, "search %s", word) == 1)
        return search(word, wizard);
    if (arg == "races") {
        text = "";
        foreach (string r in keys("/daemon/class_d"->query_races()))
            text += race_help(r) + "\n";
        return "/daemon/message_d"->text("help_choose_with_race_name_once", ({ text })) + "\n";
    }
    if (arg == "classes") {
        text = "";
        foreach (string c in "/daemon/class_d"->query_class_ids())
            text += class_help(c) + "\n";
        return text;
    }
    if ((text = class_help(skills()->class_id(arg))) || (text = race_help(skills()->class_id(arg))) || (text = skill_help(arg)))
        return text;
    if (arg == "socials")
        return "/daemon/social_d"->list();
    name = "/daemon/command_d"->canonical(arg);
    if (commands[name] && !off(name))
        return "/daemon/message_d"->text("help_see_also_help_topics_in", ({ entry(name, commands[name]), lower_case(explode(commands[name][0], " ")[0]) })) + "\n";
    if (wizard && staff[name] && !off(name))
        return entry(name, staff[name]);
    if ((text = topic_file(arg)) && (wizard || member(({ "wizard", "building", "builders", "admin", "modifiers" }), arg) < 0))
        return text;
    foreach (string c in keys(commands))
        if (!off(c) && member(explode(replace_string(commands[c][1], "|", " "), " "), arg) >= 0)
            return entry(c, commands[c]);
    return "/daemon/message_d"->text("help_no_help_on_try_help", ({ arg, arg })) + "\n";
}

string list_commands(object who) {
    mapping by = ([ ]);
    string out = "";
    mapping all = who->is_wizard() ? commands + staff : commands;
    foreach (string c in keys(all)) {
        string shown = "/daemon/command_d"->word(c);
        if (off(c))
            continue;
        // the list names one direction: use one of the game's own
        if (c == "north" && !"/daemon/direction_d"->opposite(c))
            shown = "/daemon/direction_d"->query_names()[0];
        by[all[c][0]] = (by[all[c][0]] || ({ })) + ({ shown });
    }
    foreach (string cat in ({ "Getting around", "Things", "Fighting", "Talking", "Money", "Making", "Homes", "Progress", "Settings", "Building", "Staff" }))
        if (by[cat])
            out += sprintf("%-15s %s\n", cat, implode(sort_array(by[cat], 1), " "));
    return "/daemon/message_d"->text("help_plus_your_class_s_skills", ({ out })) + "\n";
}
