// A quest is a file under /area/<area>/quest/ that inherits this. /systems/quests/quest_d finds it at boot.
//
//   inherit "systems/quests/quest";
//   void create() {
//       set_id("pest_control"); set_title("Pest control");
//       add_step(([ "text": "Kill two rats.", "type": "kill", "target": "rat", "need": 2 ]));
//       add_step(([ "text": "Go to the meadow.", "type": "visit", "target": "/area/<zone>/room/<room>" ]));
//       set_reward(40, 20);
//   }
//
// Step types are in steps.txt: "kill", "visit", "get", "deliver", "talk" and more, each with a target and, when more than one is wanted,
// "need". "manual" is finished by a script, with "/daemon/system_d"->ask("quest_d", "advance", ({ player, id })). A type of your own needs
// only a row there and a call to progress() in quest_d when it happens.
//   set_items(({ path, path }))   things given at the end        set_after("other_quest")   only for those who have done that one
//   set_repeat(24)                may be done again after this many hours

string id;
string title;
string intro = "";
mixed *steps = ({ });
int reward_xp;
int reward_gold;

void set_id(string s) { id = s; }
void set_title(string s) { title = s; }
void set_intro(string s) { intro = s; }
void add_step(mapping step) { steps += ({ step }); }
// a quest the giver trusts you with only once your standing with a faction is high enough
string need_faction;
int need_points;
void set_requires(string faction, int points) { need_faction = faction; need_points = points; }
string query_requires_faction() { return need_faction; }
int query_requires_points() { return need_points; }

void set_reward(int xp, int gold) { reward_xp = xp; reward_gold = gold; }

string query_id() { return id; }
string query_title() { return title; }
string query_intro() { return intro; }
mixed *query_steps() { return steps; }
int query_xp() { return reward_xp; }
int query_gold() { return reward_gold; }

string *items = ({ });
string after;
int repeat;
void set_items(string *paths) { items = paths; }
void set_after(string other) { after = other; }
void set_repeat(int hours) { repeat = hours; }
string *query_items() { return items; }
string query_after() { return after; }
int query_repeat() { return repeat; }
