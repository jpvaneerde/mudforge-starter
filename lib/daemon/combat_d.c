// The steps a blow goes through before it lands, from /etc/blow.txt.
mixed *blow = ({ });

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/blow.txt"))
        blow += ({ ({ f[0], sizeof(f) > 1 ? f[1] : "", sizeof(f) > 2 ? f[2] : "" }) });
}
mixed *query_blow() { return blow; }
