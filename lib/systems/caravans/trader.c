// Someone of a caravan: one sells from the wagon, the other mends at the fire.
inherit "std/foe";

void configure(string band, string role) {
    if (role == "wares") {
        setup("/daemon/message_d"->text("caravan_a_trader", ({ })), "trader", 3);
        set_long("/daemon/message_d"->text("caravan_trader_looks", ({ band })));
        add_topic("wares|shop|buy|sell|goods|trade", "/daemon/message_d"->text("caravan_say_wares", ({ })));
        add_topic("mend|mending|repair|fire", "/daemon/message_d"->text("caravan_say_mender_is", ({ })));
    } else {
        setup("/daemon/message_d"->text("caravan_a_mender", ({ })), "mender", 3);
        set_long("/daemon/message_d"->text("caravan_mender_looks", ({ band })));
        add_topic("mend|mending|repair|work|fire", "/daemon/message_d"->text("caravan_say_mending", ({ })));
        add_topic("wares|shop|buy|goods", "/daemon/message_d"->text("caravan_say_trader_is", ({ })));
    }
    set_ids(({ "caravaner", role == "wares" ? "trader" : "mender" }));
    add_topic("caravan|caravans|band|camp", "/daemon/message_d"->text("caravan_say_road", ({ band })));
    add_topic("road|travel|move|moving|next|where|tomorrow", "/daemon/message_d"->text("caravan_say_tomorrow", ({ })));
    set_topic_default("/daemon/message_d"->text("caravan_say_anything", ({ })));
}
