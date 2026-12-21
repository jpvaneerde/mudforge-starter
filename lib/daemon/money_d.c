// Money, from /etc/coins.txt. Amounts are whole numbers of the smallest coin everywhere in the code; this says how they read.
mixed *coins = ({ });      // ({ worth, one, many, id }), the largest first
string main_word;

private int larger(mixed *a, mixed *b) { return a[0] < b[0]; }

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/coins.txt")) {
        if (to_int(f[1]) < 1)
            continue;
        if (!main_word)
            main_word = f[3];
        coins += ({ ({ to_int(f[1]), f[2], f[3], f[0] }) });
    }
    if (!sizeof(coins)) {
        coins = ({ ({ 1, "gold", "gold", "gold" }) });
        main_word = "gold";
    }
    coins = sort_array(coins, (: larger :));
}

// what money is called in general: "gold", "credits"
string word() { return main_word; }

// "20 gold", or "3 crowns 2 marks"
string text(int n) {
    string *parts = ({ });
    int left = n < 0 ? -n : n;
    foreach (mixed *c in coins) {
        int many = left / c[0];
        if (!many)
            continue;
        left -= many * c[0];
        parts += ({ many + " " + (many == 1 ? c[1] : c[2]) });
    }
    if (!sizeof(parts))
        parts = ({ "0 " + coins[<1][2] });
    return (n < 0 ? "-" : "") + implode(parts, " ");
}

// a number on its own where there is only one coin ("Gold 20"), else written out in coins
string bare(int n) { return sizeof(coins) == 1 ? "" + n : text(n); }

// what a player typed: "250", or coins by their first letters as in "3g5s"; 0 if it is not an amount
int parse(string what) {
    int n, total, i, start;
    if (!what || what == "")
        return 0;
    what = lower_case(replace_string(what, " ", ""));
    while (i < strlen(what)) {
        start = i;
        n = 0;
        while (i < strlen(what) && what[i] >= '0' && what[i] <= '9' && n <= 1000000000) {
            n = n * 10 + what[i] - '0';
            i++;
        }
        if (i == start || n > 1000000000)
            return 0;
        start = i;
        while (i < strlen(what) && what[i] >= 'a' && what[i] <= 'z')
            i++;
        if (start == i)
            return total ? 0 : i == strlen(what) ? n : 0;
        {
            string unit = what[start..i - 1];
            int worth = 0;
            foreach (mixed *c in coins)
                if (!worth && (strsrch(c[3], unit) == 0 || strsrch(replace_string(c[2], " ", ""), unit) == 0))
                    worth = c[0];
            if (!worth)
                return 0;
            total += n * worth;
        }
    }
    return total;
}
