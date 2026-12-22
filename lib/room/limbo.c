inherit "std/room";

void create() {
    set_short("Darkness");
    set_long("/daemon/message_d"->text("limbo_you_lie_senseless_someone", ({ })));
}

// nothing else may be listed here, so no exits
mapping query_exits() { return ([ ]); }
