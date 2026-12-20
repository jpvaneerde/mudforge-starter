// Exercises the driver. The admin runs it with:  clone /test/selftest
inherit "test/base_a";
inherit "test/base_b";

#include "/test/defs.h"
#define DEBUG
#ifdef DEBUG
#define MODE "on"
#else
#define MODE "off"
#endif

class Item { string label; int weight; }

int passed, failed, beats, server, client;

void check(int ok, string what) {
    if (ok) {
        passed++;
    } else {
        failed++;
        write("FAIL " + what + "\n");
    }
}

int even(int n) { return n % 2 == 0; }
int twice(int n) { return n * 2; }
int descending(int a, int b) { return b - a; }
int plus(int a, int b) { return a + b; }

string sort_of(mixed v) {
    switch (v) {
    case 1:
    case 2:
        return "low";
    case 3..9:
        return "mid";
    case "word":
        return "text";
    default:
        break;
    }
    return "other";
}

void later() { check(1, "closure in call_out"); late++; }
int late;

void create() {
    object one, two, box;
    int *a, *b, n, i;
    mapping m, m2;
    string x, y;
    mixed *got;

    // multiple inheritance
    check(a_value + b_value == 3, "variables from two parents");
    check(only_a() == "only a", "function from the first parent");
    check(hello() == "b" && base_a::hello() == "a" && base_b::hello() == "b", "parent calls");

    // blueprints and clones
    one = clone_object("/test/box");
    two = clone_object("/test/box");
    one->set(1);
    two->set(2);
    check(one->query() == 1 && two->query() == 2 && "/test/box"->query() == 0, "clones have own variables");
    check(file_name(one) != file_name(two), "clone names");

    // containment
    move_object(one, two);
    check(environment(one) == two && all_inventory(two)[0] == one, "move_object and environment");
    destruct(one);
    check(!one && !objectp(one) && sizeof(all_inventory(two)) == 0, "destruct");

    // save and restore
    two->save();
    box = clone_object("/test/box");
    check(box->load() == 1 && box->query() == 2, "restore_object");
    check(box->query_secret() == 5, "nosave is not restored");
    check(box->query_stuff()[1] == "x", "nested data is restored");

    // arrays and mappings
    a = ({ 1, 2, 3, 4 });
    b = a;
    b[0] = 10;
    check(a[0] == 10, "arrays are shared");
    check(sizeof(a - ({ 2 })) == 3 && sizeof(a & ({ 2, 3, 9 })) == 2, "array - and &");
    check(sizeof(a | ({ 2, 9 })) == 5 && sizeof(a + a) == 8, "array | and +");
    check(sizeof(a[1..2]) == 2 && a[<1] == 4 && a[2..][0] == 3 && sizeof(a[3..1]) == 0, "slicing");
    check("goblin"[0..2] == "gob" && "goblin"[<3..] == "lin", "string slicing");
    check(implode(map(a, "twice"), ",") == "20,4,6,8", "map");
    check(sizeof(filter(a, "even")) == 3, "filter");
    check(sort_array(a, "descending")[0] == 10, "sort_array");
    m = ([ "a": 1 ]);
    m2 = m + ([ "b": 2 ]);
    m["a"] += 5;
    check(m["a"] == 6 && sizeof(m2) == 2 && sizeof(m2 - m) == 1 && !m["zz"], "mappings");
    m_delete(m, "a");
    check(sizeof(keys(m)) == 0, "m_delete");
    n = 0;
    foreach (x, i in ([ "p": 3, "q": 4 ]))
        n += i;
    check(n == 7, "foreach over a mapping");

    // text
    check(sscanf("put coin in chest", "put %s in %s", x, y) == 2 && x == "coin" && y == "chest", "sscanf strings");
    check(sscanf("give 25 gold", "give %d %s", n, x) == 2 && n == 25 && x == "gold", "sscanf number");
    check(sscanf("nothing", "put %s", x) == 0, "sscanf mismatch");
    check(sizeof(explode("a b c", " ")) == 3 && implode(explode("a b c", " "), "-") == "a-b-c", "explode and implode");
    got = regexp("the third gold coin", "(\\w+) gold (\\w+)");
    check(got[1] == "third" && got[2] == "coin", "regexp groups");
    check(sizeof(regexp(({ "goblin", "orc", "gobbo" }), "^gob")) == 2, "regexp filter");
    check(regreplace("a1b22", "[0-9]+", "_") == "a_b_", "regreplace");

    // catch, throw and error
    check(catch(1 + 1) == 0, "catch without error");
    check(catch(throw("boom")) == "boom", "throw");
    check(strsrch(catch(n = 1 / 0), "division") != -1, "catch a runtime error");
    check(catch { n = 5; error("bad"); n = 6; } != 0 && n == 5, "catch block");

    // switch
    check(sort_of(2) == "low" && sort_of(5) == "mid" && sort_of("word") == "text" && sort_of(20) == "other", "switch");

    // closures
    n = 10;
    check(evaluate((: plus, 1 :), 2) == 3, "bound closure");
    check((*(: $1 * n :))(3) == 30, "expression closure captures locals");
    check(evaluate(function(int v) { return v + n; }, 5) == 15, "anonymous function");
    check(implode(map(({ 1, 2 }), (: $1 + 1 :)), ",") == "2,3", "map with closure");
    check(sizeof(filter(({ 1, 2, 3 }), (: $1 > 1 :))) == 2, "filter with closure");
    check(sort_array(({ 1, 3, 2 }), (: $2 - $1 :))[0] == 3, "sort with closure");
    check(evaluate((: capitalize :), "ab") == "Ab", "built-in as closure");

    // floats
    check(1.5 + 2 == 3.5 && 7 / 2 == 3 && 7 / 2.0 == 3.5, "float arithmetic");
    check(to_int(to_float("2.5") * 2) == 5 || floor(2.5 * 2) == 5.0, "float conversion");
    check(sprintf("%.2f", sqrt(2)) == "1.41" && pow(2, 10) == 1024.0, "float functions");

    // classes
    {
        class Item it = new(class Item, label: "gem", weight: 3);
        it->weight += 2;
        check(it->label == "gem" && it->weight == 5, "classes");
    }

    // preprocessor
    check(ANSWER == 42 && SQUARE(1 + 2) == 9 && MODE == "on", "include, define and ifdef");

    // private functions
    check(two->peek() == "hidden" && two->hidden() == 0, "private");

    // shadows
    one = clone_object("/test/shade");
    check(one->cover(two) && two->greet() == "shadowed box", "shadow");
    one->off();
    check(two->greet() == "box", "unshadow");

    call_out(function() { later(); }, 1);

    // saved state can be read and put back
    check(two->query_save()["number"] == 2, "save_variables");

    // sockets, call_out and heart_beat finish later
    server = socket_listen(4799, "on_server");
    call_out("connect", 1);
    set_heart_beat(1);
    call_out("finish", 6);
    write(sprintf("selftest: %d passed, %d failed so far\n", passed, failed));
}

void heart_beat() { beats++; }

void connect() { client = socket_connect("127.0.0.1", 4799, "on_client"); }

void on_server(int socket, string event, mixed data) {
    if (event == "data")
        socket_write(socket, "pong:" + data);
}

void on_client(int socket, string event, mixed data) {
    if (event == "connect")
        socket_write(socket, "ping");
    if (event == "data") {
        check(data == "pong:ping", "socket round trip");
        socket_close(socket);
    }
}

void finish() {
    set_heart_beat(0);
    socket_close(server);
    check(beats >= 2, "heart_beat");
    check(late == 1, "closure was run");
    write(sprintf("selftest done: %d passed, %d failed\n", passed, failed));
}
