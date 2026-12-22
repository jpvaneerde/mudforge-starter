// A map besides the main one: "/world/<name>/map" is made from this file (see /std/worldmap). Its files are in /map/<name>/.
inherit "std/worldmap";

private string my_name() { return explode(file_name(this_object()), "/")[2]; }
string dir() { return "/map/" + my_name() + "/"; }
string squares() { return "/world/" + my_name() + "/"; }
