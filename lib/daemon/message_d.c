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

// the text of a message, with its parts filled in
string text(string key, mixed *args) {
    string out = texts[key] || key;
    int n;
    for (n = sizeof(args); n >= 1; n -= 1)
        out = implode(explode(out, "%" + n), "" + args[n - 1]);
    return out;
}
