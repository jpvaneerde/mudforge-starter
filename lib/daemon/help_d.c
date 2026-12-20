// Help: topics (the files in /help), every command, the classes and their skills, and a search.
//
//   help                 the index, by category          help <topic>     a topic file
//   help <command>       how to use a command            help <class>     a class and its skills
//   help <skill>         one skill                       help search <word>
//   commands             every command, by category
// Skills and socials come from their own tables, so this help can't fall behind them.

// category : ({ topic files })
mapping topics = ([
    "Starting out": ({ "newbie", "basics", "items", "account", "client" }),
    "Fighting":     ({ "combat", "attributes", "magic", "potions", "pvp", "parties", "classes" }),
    "Living there": ({ "world", "shops", "bank", "lockers", "crafting", "market", "housing" }),
    "People":       ({ "social", "channels", "clans" }),
    "Going further": ({ "quests", "progress", "comfort" }),
]);
mapping staff_topics = ([ "Staff": ({ "wizard", "building", "builders", "admin", "modifiers" }) ]);

// command : ({ category, usage, what it does })
mapping commands = ([
    // getting around
    "look":      ({ "Getting around", "look [thing]", "see the room, or something or someone in it (also: l)" }),
    "north":     ({ "Getting around", "north | south | east | west | up | down", "walk that way (n s e w u d)" }),
    "map":       ({ "Getting around", "map", "a small map of the rooms around you; in screen reader mode, the ways out in words" }),
    "scan":      ({ "Getting around", "scan", "who and what is in the rooms next door" }),
    "recall":    ({ "Getting around", "recall", "back to the village square; once every 5 minutes, not while fighting" }),
    "brief":     ({ "Getting around", "brief", "shorter room text as you walk ('look' still shows it all)" }),
    "time":      ({ "Getting around", "time", "the time of day and the weather" }),
    // things
    "get":       ({ "Things", "get <thing> [from <container>]", "pick something up (also: take). Gold goes into your purse" }),
    "drop":      ({ "Things", "drop <thing>", "put something down" }),
    "put":       ({ "Things", "put <thing> in <container>", "put something in a bag or chest" }),
    "give":      ({ "Things", "give <thing> to <someone>", "hand something over" }),
    "inventory": ({ "Things", "inventory", "what you carry and wear, and your gold (also: i)" }),
    "wield":     ({ "Things", "wield <weapon>", "take a weapon in hand; 'unwield' puts it away" }),
    "wear":      ({ "Things", "wear <armour>", "put armour on; 'remove <armour>' takes it off" }),
    "drink":     ({ "Things", "drink <potion>", "drink a potion (each kind has its own wait)" }),
    // fighting
    "kill":      ({ "Fighting", "kill <monster>", "start a fight" }),
    "consider":  ({ "Fighting", "consider <monster>", "your chances, and what it resists or is weak to (also: assess, con)" }),
    "skills":    ({ "Fighting", "skills", "what your class can do, with mana and waits" }),
    "flee":      ({ "Fighting", "flee", "run from a fight through a random exit" }),
    "wimpy":     ({ "Fighting", "wimpy <0-50>", "flee on your own below that much of your health (0 or off: never)" }),
    "rest":      ({ "Fighting", "rest | sleep | stand | wake", "rest recovers twice as fast, sleep three times (four at the inn or at home); being hit wakes you" }),
    "release":   ({ "Fighting", "release", "after falling, wake in the square instead of waiting for help" }),
    "pvp":       ({ "Fighting", "pvp on|off", "whether other players who have it on may fight you" }),
    "class":     ({ "Fighting", "class <name>", "choose your class; 'classes' lists them" }),
    // talking
    "say":       ({ "Talking", "say <text>", "speak to the room" }),
    "tell":      ({ "Talking", "tell <player> <text>", "speak to one player anywhere; 'reply <text>' (or r) answers the last one" }),
    "emote":     ({ "Talking", "emote <text>", "act something out: 'emote looks around' (also: me)" }),
    "socials":   ({ "Talking", "socials", "smile, wave, bow and some 50 more, alone or at someone: 'wave bob'" }),
    "chat":      ({ "Talking", "chat <text> | chat on|off", "the world channel" }),
    "newbie":    ({ "Talking", "newbie <text>", "questions about the game; anyone may answer, staff are marked" }),
    "market":    ({ "Talking", "market <text>", "buying and selling" }),
    "ooc":       ({ "Talking", "ooc <text>", "out of character talk" }),
    "channels":  ({ "Talking", "channels", "which channels you hear; '<channel> on|off' changes one" }),
    "history":   ({ "Talking", "history [channel] [n]", "what was said lately on a channel" }),
    "ignore":    ({ "Talking", "ignore [player]", "stop (or start again) hearing someone: tells, channels, socials, mail" }),
    "who":       ({ "Talking", "who", "who is playing now" }),
    "finger":    ({ "Talking", "finger <player>", "when someone was last seen, their level, class and clan (also: last, seen)" }),
    "mail":      ({ "Talking", "mail | mail read <n> | mail send <player> <text> | mail delete <n|all>", "letters, kept while you are away" }),
    "ask":       ({ "Talking", "ask <someone> [about <topic>]", "what a person of the world knows" }),
    // money and trade
    "list":      ({ "Money", "list | buy <thing> | sell <thing>", "in a shop; your standing with the villagers changes the prices" }),
    "balance":   ({ "Money", "balance | deposit <gold|all> | withdraw <gold|all>", "at the bank; banked gold is safe when you fall" }),
    "transfer":  ({ "Money", "transfer <gold> to <player>", "at the bank, into someone else's account" }),
    "trade":     ({ "Money", "trade <player>, then add/remove/gold/show/accept/cancel", "a safe swap with someone beside you" }),
    "auction":   ({ "Money", "auction | sell <thing> <price> | buy <id> | cancel <id> | mine | collect", "the auction house in the Market Hall" }),
    "store":     ({ "Money", "store <thing> | retrieve <thing> | locker", "your locker at the inn" }),
    "repair":    ({ "Money", "repair <thing>|all | enchant <thing>", "at the smithy" }),
    // making things
    "gather":    ({ "Making", "gather", "pick what grows here" }),
    "craft":     ({ "Making", "craft <recipe> | recipes", "make potions and bags; better with practice" }),
    "professions": ({ "Making", "professions", "your gathering and crafting levels" }),
    // homes and clans
    "house":     ({ "Homes", "house | house buy | house place <thing> | house take <thing>", "your own house, from the Estate Office" }),
    "home":      ({ "Homes", "home | hall", "go to your house, or your clan's hall, from the town" }),
    "allow":     ({ "Homes", "allow <player> | disallow <player> | guests | visit <player or clan>", "guests in your house or hall" }),
    "clan":      ({ "Homes", "clan create|invite|join|leave|deposit|withdraw|hall|info", "clans; 'cc <text>' talks to yours" }),
    "pet":       ({ "Homes", "pet | pet buy <kind> | pet name <name>", "a companion that follows you" }),
    "vanity":    ({ "Homes", "vanity", "titles, name colours and other things to show" }),
    // progress
    "score":     ({ "Progress", "score", "your level, health, experience and more" }),
    "achievements": ({ "Progress", "achievements", "what you have done, and titles it earned" }),
    "top":       ({ "Progress", "top [clans|kills|rich]", "the rankings" }),
    "reputation": ({ "Progress", "reputation", "how the world's groups see you" }),
    "ascend":    ({ "Progress", "ascend", "at the top level, start again for a lasting gift" }),
    "quests":    ({ "Progress", "quests", "your quests and how far along they are" }),
    // settings
    "prompt":    ({ "Settings", "prompt on|off", "health and mana before each input" }),
    "colour":    ({ "Settings", "colour on|off", "colours on or off (also: color)" }),
    "screenreader": ({ "Settings", "screenreader on|off", "no colour or drawings, maps in words; turns on by itself if your client reports a screen reader" }),
    "client":    ({ "Settings", "client", "what your client told the game: window size, terminal, colour support" }),
    "hints":     ({ "Settings", "hints on|off", "short tips for new players" }),
    "open":      ({ "Things", "open|close|lock|unlock <direction>", "work a door; locking needs its key" }),
    "light":     ({ "Things", "light <torch> | douse <torch>", "a lit light shows a dark room to everyone in it" }),
    "eat":       ({ "Things", "eat <food> | drink <drink>", "a little health now and faster healing for a while" }),
    "train":     ({ "Progress", "attributes | train <name>", "Might, Agility, Vigor, Intellect, Spirit; a point to spend each level" }),
    "afk":       ({ "Settings", "afk [reason]", "mark yourself away; any command brings you back" }),
    "report":    ({ "Settings", "report <text>", "tell the staff about a problem or a player" }),
    "account":   ({ "Settings", "account | email <address> | verify | link <provider>", "your sign-in and email" }),
    "quit":      ({ "Settings", "quit", "leave the game (what you carry is left behind: store it first)" }),
]);

// staff commands, shown to wizards
mapping staff = ([
    "goto":      ({ "Building", "goto <room path> | goto <player>", "go somewhere at once (a player: administrator only)" }),
    "dig":       ({ "Building", "dig <direction> <room name>", "make a new room next to this one" }),
    "describe":  ({ "Building", "describe <text> | title <name>", "set this room's description or name" }),
    "medit":     ({ "Building", "medit [new <id> | <id> [<field> <value>] | delete <id>]", "make and change monsters online" }),
    "oedit":     ({ "Building", "oedit [new <id> <type> | <id> [<field> <value>] | delete <id>]", "make and change items online" }),
    "addmob":    ({ "Building", "addmob <path> | additem <path> | unstock <path>", "what this room puts out when it loads" }),
    "undig":     ({ "Building", "undig <direction>", "remove an exit you dug" }),
    "update":    ({ "Building", "update <file> | clone <file> | ed <file> | ls | cat | rm | mkdir", "work with your files" }),
    "qedit":     ({ "Building", "qedit [new <id> | <id> [<field> <value>] | delete <id>]", "make quests online; 'help builders'" }),
    "shedit":    ({ "Building", "shedit open|close|list|add <path>|remove <path>", "turn this room into a shop and stock it" }),
    "redit":     ({ "Building", "redit info|dark|nocombat|nomagic|detail|door|ambient", "set what this room is like, without LPC" }),
    "invis":     ({ "Staff", "invis | vis", "go unseen, or show yourself again" }),
    "where":     ({ "Movement", "where <place>", "which way a city, village or other named place lies and how far, e.g. 'where Northwatch'; people you meet will tell you too if you ask them about it" }),
    "tinkers":   ({ "Staff", "tinkers [move]", "where the two wandering tinker bands are camped; 'move' (administrator) sends them on now" }),
    "wizhall":   ({ "Staff", "wizhall", "go to the Hall of Wizards; the stair up to the office is the administrator's" }),
    "promote":   ({ "Staff", "promote <player> [builder|wizard] | demote <player>", "name or remove a wizard (administrator)" }),
    "advance":   ({ "Staff", "advance <player> <level> | setclass <player> <class>", "raise a player's level or change their class (administrator)" }),
    "resetpw":   ({ "Staff", "resetpw <player>", "give a character or an account a new temporary password (administrator)" }),
    "threat":    ({ "Staff", "threat <monster> | aggro <monster> threat|first|weakest|random|off|default", "see a monster's threat table or change how it picks targets (wizards)" }),
    "lockerof":  ({ "Staff", "lockerof <player>", "look into someone's inn locker (administrator)" }),
    "worldevent": ({ "Staff", "worldevent raid|festival|stop", "start or end a world event (administrator)" }),
    "helper":    ({ "Staff", "helper add|remove|list <player>", "name staff who can look, mute and disconnect (administrator)" }),
    "saveall":   ({ "Staff", "saveall | errors | shutdown", "save everything, read the error log, stop the game (administrator)" }),
    "stat":      ({ "Staff", "stat <player>", "everything about a player" }),
    "summon":    ({ "Staff", "summon <player>", "call a player to you (administrator)" }),
    "announce":  ({ "Staff", "announce <text>", "a message to everyone" }),
    "disconnect": ({ "Staff", "disconnect <player> [why]", "end someone's connection" }),
    "mute":      ({ "Staff", "mute <player> <hours> | unmute <player> | mutes", "silence someone on the channels and mail" }),
    "ban":       ({ "Staff", "ban <name> [days] [why] | unban | bans | banip | unbanip | ipbans", "keep someone out (administrator)" }),
    "reports":   ({ "Staff", "reports [clear]", "what players reported" }),
    "audit":     ({ "Staff", "audit", "the administrators' log" }),
    "economy":   ({ "Staff", "economy | setgold | giveitem | takeitem", "gold in the game, and fixing mistakes (administrator)" }),
]);

int is_command(string word) { return commands[word] || staff[word] ? 1 : 0; }

private string entry(mixed *e) { return e[1] + "\n    " + e[2] + "\n"; }

private string topic_file(string topic) {
    if (!sizeof(regexp(({ topic }), "^[a-z]{2,20}$")))
        return 0;
    return read_file("/help/" + topic + ".txt");
}

// the skill table and classes live in /std/skills; a copy of it is asked
private object skills() { return find_object("/std/skills") || load_object("/std/skills"); }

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
                out += sprintf("  level %2d  %-10s %2d mana, %2d s   %s\n", all[skill][1], skill, all[skill][2], all[skill][3], all[skill][4]);
    return out + "Choose with 'class " + id + "'.\n";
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
    return sprintf("%s: %s.\nFor: %s, from level %d. Costs %d mana; then wait %d seconds.\n", id, all[id][4], implode(all[id][0], ", "), all[id][1], all[id][2], all[id][3]);
}

private string index(int wizard) {
    string out = "Help topics ('help <topic>'):\n";
    mapping all = wizard ? topics + staff_topics : topics;
    foreach (string cat in ({ "Starting out", "Fighting", "Living there", "People", "Going further", "Staff" }))
        if (all[cat])
            out += sprintf("  %-14s %s\n", cat, implode(all[cat], ", "));
    return out + "Also: 'help <command>' (help kill), 'help <class>' (help mage), 'help <skill>' (help fireball),\n" +
        "'help search <word>', and 'commands' for every command. New here? 'help newbie'.\n";
}

private string search(string word, int wizard) {
    string out = "";
    int n;
    word = lower_case(word);
    foreach (string c in sort_array(keys(commands), 1))
        if (strsrch(c, word) >= 0 || strsrch(lower_case(commands[c][2]), word) >= 0) {
            out += sprintf("  command %-12s %s\n", c, commands[c][2]);
            n++;
        }
    if (wizard)
        foreach (string c in sort_array(keys(staff), 1))
            if (strsrch(c, word) >= 0 || strsrch(lower_case(staff[c][2]), word) >= 0)
                out += sprintf("  command %-12s %s\n", c, staff[c][2]);
    foreach (string cat in keys(topics) + (wizard ? keys(staff_topics) : ({ })))
        foreach (string t in (topics[cat] || staff_topics[cat]))
            if (t != "classes" && topic_file(t) && strsrch(lower_case(topic_file(t)), word) >= 0)
                out += "  topic   " + t + "\n";
    return out == "" ? "Nothing about '" + word + "'.\n" : "Help about '" + word + "':\n" + out;
}

string help(object who, string arg) {
    int wizard = objectp(who) && who->is_wizard();
    string text, word;
    if (!arg || arg == "")
        return index(wizard);
    arg = lower_case(arg);
    if (sscanf(arg, "search %s", word) == 1)
        return search(word, wizard);
    if (arg == "races") {
        text = "";
        foreach (string r in keys("/daemon/class_d"->query_races()))
            text += race_help(r) + "\n";
        return text + "Choose with 'race <name>', once. 'classes' shows which paths your people follow.\n";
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
    if (commands[arg])
        return entry(commands[arg]) + "See also: 'help " + lower_case(explode(commands[arg][0], " ")[0]) + "' topics in 'help'.\n";
    if (wizard && staff[arg])
        return entry(staff[arg]);
    foreach (string c in keys(commands))
        if (member(explode(replace_string(commands[c][1], "|", " "), " "), arg) >= 0)
            return entry(commands[c]);
    if ((text = topic_file(arg)) && (wizard || member(({ "wizard", "building", "builders", "admin", "modifiers" }), arg) < 0))
        return text;
    return "No help on '" + arg + "'. Try 'help search " + arg + "', or 'help' for the index.\n";
}

string list_commands(object who) {
    mapping by = ([ ]);
    string out = "";
    mapping all = who->is_wizard() ? commands + staff : commands;
    foreach (string c in keys(all))
        by[all[c][0]] = (by[all[c][0]] || ({ })) + ({ c });
    foreach (string cat in ({ "Getting around", "Things", "Fighting", "Talking", "Money", "Making", "Homes", "Progress", "Settings", "Building", "Staff" }))
        if (by[cat])
            out += sprintf("%-15s %s\n", cat, implode(sort_array(by[cat], 1), " "));
    return out + "Plus your class's skills ('skills') and the socials ('socials'). 'help <command>' explains one.\n";
}
