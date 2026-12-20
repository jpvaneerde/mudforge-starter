inherit "std/object";

nosave int capacity;        // 0 means no limit

int is_container() { return 1; }
void set_capacity(int n) { capacity = n; }
int query_capacity() { return capacity; }
