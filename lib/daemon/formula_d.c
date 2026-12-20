// A small, safe calculator for numbers that depend on other numbers, such as a monster's strength
// depending on who attacks it:  "100 + plevel * 2"   "max(80, 100 - players * 10)"   "sqrt(pxp) / 10"
//
// Numbers may have up to three decimals. Operators: + - * / and brackets.
// Functions: min(a, b), max(a, b), abs(a), floor(a), sqrt(a).
// Names are looked up in the variables the caller passes. The answer is rounded to a whole number.
// It cannot loop, change anything or call anything, so any wizard may use it.

nosave string src;
nosave int pos;
nosave int depth;
nosave int steps;
nosave int bad;
nosave mapping vars;
nosave string why = "";

string query_error() { return why; }

private void fail(string text) {
    if (!bad)
        why = text;
    bad = 1;
}

private void skip() {
    while (pos < strlen(src) && src[pos] == ' ')
        pos++;
}

private int expr();

private int clampn(int n) {
    if (n > 1000000000000)
        return 1000000000000;
    if (n < -1000000000000)
        return -1000000000000;
    return n;
}

private int isqrt(int n) {
    int x;
    int y;
    int i;
    if (n <= 0)
        return 0;
    x = n;
    y = (x + 1) / 2;
    for (i = 0; i < 80 && y < x; i++) {
        x = y;
        y = (x + n / x) / 2;
    }
    return x;
}

// numbers are kept in thousandths
private int primary() {
    int c;
    int value;
    int start;
    int frac;
    int scale;
    int a;
    int b;
    int two;
    string word;
    steps++;
    if (steps > 400) {
        fail("too long");
        return 0;
    }
    skip();
    if (pos >= strlen(src)) {
        fail("the formula ends too soon");
        return 0;
    }
    c = src[pos];
    if (c == '(') {
        depth++;
        if (depth > 12) {
            fail("too many brackets");
            return 0;
        }
        pos++;
        value = expr();
        skip();
        if (pos >= strlen(src) || src[pos] != ')') {
            fail("missing )");
            return 0;
        }
        pos++;
        depth--;
        return value;
    }
    if (c >= '0' && c <= '9') {
        while (pos < strlen(src) && src[pos] >= '0' && src[pos] <= '9') {
            value = value * 10 + (src[pos] - '0');
            pos++;
            if (value > 1000000000)
                value = 1000000000;
        }
        value = value * 1000;
        if (pos < strlen(src) && src[pos] == '.') {
            pos++;
            scale = 100;
            while (pos < strlen(src) && src[pos] >= '0' && src[pos] <= '9') {
                if (scale > 0)
                    frac += (src[pos] - '0') * scale;
                scale = scale / 10;
                pos++;
            }
            value += frac;
        }
        return value;
    }
    if (c >= 'a' && c <= 'z') {
        start = pos;
        while (pos < strlen(src) && (src[pos] >= 'a' && src[pos] <= 'z' || src[pos] == '_'))
            pos++;
        word = src[start..pos - 1];
        skip();
        if (pos < strlen(src) && src[pos] == '(') {
            two = word == "min" || word == "max";
            if (!two && word != "abs" && word != "floor" && word != "sqrt") {
                fail("unknown function " + word);
                return 0;
            }
            depth++;
            if (depth > 12) {
                fail("too many brackets");
                return 0;
            }
            pos++;
            a = expr();
            skip();
            if (two) {
                if (pos >= strlen(src) || src[pos] != ',') {
                    fail(word + " needs two numbers");
                    return 0;
                }
                pos++;
                b = expr();
                skip();
            }
            if (pos >= strlen(src) || src[pos] != ')') {
                fail("missing )");
                return 0;
            }
            pos++;
            depth--;
            if (word == "min")
                return a < b ? a : b;
            if (word == "max")
                return a > b ? a : b;
            if (word == "abs")
                return a < 0 ? -a : a;
            if (word == "floor")
                return a >= 0 ? a / 1000 * 1000 : -((-a + 999) / 1000 * 1000);
            return isqrt(a * 1000);
        }
        if (undefinedp_var(word)) {
            fail("unknown name " + word);
            return 0;
        }
        return clampn(vars[word] * 1000);
    }
    fail("unexpected '" + src[pos..pos] + "'");
    return 0;
}

private int undefinedp_var(string word) { return !mapp(vars) || member(keys(vars), word) < 0; }

private int unary() {
    int c;
    skip();
    if (pos < strlen(src) && src[pos] == '-') {
        pos++;
        return -unary();
    }
    if (pos < strlen(src) && src[pos] == '+') {
        pos++;
        return unary();
    }
    return primary();
}

private int term() {
    int value;
    int right;
    int c;
    value = unary();
    skip();
    while (!bad && pos < strlen(src) && (src[pos] == '*' || src[pos] == '/')) {
        c = src[pos];
        pos++;
        right = unary();
        if (c == '*') {
            value = clampn(value * right / 1000);
        } else if (right == 0) {
            fail("division by zero");
            return 0;
        } else {
            value = clampn(value * 1000 / right);
        }
        skip();
    }
    return value;
}

private int expr() {
    int value;
    int right;
    int c;
    value = term();
    skip();
    while (!bad && pos < strlen(src) && (src[pos] == '+' || src[pos] == '-')) {
        c = src[pos];
        pos++;
        right = term();
        value = clampn(c == '+' ? value + right : value - right);
        skip();
    }
    return value;
}

// the answer in thousandths, or 0 and an error in query_error()
int calc_milli(string text, mapping values) {
    int result;
    src = text;
    pos = 0;
    depth = 0;
    steps = 0;
    bad = 0;
    why = "";
    vars = values;
    if (!stringp(text) || strlen(text) > 160) {
        why = "the formula is too long";
        return 0;
    }
    result = expr();
    skip();
    if (!bad && pos < strlen(src))
        fail("unexpected '" + src[pos..pos] + "'");
    return bad ? 0 : result;
}

// the answer rounded to a whole number
int calc(string text, mapping values) {
    int milli = calc_milli(text, values);
    return milli >= 0 ? (milli + 500) / 1000 : -((-milli + 500) / 1000);
}

// "" if the formula is fine, otherwise what is wrong with it (the names are tried with the value 1)
string check(string text, string *names) {
    mapping probe = ([ ]);
    foreach (string each in names)
        probe[each] = 1;
    calc_milli(text, probe);
    return why;
}
