// Socials: smile, wave, bow... alone or at someone here. Plus emote, for anything else.
//   <social> [player or monster here]      emote <text>      socials
// In the messages %n is who does it and %t whom it is done to.

mapping socials = ([
    // name : ({ alone to you, alone to the room, to you, to them, to the room })
    "smile":   ({ "You smile.", "%n smiles.", "You smile at %t.", "%n smiles at you.", "%n smiles at %t." }),
    "grin":    ({ "You grin.", "%n grins.", "You grin at %t.", "%n grins at you.", "%n grins at %t." }),
    "laugh":   ({ "You laugh.", "%n laughs.", "You laugh at %t.", "%n laughs at you.", "%n laughs at %t." }),
    "giggle":  ({ "You giggle.", "%n giggles.", "You giggle at %t.", "%n giggles at you.", "%n giggles at %t." }),
    "chuckle": ({ "You chuckle.", "%n chuckles.", "You chuckle at %t.", "%n chuckles at you.", "%n chuckles at %t." }),
    "wave":    ({ "You wave.", "%n waves.", "You wave to %t.", "%n waves to you.", "%n waves to %t." }),
    "bow":     ({ "You bow.", "%n bows.", "You bow before %t.", "%n bows before you.", "%n bows before %t." }),
    "curtsey": ({ "You curtsey.", "%n curtseys.", "You curtsey to %t.", "%n curtseys to you.", "%n curtseys to %t." }),
    "nod":     ({ "You nod.", "%n nods.", "You nod at %t.", "%n nods at you.", "%n nods at %t." }),
    "shake":   ({ "You shake your head.", "%n shakes their head.", "You shake hands with %t.", "%n shakes your hand.", "%n shakes hands with %t." }),
    "shrug":   ({ "You shrug.", "%n shrugs.", "You shrug at %t.", "%n shrugs at you.", "%n shrugs at %t." }),
    "sigh":    ({ "You sigh.", "%n sighs.", "You sigh at %t.", "%n sighs at you.", "%n sighs at %t." }),
    "cheer":   ({ "You cheer!", "%n cheers!", "You cheer for %t!", "%n cheers for you!", "%n cheers for %t!" }),
    "clap":    ({ "You clap.", "%n claps.", "You applaud %t.", "%n applauds you.", "%n applauds %t." }),
    "hug":     ({ "Hug whom?", 0, "You hug %t.", "%n hugs you.", "%n hugs %t." }),
    "poke":    ({ "Poke whom?", 0, "You poke %t.", "%n pokes you.", "%n pokes %t." }),
    "pat":     ({ "Pat whom?", 0, "You pat %t on the back.", "%n pats you on the back.", "%n pats %t on the back." }),
    "thank":   ({ "Thank whom?", 0, "You thank %t.", "%n thanks you.", "%n thanks %t." }),
    "greet":   ({ "You greet everyone.", "%n greets everyone.", "You greet %t.", "%n greets you.", "%n greets %t." }),
    "salute":  ({ "You salute.", "%n salutes.", "You salute %t.", "%n salutes you.", "%n salutes %t." }),
    "wink":    ({ "You wink.", "%n winks.", "You wink at %t.", "%n winks at you.", "%n winks at %t." }),
    "frown":   ({ "You frown.", "%n frowns.", "You frown at %t.", "%n frowns at you.", "%n frowns at %t." }),
    "glare":   ({ "You glare around.", "%n glares around.", "You glare at %t.", "%n glares at you.", "%n glares at %t." }),
    "grumble": ({ "You grumble.", "%n grumbles.", "You grumble at %t.", "%n grumbles at you.", "%n grumbles at %t." }),
    "cry":     ({ "You burst into tears.", "%n bursts into tears.", "You cry on %t's shoulder.", "%n cries on your shoulder.", "%n cries on %t's shoulder." }),
    "comfort": ({ "Comfort whom?", 0, "You comfort %t.", "%n comforts you.", "%n comforts %t." }),
    "dance":   ({ "You dance a little jig.", "%n dances a little jig.", "You dance with %t.", "%n dances with you.", "%n dances with %t." }),
    "bounce":  ({ "You bounce around.", "%n bounces around.", "You bounce around %t.", "%n bounces around you.", "%n bounces around %t." }),
    "yawn":    ({ "You yawn.", "%n yawns.", "You yawn at %t.", "%n yawns at you.", "%n yawns at %t." }),
    "think":   ({ "You think hard.", "%n thinks hard.", "You think about %t.", "%n thinks about you.", "%n thinks about %t." }),
    "ponder":  ({ "You ponder.", "%n ponders.", "You ponder %t.", "%n ponders you.", "%n ponders %t." }),
    "blush":   ({ "You blush.", "%n blushes.", "You blush at %t.", "%n blushes at you.", "%n blushes at %t." }),
    "facepalm":({ "You put your face in your palm.", "%n puts their face in their palm.", "You facepalm at %t.", "%n facepalms at you.", "%n facepalms at %t." }),
    "flex":    ({ "You flex.", "%n flexes.", "You flex at %t.", "%n flexes at you.", "%n flexes at %t." }),
    "kneel":   ({ "You kneel.", "%n kneels.", "You kneel before %t.", "%n kneels before you.", "%n kneels before %t." }),
    "point":   ({ "You point.", "%n points.", "You point at %t.", "%n points at you.", "%n points at %t." }),
    "beckon":  ({ "You beckon.", "%n beckons.", "You beckon %t.", "%n beckons you.", "%n beckons %t." }),
    "highfive":({ "High five whom?", 0, "You high five %t.", "%n high fives you.", "%n high fives %t." }),
    "tickle":  ({ "Tickle whom?", 0, "You tickle %t.", "%n tickles you.", "%n tickles %t." }),
    "snicker": ({ "You snicker.", "%n snickers.", "You snicker at %t.", "%n snickers at you.", "%n snickers at %t." }),
    "gasp":    ({ "You gasp!", "%n gasps!", "You gasp at %t!", "%n gasps at you!", "%n gasps at %t!" }),
    "groan":   ({ "You groan.", "%n groans.", "You groan at %t.", "%n groans at you.", "%n groans at %t." }),
    "hmm":     ({ "You hmm.", "%n hmms.", "You hmm at %t.", "%n hmms at you.", "%n hmms at %t." }),
    "cackle":  ({ "You cackle gleefully.", "%n cackles gleefully.", "You cackle at %t.", "%n cackles at you.", "%n cackles at %t." }),
    "sulk":    ({ "You sulk.", "%n sulks.", "You sulk at %t.", "%n sulks at you.", "%n sulks at %t." }),
    "stretch": ({ "You stretch.", "%n stretches.", "You stretch at %t.", "%n stretches at you.", "%n stretches at %t." }),
    "welcome": ({ "You welcome everyone.", "%n welcomes everyone.", "You welcome %t.", "%n welcomes you.", "%n welcomes %t." }),
    "bye":     ({ "You wave goodbye.", "%n waves goodbye.", "You say goodbye to %t.", "%n says goodbye to you.", "%n says goodbye to %t." }),
    "applaud": ({ "You applaud.", "%n applauds.", "You applaud %t.", "%n applauds you.", "%n applauds %t." }),
    "sneeze":  ({ "You sneeze.", "%n sneezes.", "You sneeze on %t. Gross.", "%n sneezes on you. Gross.", "%n sneezes on %t." }),
]);

mapping ignoring = ([ ]);   // player : ({ names they ignore })

void create() { ignoring = store_load("social.ignoring"); }

// whether `who` does not want to hear from `from`. The staff can always be heard.
int ignores(string who, string from) {
    if ("/daemon/mod_d"->is_staff(from))
        return 0;
    return ignoring[who] && member(ignoring[who], from) >= 0;
}

string ignore(object who, string arg) {
    string me;
    string *list;
    if (!trusted() || !objectp(who))
        return 0;
    me = who->query_name();
    list = ignoring[me] || ({ });
    if (!arg || arg == "")
        return sizeof(list) ? "You ignore: " + implode(map_array(sort_array(list, 1), (: capitalize($1) :)), ", ") + ".\n" : "You ignore nobody. 'ignore <player>' stops their tells, channel lines, socials and mail reaching you.\n";
    arg = lower_case(arg);
    if (member(list, arg) >= 0) {
        ignoring[me] = list - ({ arg });
        if (!sizeof(ignoring[me]))
            m_delete(ignoring, me);
        store_sync("social.ignoring", ignoring);
        return "You hear " + capitalize(arg) + " again.\n";
    }
    if (arg == me)
        return "You can't ignore yourself.\n";
    if ("/daemon/mod_d"->is_staff(arg))
        return "The staff can't be ignored.\n";
    if (!"/daemon/mail_d"->exists(arg))
        return "There is no such player.\n";
    if (sizeof(list) >= 50)
        return "You ignore 50 people already.\n";
    ignoring[me] = list + ({ arg });
    store_sync("social.ignoring", ignoring);
    return "You ignore " + capitalize(arg) + ". 'ignore " + arg + "' again hears them again.\n";
}

string *query_socials() { return sort_array(keys(socials), 1); }
int is_social(string verb) { return socials[verb] ? 1 : 0; }

private string called(object ob) { return ob->is_player() ? capitalize(ob->query_name()) : ob->short(); }

private string fill(string text, object who, object target) {
    text = replace_string(text, "%n", called(who));
    if (target)
        text = replace_string(text, "%t", target == who ? "yourself" : called(target));
    return text;
}

// The player object hands each typed social here. 0 = not a social.
string perform(object who, string verb, string arg) {
    mixed *s = socials[verb];
    object room, target;
    if (!trusted() || !s || !objectp(who) || !(room = environment(who)))
        return 0;
    if (arg && arg != "") {
        target = present(lower_case(arg), room);
        if (!target || !living(target))
            return "There is no " + arg + " here.\n";
        if (target->is_player() && target->ignores(who->query_name()))
            return capitalize(target->short()) + " is not listening to you.\n";
        tell_room(room, fill(s[4], who, target) + "\n", ({ who, target }));
        if (target != who)
            tell_object(target, fill(s[3], who, target) + "\n");
        return fill(s[2], who, target) + "\n";
    }
    if (!s[1])
        return s[0] + "\n";
    tell_room(room, fill(s[1], who, 0) + "\n", ({ who }));
    return s[0] + "\n";
}

string emote(object who, string text) {
    if (!trusted() || !objectp(who) || !environment(who))
        return 0;
    if (!text || text == "")
        return "Emote what? For example: emote looks around nervously\n";
    if (strlen(text) > 200)
        text = text[0..199];
    tell_room(environment(who), called(who) + " " + text + "\n", ({ who }));
    return "You emote: " + called(who) + " " + text + "\n";
}

string list() {
    string *names = query_socials();
    string out = "Socials (" + sizeof(names) + "), alone or at someone here, for example 'wave' or 'wave bob':\n";
    int i;
    for (i = 0; i < sizeof(names); i++)
        out += sprintf("%-11s%s", names[i], i % 7 == 6 ? "\n" : "");
    return out + "\nAnd 'emote <text>' for anything else.\n";
}
