// The main map (see /std/worldmap), and the way to the others.
inherit "std/worldmap";

// the map that a square or a room of a map belongs to, by its path: "/world/12_4" or "/world/moon/3_3"
object map_of(string path) {
    string *bits = explode(path, "/") - ({ "" });
    if (sizeof(bits) == 3 && bits[0] == "world")
        return load_object("/world/" + bits[1] + "/map");
    return this_object();
}

// the folders under /map: the other maps
string *others() {
    string *out = ({ }), *found = ({ });
    catch(found = get_dir("/map/"));
    foreach (string name in found)
        if (name[<1] == '/')
            out += ({ name[0..<2] });
    found = ({ });
    catch(found = get_dir("/game/map/"));
    foreach (string name in found)
        if (name[<1] == '/' && member(out, name[0..<2]) < 0)
            out += ({ name[0..<2] });
    return out;
}

object *all_maps() {
    object *out = ({ this_object() });
    foreach (string name in others())
        out += ({ load_object("/world/" + name + "/map") });
    return out;
}
