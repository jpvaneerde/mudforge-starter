// Player-facing text that lives in /etc/messages.txt:  key|text  with %1, %2 ... for the parts that change. A line ends where the
// text ends; write \n inside it for a line break. A key that is missing shows the key itself, so a gap is easy to spot.
mapping texts = ([ ]);

void create() {
    foreach (string line in explode(read_file("/etc/messages.txt") || "", "\n")) {
        int cut = strsrch(line, "|");
        if (line == "" || line[0] == '#' || cut < 1)
            continue;
        texts[line[0..cut - 1]] = implode(explode(line[cut + 1..], "\\n"), "\n");
    }
}

// the text of a message, with its parts filled in. One pass, so a part that happens to contain "%1" (a chat line, say) stays as typed.
string text(string key, mixed *args) {
    string *pieces = explode(texts[key] || key, "%");
    string out = pieces[0];
    int i;
    for (i = 1; i < sizeof(pieces); i += 1) {
        string piece = pieces[i];
        int n = 0, used = 0;
        while (used < strlen(piece) && used < 2 && piece[used] >= '0' && piece[used] <= '9') {
            n = n * 10 + piece[used] - '0';
            used += 1;
        }
        if (used && n >= 1 && n <= sizeof(args))
            out += "" + args[n - 1] + piece[used..];
        else
            out += "%" + piece;
    }
    return out;
}
