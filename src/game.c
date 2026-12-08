#include "game.h"

Game g;
const char *const sys_name[SYSTEMS] = {
    "Hull",         "Sensors",          "Computer",          "Deflectors",
    "Warp engines", "Impulse drive",    "Shield generators", "Communications",
    "Life support", "Energy converter", "Torpedo tubes",     "Lasers"};
const int sys_max[SYSTEMS] = {7500, 2000, 2000, 2000, 3000, 3000,
                              2000, 2000, 3000, 2000, 3000, 2000};
const char *const kind_name[6] = {"Starship", "Star", "Starbase", "Scout", "Warbird", "Cubus"};
const char *const facing_name[4] = {"Fore", "Starboard", "Aft", "Port"};
const int hp_max[6] = {0, 0, 30000, 1000, 2000, 20000};
const int shield_max[6] = {0, 0, 60000, 2000, 3500, 15000};
const int energy_max[6] = {0, 0, 100000, 7500, 15000, 45000};
static const int enemy_power[6] = {0, 0, 0, 1500, 3000, 7000};

int min(int a, int b) {
    return a < b ? a : b;
}
int max(int a, int b) {
    return a > b ? a : b;
}
int absolute(int a) {
    return a < 0 ? -a : a;
}
int root(int n) {
    int bit = 1 << 28, result = 0;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= result + bit) {
            n -= result + bit;
            result = (result >> 1) + bit;
        } else
            result >>= 1;
        bit >>= 2;
    }
    return result;
}
int dist1000(int a, int b) {
    int dx = (a & 7) - (b & 7), dy = (a >> 3) - (b >> 3);
    return root((dx * dx + dy * dy) * 1000000);
}
static unsigned roll(unsigned n) {
    unsigned x = g.random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g.random = x;
    return x % n;
}

void log_event(int colour, const char *s) {
    Log *line = &g.logs[g.log_count++ % LOG_SIZE];
    int i = 0;
    while (s[i] && i < 69) {
        line->text[i] = s[i];
        i++;
    }
    line->text[i] = 0;
    line->colour = colour;
    line->day = g.elapsed;
}
static void report(int colour, const char *a, const char *b) {
    char s[70];
    int n = 0;
    while (*a && n < 69)
        s[n++] = *a++;
    while (*b && n < 69)
        s[n++] = *b++;
    s[n] = 0;
    log_event(colour, s);
}

int at_cell(int q, int cell) {
    int i;
    if (g.q == q && g.cell == cell)
        return 0;
    for (i = 1; i < ENTITY_COUNT; i++)
        if (g.obj[i].q == q && g.obj[i].cell == cell)
            return i;
    return -1;
}
int count_kind(int q, int lo, int hi) {
    int i, n = 0;
    for (i = 1; i < ENTITY_COUNT; i++)
        if (g.obj[i].q == q && g.obj[i].kind >= lo && g.obj[i].kind <= hi)
            n++;
    return n;
}
int health(int system) {
    return 1000 * g.sys[system] / sys_max[system];
}

static void scan(void) {
    int i;
    if (health(SENSORS) < 200)
        return;
    for (i = 0; i < 64; i++)
        if (absolute((i & 7) - (g.q & 7)) <= 1 && absolute((i >> 3) - (g.q >> 3)) <= 1)
            g.mapped[i] = 1;
}

static void sensor_damage(void) {
    int candidates[64], n = 0, impaired = 0, i, required, h = health(SENSORS);
    if (h > 600)
        return;
    for (i = 1; i < ENTITY_COUNT; i++)
        if (g.obj[i].q == g.q) {
            if (g.obj[i].impaired)
                impaired++;
            else
                candidates[n++] = i;
        }
    required = h < 200 ? n + impaired : (n + impaired) * (1000 - h) / 1000;
    while (n > 0 && impaired < required) {
        int k = roll(n);
        g.obj[candidates[k]].impaired = 1;
        candidates[k] = candidates[--n];
        impaired++;
    }
}

void new_game(unsigned seed) {
    int i, free_quadrants;
    /* The TypeScript range helper includes both endpoints. Cubes require a
       quadrant without any other enemy. Regenerate if a draw cannot fit them. */
    do {
        memset(&g, 0, sizeof(g));
        g.random = seed ? seed : 1;
        g.q = roll(64);
        g.cell = roll(64);
        for (i = 1; i < ENTITY_COUNT; i++)
            g.obj[i].q = -1;
        for (i = 1; i < ENTITY_COUNT; i++) {
            Object *o = &g.obj[i];
            int k = i <= 129   ? STAR
                    : i <= 183 ? SCOUT
                    : i <= 219 ? WARBIRD
                    : i <= 228 ? CUBUS
                               : BASE;
            int q, cell;
            if (i == 220) {
                free_quadrants = 0;
                for (q = 0; q < 64; q++)
                    if (!count_kind(q, SCOUT, CUBUS))
                        free_quadrants++;
                if (free_quadrants < 9)
                    break;
            }
            do {
                q = roll(64);
                cell = roll(64);
            } while (at_cell(q, cell) >= 0 || (k == CUBUS && count_kind(q, SCOUT, CUBUS)) ||
                     (k == BASE && count_kind(q, BASE, BASE)));
            o->kind = k;
            o->q = q;
            o->cell = cell;
            o->hull = hp_max[k];
            o->shields = shield_max[k];
            o->energy = energy_max[k];
            o->stock = k == BASE ? 100 : 0;
            if (k >= SCOUT)
                g.enemies++;
        }
        seed = g.random;
    } while (i < ENTITY_COUNT);
    g.result = PLAYING;
    g.energy = FULL_ENERGY;
    g.torps = 9;
    g.power = 3750;
    g.speed = 7;
    for (i = 0; i < 4; i++)
        g.shield[i] = FULL_SHIELD;
    for (i = 0; i < SYSTEMS; i++)
        g.sys[i] = sys_max[i];
    scan();
}

static int daily_repair(void) {
    return g.docked ? 805 : 606;
}
static int eligible(int sys) {
    return sys != HULL || g.docked;
}
int repair_time(int priority_only) {
    int i, damage = 0;
    for (i = 0; i < SYSTEMS; i++)
        if (eligible(i) && (!priority_only || g.priority[i]))
            damage += sys_max[i] - g.sys[i];
    return (damage * 1000 + daily_repair() - 1) / daily_repair();
}
static void pass_time(int ms) {
    int points = daily_repair() * ms / 1000, p;
    g.elapsed += ms;
    for (p = 1; p >= 0; p--) {
        while (points > 0) {
            int i, n = 0, share;
            for (i = 0; i < SYSTEMS; i++)
                if (eligible(i) && g.priority[i] == p && g.sys[i] < sys_max[i])
                    n++;
            if (!n)
                break;
            share = max(1, points / n);
            for (i = 0; i < SYSTEMS && points; i++)
                if (eligible(i) && g.priority[i] == p) {
                    int used = min(points, min(share, sys_max[i] - g.sys[i]));
                    g.sys[i] += used;
                    points -= used;
                }
        }
    }
}
static int side_hit(int cell) {
    int dx = (cell & 7) - (g.cell & 7), dy = (cell >> 3) - (g.cell >> 3);
    if (dy < 0 && -dy > dx && -dy >= -dx)
        return 0;
    if (dx > 0 && dx >= -dy && dx > dy)
        return 1;
    if (dy > 0 && dy >= dx && dy > -dx)
        return 2;
    return 3;
}
static void enemy_fire(int id) {
    Object *o = &g.obj[id];
    int p = enemy_power[o->kind] / 2;
    int damage = min(o->energy, p + (int)roll(p + 1));
    effect(ENEMY_BEAM, id, 0);
    if (g.raised) {
        int s = side_hit(o->cell), absorbed = min(g.shield[s], damage * 12 / 10);
        g.shield[s] -= absorbed;
        damage -= absorbed * 10 / 12;
        report(g.shield[s] ? AMBER : RED, facing_name[s],
               g.shield[s] ? " shields holding" : " shields down");
    }
    damage = (damage / 10) * 7;
    while (damage > 0 && g.sys[HULL] > 0) {
        int systems[SYSTEMS], count = 0, s, d;
        for (s = 0; s < SYSTEMS; s++)
            if (g.sys[s])
                systems[count++] = s;
        s = systems[roll(count)];
        d = min(damage, g.sys[s]);
        damage -= d;
        g.sys[s] -= d;
        if (s == GENERATORS && health(s) < 200)
            g.raised = 0;
        if (s == COMPUTER && health(s) < 200) {
            memset(g.mapped, 0, sizeof(g.mapped));
            g.mapped[g.q] = 1;
        }
        report(health(s) < 200 ? RED : AMBER, sys_name[s],
               g.sys[s] == 0     ? " destroyed"
               : health(s) < 200 ? " critically damaged"
                                 : " hit by enemy phasers");
    }
    sensor_damage();
    if (!g.sys[HULL]) {
        g.result = DEFEAT;
        effect(EXPLOSION, 0, 0);
    }
}
static void end_turn(void) {
    int i;
    g.heat = max(0, g.heat - 2000);
    scan();
    if (!g.enemies) {
        g.result = VICTORY;
        return;
    }
    for (i = 1; i < ENTITY_COUNT && g.result == PLAYING; i++)
        if (g.obj[i].q == g.q && g.obj[i].kind >= SCOUT)
            enemy_fire(i);
}
void repair(int priority_only) {
    int t = repair_time(priority_only);
    if (t && !count_kind(g.q, SCOUT, CUBUS)) {
        pass_time(t);
        end_turn();
    }
}
int impulse_to(int cell) {
    int cost;
    if (cell < 0 || cell >= 64 || at_cell(g.q, cell) >= 0 || !g.sys[IMPULSE])
        return 0;
    cost = (dist1000(g.cell, cell) * 750 / 7) / max(1, health(IMPULSE));
    if (cost > g.energy)
        return 0;
    pass_time(100);
    g.energy -= cost;
    g.cell = cell;
    g.docked = 0;
    end_turn();
    return 1;
}
/* Rounded once from TS-Trek's anchored warp curves, at all ten slider detents. */
static const int warp_cost[10] = {100, 1532, 2335, 3000, 3590, 4129, 4632, 5107, 5561, 6000};
static const int travel[10] = {3000, 1675, 1385, 1175, 1000, 843, 695, 547, 387, 100};
int warp_time(int q) {
    return dist1000(g.q, q) * travel[g.speed - 1] / 1000;
}
int warp_delta(int q) {
    int h = health(WARP), s, factor, per;
    if (h < 100)
        return -1000000;
    s = (1000 - h) * 1000 / 900;
    factor = 1000 + 2 * s * s / 1000;
    per = (g.raised ? 3000 : 3600) - warp_cost[g.speed - 1] * factor / 1000;
    return per * dist1000(g.q, q) / 1000;
}
int warp_to(int q) {
    int i, d, t, cell = g.cell;
    if (q < 0 || q > 63 || q == g.q)
        return 0;
    d = warp_delta(q);
    t = warp_time(q);
    if (d + g.energy < 0)
        return 0;
    effect(JUMP, 0, 0);
    pass_time(t);
    while (at_cell(q, cell) >= 0)
        cell = roll(64);
    g.q = q;
    g.cell = cell;
    g.docked = 0;
    g.locks = 0;
    g.heat = 0;
    g.energy = min(FULL_ENERGY, g.energy + d);
    for (i = 1; i < ENTITY_COUNT; i++) {
        g.obj[i].impaired = 0;
        g.obj[i].facing = 0;
    }
    sensor_damage();
    scan();
    if (roll(4) == 0)
        end_turn();
    return 1;
}
int can_dock(int id) {
    Object *o;
    if (id < 1 || id >= ENTITY_COUNT)
        return 0;
    o = &g.obj[id];
    return o->q == g.q && o->kind == BASE && !g.raised && health(COMMS) >= 200 &&
           absolute((o->cell & 7) - (g.cell & 7)) <= 1 &&
           absolute((o->cell >> 3) - (g.cell >> 3)) <= 1;
}
void docking(int id) {
    if (g.docked) {
        g.docked = 0;
        log_event(GREEN, "Undocked, weapons online");
    } else if (can_dock(id)) {
        Object *o = &g.obj[id];
        int e = min(FULL_ENERGY - g.energy, o->energy), t = min(9 - g.torps, o->stock);
        g.docked = 1;
        g.energy += e;
        o->energy -= e;
        g.torps += t;
        o->stock -= t;
        log_event(GREEN, "Docked and resupplied, weapons offline");
        end_turn();
    }
}
void toggle_shields(void) {
    if (g.docked || (!g.raised && health(GENERATORS) < 200))
        return;
    g.raised = !g.raised;
    play_sound(g.raised ? 1 : 2);
}
void charge(int s) {
    int d = min(g.energy, FULL_SHIELD - g.shield[s]);
    g.energy -= d;
    g.shield[s] += d;
}
void equalize(void) {
    int i, sum = 0;
    for (i = 0; i < 4; i++)
        sum += g.shield[i];
    for (i = 0; i < 4; i++)
        g.shield[i] = sum / 4 + (i < sum % 4);
}
void transfer(void) {
    while (g.energy < FULL_ENERGY) {
        int active = 0, i, share;
        for (i = 0; i < 4; i++)
            if (g.shield[i])
                active++;
        if (!active)
            return;
        share = max(1, (FULL_ENERGY - g.energy) / active);
        for (i = 0; i < 4; i++) {
            int d = min(share, min(FULL_ENERGY - g.energy, g.shield[i]));
            g.shield[i] -= d;
            g.energy += d;
        }
    }
}
int max_locks(void) {
    return (3 * health(SENSORS) + 500) / 1000;
}
void add_target(int id, int count) {
    if (id <= 0 || id >= ENTITY_COUNT || g.obj[id].kind < SCOUT || g.obj[id].q != g.q)
        return;
    while (count-- && g.locks < max_locks())
        g.target[g.locks++] = id;
}
void remove_lock(int slot) {
    int i;
    if (slot < 0 || slot >= g.locks)
        return;
    for (i = slot + 1; i < g.locks; i++)
        g.target[i - 1] = g.target[i];
    g.locks--;
}
int weapon_ready(int missile) {
    return g.locks && !g.docked && health(SENSORS) >= 200 &&
           (missile ? (g.torps && health(TUBES) >= 200)
                    : (g.power && g.energy && health(LASERS) >= 200));
}
void fire_weapon(int missile) {
    int series[3], i, n = g.locks;
    if (!weapon_ready(missile))
        return;
    memcpy(series, g.target, sizeof(series));
    for (i = 0; i < n; i++) {
        int id = series[i], power, absorbed, j;
        Object *o = &g.obj[id];
        if (o->q < 0)
            continue;
        if (missile && !g.torps)
            break;
        effect(missile ? MISSILE : BEAM, 0, id);
        if (missile) {
            g.torps--;
            power = 8000;
        } else {
            power = min(g.energy, g.power);
            g.energy -= power;
            g.heat = min(15000, g.heat + power * 7 / 10);
        }
        if ((int)roll(100) < (o->impaired ? 60 : 10)) {
            log_event(RED, missile ? "Sensor malfunction: torpedo missed"
                                   : "Sensor malfunction: phaser missed");
            continue;
        }
        absorbed = min(o->shields, missile ? power / 5 : power);
        o->shields -= absorbed;
        o->hull = max(0, o->hull - (missile ? power - absorbed * 5 : (power - absorbed) * 4 / 10));
        if (!o->hull) {
            o->q = -1;
            g.kills[o->kind - SCOUT]++;
            g.enemies--;
            effect(EXPLOSION, 0, id);
            for (j = g.locks - 1; j >= 0; j--)
                if (g.target[j] == id)
                    remove_lock(j);
            report(GREEN, kind_name[o->kind], " destroyed");
        }
    }
    pass_time(100);
    end_turn();
}
int score(void) {
    return g.kills[0] * 5 + g.kills[1] * 10 + g.kills[2] * 50 - (g.elapsed + 499) / 1000 -
           (g.result == DEFEAT ? 250 : 0);
}
