#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned effects[5];
void effect(int kind, int source, int target) {
    (void)source;
    (void)target;
    effects[kind]++;
}
void play_sound(int id) {
    (void)id;
}
static void generation(void) {
    unsigned seed;
    for (seed = 1; seed <= 128; seed++) {
        int q, i, n[6] = {0};
        new_game(seed);
        assert(g.enemies == 99 && g.energy == 30000 && g.speed == 7 && g.torps == 9);
        for (i = 1; i < ENTITY_COUNT; i++) {
            Object *o = &g.obj[i];
            assert(at_cell(o->q, o->cell) == i);
            n[o->kind]++;
        }
        assert(n[BASE] == 9 && n[STAR] == 129 && n[SCOUT] == 54 && n[WARBIRD] == 36 &&
               n[CUBUS] == 9);
        for (q = 0; q < 64; q++) {
            assert(count_kind(q, BASE, BASE) <= 1);
            if (count_kind(q, CUBUS, CUBUS))
                assert(count_kind(q, SCOUT, CUBUS) == 1);
            assert(g.mapped[q] ==
                   (absolute((g.q & 7) - (q & 7)) <= 1 && absolute((g.q >> 3) - (q >> 3)) <= 1));
        }
    }
}
static void empty_quadrant(void) {
    int i;
    new_game(100);
    g.q = 0;
    g.cell = 0;
    for (i = 1; i < ENTITY_COUNT; i++)
        if (g.obj[i].q == 0)
            g.obj[i].q = -1;
}
static void navigation(void) {
    int before;
    empty_quadrant();
    assert(!impulse_to(0));
    assert(impulse_to(7));
    assert(g.energy == 29250 && g.elapsed == 100);
    g.speed = 1;
    g.raised = 1;
    assert(warp_delta(1) == 2900 && warp_time(1) == 3000);
    g.speed = 4;
    assert(warp_delta(1) == 0);
    g.raised = 0;
    assert(warp_delta(1) == 600);
    g.speed = 5;
    assert(warp_time(1) == 1000);
    g.speed = 10;
    g.raised = 1;
    assert(warp_delta(1) == -3000 && warp_time(1) == 100);
    g.energy = 100;
    assert(!warp_to(1));
    g.energy = FULL_ENERGY;
    g.sys[WARP] = sys_max[WARP] / 12;
    assert(!warp_to(1));
    g.sys[WARP] = sys_max[WARP];
    g.locks = 2;
    g.heat = 1000;
    before = g.elapsed;
    assert(warp_to(1) && g.q == 1 && g.elapsed == before + 100 && g.locks == 0 && !g.heat &&
           g.mapped[2]);
    assert(at_cell(g.q, g.cell) == 0);
}
static void supplies(void) {
    Object *base;
    empty_quadrant();
    base = &g.obj[229];
    base->q = 0;
    base->cell = 9;
    g.raised = 1;
    assert(!can_dock(229));
    toggle_shields();
    assert(can_dock(229));
    g.sys[COMMS] = 1;
    assert(!can_dock(229));
    g.sys[COMMS] = sys_max[COMMS];
    g.energy = 5000;
    g.torps = 1;
    base->stock = 3;
    base->energy = 1000;
    docking(229);
    assert(g.docked && g.torps == 4 && g.energy == 6000 && !base->stock && !base->energy);
    toggle_shields();
    assert(!g.raised);
    g.sys[HULL] -= 100;
    g.sys[LASERS] -= 300;
    g.priority[LASERS] = 1;
    repair(1);
    assert(g.sys[LASERS] == sys_max[LASERS] && g.sys[HULL] == sys_max[HULL] - 100);
    docking(229);
    assert(!g.docked && !repair_time(0));
    docking(229);
    repair(0);
    assert(g.sys[HULL] == sys_max[HULL]);
    g.energy = 0;
    g.shield[0] = 55;
    g.shield[1] = 1;
    g.shield[2] = 2;
    g.shield[3] = 2;
    equalize();
    assert(g.shield[0] == 15 && g.shield[3] == 15);
    charge(0);
    assert(g.shield[0] == 15);
    transfer();
    assert(g.energy == 60 && !g.shield[0] && !g.shield[3]);
    g.energy = 120;
    charge(0);
    assert(!g.energy && g.shield[0] == 120);
}
static void combat(void) {
    Object *enemy;
    int old_energy, old_torps, i;
    empty_quadrant();
    enemy = &g.obj[130];
    enemy->q = 0;
    enemy->cell = 16;
    g.raised = 1;
    g.random = 1;
    add_target(130, 3);
    g.sys[SENSORS] = sys_max[SENSORS] / 2;
    assert(max_locks() == 2);
    g.sys[TUBES] = 0;
    assert(!weapon_ready(1));
    g.sys[TUBES] = sys_max[TUBES];
    g.docked = 1;
    assert(!weapon_ready(0));
    g.docked = 0;
    g.power = 1000;
    old_energy = g.energy;
    fire_weapon(0);
    assert(g.energy == old_energy - 3000 && g.heat == 100 && g.elapsed == 100 &&
           effects[ENEMY_BEAM]);
    assert(g.shield[2] < FULL_SHIELD && g.shield[1] == FULL_SHIELD);
    g.sys[SENSORS] = sys_max[SENSORS];
    g.enemies = 1;
    enemy->shields = 0;
    enemy->hull = 1;
    g.random = 1;
    old_torps = g.torps;
    fire_weapon(1);
    assert(g.result == VICTORY && g.kills[0] == 1 && g.torps == old_torps - 1 && !g.locks &&
           score() == 5);
    empty_quadrant();
    g.raised = 0;
    for (i = 0; i < SYSTEMS; i++)
        g.sys[i] = 0;
    g.sys[HULL] = 1;
    g.sys[IMPULSE] = 1;
    g.energy = FULL_ENERGY;
    enemy = &g.obj[220];
    enemy->q = 0;
    enemy->cell = 8;
    g.sys[IMPULSE] = sys_max[IMPULSE];
    for (i = 0; i < 40 && g.result == PLAYING; i++)
        impulse_to(g.cell == 1 ? 0 : 1);
    assert(g.result == DEFEAT && g.sys[HULL] == 0 && score() <= -250);
}
int main(void) {
    generation();
    navigation();
    supplies();
    combat();
    puts("128 galaxies, navigation, docking, shield transfers, repairs, volleys, enemy replies and "
         "both endings passed.");
    return 0;
}
