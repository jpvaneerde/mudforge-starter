// Keeps track of the one-of-a-kind things, so there is never a second copy.
nosave mapping live = ([ ]);    // item path : the copy in the world

object spawn(string path) {
    object item = live[path];
    if (objectp(item)) {
        if (environment(item))
            return 0;
        destruct(item);         // its room was cleared away
    }
    item = clone_object(path);
    live[path] = item;
    return item;
}
