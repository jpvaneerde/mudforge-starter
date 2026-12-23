// The effect words of /etc/effect_words.txt that come with the starter. They are written the way a game would add its own.

int thorns(int damage, object bearer, object attacker, int strength, string rest) {
    if (trusted() && damage > 0 && attacker && living(attacker) && attacker != bearer)
        attacker->suffer(max(damage * to_int(rest) / 100, 1), bearer, "thorns");
    return damage;
}

int drain(int damage, object bearer, object victim, int strength, string rest) {
    if (trusted() && damage > 0)
        bearer->restore_health(max(damage * to_int(rest) / 100, 1));
    return damage;
}
