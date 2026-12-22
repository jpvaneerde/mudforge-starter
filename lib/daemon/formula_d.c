// A small, safe calculator for numbers that depend on other numbers, such as a monster's strength
// depending on who attacks it:  "100 + plevel * 2"   "max(80, 100 - players * 10)"   "sqrt(pxp) / 10"
//
// Numbers may have up to three decimals. Operators: + - * / and brackets; comparisons < > <= >= == != give 1 or 0.
// Functions: min(a, b), max(a, b), abs(a), floor(a), sqrt(a), random(n) (a whole number from 0 to n-1),
// clamp(a, low, high), if(test, then, else).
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
private int sum();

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
    int want;
    mixed *args;
    string word;
    steps++;
    if (steps > 400) {
        fail("/daemon/message_d"->text("formula_too_long", ({ })));
        return 0;
    }
    skip();
    if (pos >= strlen(src)) {
        fail("/daemon/message_d"->text("formula_the_formula_ends_too", ({ })));
        return 0;
    }
    c = src[pos];
    if (c == '(') {
        depth++;
        if (depth > 12) {
            fail("/daemon/message_d"->text("formula_too_many_brackets", ({ })));
            return 0;
        }
        pos++;
        value = expr();
        skip();
        if (pos >= strlen(src) || src[pos] != ')') {
            fail("/daemon/message_d"->text("formula_missing", ({ })));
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
            want = word == "min" || word == "max" ? 2 : word == "clamp" || word == "if" ? 3 :
                word == "abs" || word == "floor" || word == "sqrt" || word == "random" ? 1 : 0;
            if (!want) {
                fail("/daemon/message_d"->text("formula_unknown_function", ({ word })));
                return 0;
            }
            depth++;
            if (depth > 12) {
                fail("/daemon/message_d"->text("formula_too_many_brackets", ({ })));
                return 0;
            }
            pos++;
            args = ({ });
            for (two = 0; two < want; two++) {
                if (two) {
                    skip();
                    if (pos >= strlen(src) || src[pos] != ',') {
                        fail("/daemon/message_d"->text("formula_needs_numbers", ({ word, want })));
                        return 0;
                    }
                    pos++;
                }
                args += ({ expr() });
                if (bad)
                    return 0;
            }
            skip();
            if (pos >= strlen(src) || src[pos] != ')') {
                fail("/daemon/message_d"->text("formula_missing", ({ })));
                return 0;
            }
            pos++;
            depth--;
            a = args[0];
            if (word == "min")
                return a < args[1] ? a : args[1];
            if (word == "max")
                return a > args[1] ? a : args[1];
            if (word == "abs")
                return a < 0 ? -a : a;
            if (word == "floor")
                return a >= 0 ? a / 1000 * 1000 : -((-a + 999) / 1000 * 1000);
            if (word == "random")
                return a >= 1000 ? random(a / 1000) * 1000 : 0;
            if (word == "clamp")
                return a < args[1] ? args[1] : a > args[2] ? args[2] : a;
            if (word == "if")
                return a != 0 ? args[1] : args[2];
            return isqrt(a * 1000);
        }
        if (undefinedp_var(word)) {
            fail("/daemon/message_d"->text("formula_unknown_name", ({ word })));
            return 0;
        }
        return clampn(vars[word] * 1000);
    }
    fail("/daemon/message_d"->text("formula_unexpected", ({ src[pos..pos] })));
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
            fail("/daemon/message_d"->text("formula_division_by_zero", ({ })));
            return 0;
        } else {
            value = clampn(value * 1000 / right);
        }
        skip();
    }
    return value;
}

// a comparison gives 1000 (true) or 0
private int compare() {
    int value;
    int right;
    string op;
    value = sum();
    skip();
    if (bad || pos >= strlen(src))
        return value;
    op = src[pos..pos];
    if (op == "<" || op == ">" || op == "!" || op == "=") {
        if (pos + 1 < strlen(src) && src[pos + 1] == '=') {
            op += "=";
            pos += 2;
        } else if (op == "!" || op == "=") {
            return value;
        } else
            pos++;
        right = sum();
        if (op == "<") return value < right ? 1000 : 0;
        if (op == ">") return value > right ? 1000 : 0;
        if (op == "<=") return value <= right ? 1000 : 0;
        if (op == ">=") return value >= right ? 1000 : 0;
        if (op == "==") return value == right ? 1000 : 0;
        return value != right ? 1000 : 0;
    }
    return value;
}

private int expr() { return compare(); }
private int sum() {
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
        why = "/daemon/message_d"->text("formula_the_formula_is_too", ({ }));
        return 0;
    }
    result = expr();
    skip();
    if (!bad && pos < strlen(src))
        fail("/daemon/message_d"->text("formula_unexpected", ({ src[pos..pos] })));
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
