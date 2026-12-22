// The emails the game sends: a code to confirm an address or to reset a password. The words are in messages.txt.
int code(string purpose, string who, string address) {
    string key = purpose == "reset" ? "post_reset" : "post_confirm";
    string game = "/obj/rules"->query_game_name();
    if (!trusted())
        return 0;
    return mail_code(purpose, who, address, "/daemon/message_d"->text(key + "_subject", ({ game })), "/daemon/message_d"->text(key, ({ who, game, "{code}" })) + "\n");
}
