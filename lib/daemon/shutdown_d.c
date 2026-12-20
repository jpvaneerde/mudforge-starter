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
        tell_object(who, style("*** " + text + " ***", "bold red") + "\n");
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
        say("The game restarts now. Your character is saved. Please reconnect in a minute.");
        shutdown();
        return;
    }
    if (member_array(left, ({ 300, 120, 60, 30, 10, 5, 4, 3, 2, 1 })) >= 0)
        say("The game restarts in " + (left >= 120 ? (left / 60) + " minutes" : left + (left == 1 ? " second" : " seconds"))
            + (reason ? " for " + reason : "") + ".");
    call_out("tick", 1);
}

int start(int seconds, string why) {
    if (!trusted() || seconds < 1 || seconds > 3600)
        return 0;
    left = seconds;
    reason = why;
    say("The game restarts in " + (seconds >= 120 ? (seconds / 60) + " minutes" : seconds + " seconds")
        + (why ? " for " + why : "") + ". Find a safe place.");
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
    say("The restart is cancelled.");
    return 1;
}
