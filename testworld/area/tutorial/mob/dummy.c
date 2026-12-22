inherit "std/monster";

void create() {
    ::create();
    set_short("a hooded scarecrow");
    set_long("Straw, sacking and a hood of black rag. It wobbles when hit and swings back, gently, " +
             "as though the warden had taught it manners.");
    set_ids(({ "scarecrow", "hooded scarecrow", "dummy", "training dummy", "straw dummy" }));
    hp = 12;
    max_hp = 12;
    xp_value = 5;
    gold_value = 0;
    gear_drop = 0;
    kind = "dummy";
}

// it hits back softly, to teach what a fight feels like
int strike_damage() { return 1; }
