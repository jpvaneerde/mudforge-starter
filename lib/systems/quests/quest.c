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
// Step types: "kill" (counts monsters of that kind), "visit" (a room path), and "manual",
// which some script finishes with "/daemon/system_d"->ask("quest_d", "advance", ({ player, id })).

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
