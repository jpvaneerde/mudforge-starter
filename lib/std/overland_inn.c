// The inn of a village or city on the overland map: "/world/inn_<x>_<y>". Lockers (the same everywhere) and potions.
inherit "std/shop";

int is_inn() { return 1; }

void create() {
    mixed *place;
    int x, y;
    object grid = "/daemon/map_d"->map_of(file_name(this_object()));
    sscanf(file_name(this_object()), grid->squares() + "inn_%d_%d", x, y);
    place = grid->query_place(x, y);
    set_short("/daemon/message_d"->text("overland_inn_inn", ({ (place ? place[0] : "/daemon/message_d"->text("overland_inn_the", ({ }))) })));
    set_long("/daemon/message_d"->text("overland_inn_a_low_room_smelling", ({ })));
    set_prop("inn", 1);
    set_prop("no_magic", 1);
    set_prop("no_combat", 1);
    set_prop("town", 1);
    add_exit("out", grid->path_of(x, y));
    foreach (string item in "/daemon/config_d"->get_list("inn_wares"))
        add_stock(item);
}
