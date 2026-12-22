// A tinker of a wandering band: one sells from the wagon, the other mends at the fire.
inherit "std/foe";

void configure(string band, string role) {
    if (role == "wares") {
        setup("/daemon/message_d"->text("tinker_a_tinker_peddler", ({ })), "peddler", 3);
        set_long("/daemon/message_d"->text("tinker_a_broad_man_in", ({ band })));
        add_topic("wares|shop|buy|sell|goods|trade", "/daemon/message_d"->text("tinker_everything_on_the_cloth", ({ })));
        add_topic("mend|mending|repair|fire", "/daemon/message_d"->text("tinker_my_sister_at_the", ({ })));
    } else {
        setup("/daemon/message_d"->text("tinker_a_tinker_mender", ({ })), "mender", 3);
        set_long("/daemon/message_d"->text("tinker_a_lean_woman_with", ({ band })));
        add_topic("mend|mending|repair|work|fire", "/daemon/message_d"->text("tinker_show_me_your_gear", ({ })));
        add_topic("wares|shop|buy|goods", "/daemon/message_d"->text("tinker_my_brother_sells_from", ({ })));
    }
    set_ids(({ "tinker", role == "wares" ? "peddler" : "mender" }));
    add_topic("tinkers|tinker|band|camp", "/daemon/message_d"->text("tinker_we_walk_where_the", ({ band })));
    add_topic("road|travel|move|moving|next|where|tomorrow", "/daemon/message_d"->text("tinker_tomorrow_ask_the_wind", ({ })));
    set_topic_default("/daemon/message_d"->text("tinker_they_rattle_a_pot", ({ })));
}
