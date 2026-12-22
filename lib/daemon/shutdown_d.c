// A countdown to a restart. Players are told at 5 minutes, 2 minutes, 1 minute, 30, 10 and the last 5 seconds;
// everyone is saved when the server stops. Only the admin's command starts it.
//
//   "/daemon/shutdown_d"->start(120, "an update");
//   "/daemon/shutdown_d"->cancel();

int left;           // seconds to go, 0 when nothing is planned
string reason;
int running;

int query_left() { return left; }
string query_reason() { return reason; }

private void say(string text) {
    foreach (object who in users())
        "/daemon/message_d"->send(who, "shutdown_banner", ({ text }));
}

void tick() {
    if (!trusted())
        return;
    if (!left) {
        running = 0;
        return;
    }
    left--;
    if (left <= 0) {
        say("/daemon/message_d"->text("shutdown_the_game_restarts_now", ({ })));
        shutdown();
        return;
    }
    if (member_array(left, ({ 300, 120, 60, 30, 10, 5, 4, 3, 2, 1 })) >= 0)
        say("/daemon/message_d"->text("shutdown_the_game_restarts_in", ({ (left >= 120 ? "/daemon/message_d"->text("shutdown_minutes", ({ (left / 60) })) : left + (left == 1 ? "/daemon/message_d"->text("shutdown_second", ({ })) : "/daemon/message_d"->text("shutdown_seconds", ({ })))), (reason ? "/daemon/message_d"->text("shutdown_for", ({ reason })) : "") })));
    call_out("tick", 1);
}

int start(int seconds, string why) {
    if (!trusted() || seconds < 1 || seconds > 3600)
        return 0;
    left = seconds;
    reason = why;
    say("/daemon/message_d"->text("shutdown_the_game_restarts_in2", ({ (seconds >= 120 ? "/daemon/message_d"->text("shutdown_minutes", ({ (seconds / 60) })) : "/daemon/message_d"->text("shutdown_seconds2", ({ seconds }))), (why ? "/daemon/message_d"->text("shutdown_for", ({ why })) : "") })));
    if (!running) {
        running = 1;
        call_out("tick", 1);
    }
    return 1;
}

int cancel() {
    if (!trusted() || !left)
        return 0;
    left = 0;
    say("/daemon/message_d"->text("shutdown_the_restart_is_cancelled", ({ })));
    return 1;
}
