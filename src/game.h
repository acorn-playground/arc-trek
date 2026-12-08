#ifndef ARCTREK_GAME_H
#define ARCTREK_GAME_H
#include <stddef.h>

typedef unsigned char Byte;
enum Kind { SHIP, STAR, BASE, SCOUT, WARBIRD, CUBUS };
enum System {
    HULL,
    SENSORS,
    COMPUTER,
    DEFLECTORS,
    WARP,
    IMPULSE,
    GENERATORS,
    COMMS,
    LIFE,
    CONVERTER,
    TUBES,
    LASERS,
    SYSTEMS
};
enum Result { NO_GAME, PLAYING, VICTORY, DEFEAT };
enum Effect { BEAM, MISSILE, ENEMY_BEAM, EXPLOSION, JUMP };
enum { ENTITY_COUNT = 238, LOG_SIZE = 64, FULL_ENERGY = 30000, FULL_SHIELD = 5000 };
/* Energy and health use tenths of a unit. Time is stored in thousandths of a day. */
typedef struct {
    int kind, q, cell, hull, shields, energy, stock, impaired, facing;
} Object;
typedef struct {
    char text[70];
    int colour, day;
} Log;
typedef struct {
    unsigned random;
    int result, elapsed, q, cell, energy, shield[4], raised, docked;
    int sys[SYSTEMS], priority[SYSTEMS], torps, power, heat, speed;
    int target[3], locks, mapped[64], kills[3], enemies;
    Object obj[ENTITY_COUNT];
    Log logs[LOG_SIZE];
    int log_count;
} Game;

extern Game g;
extern const int sys_max[SYSTEMS], hp_max[6], shield_max[6], energy_max[6];
extern const char *const sys_name[SYSTEMS], *const kind_name[6], *const facing_name[4];
enum Colour {
    BLACK,
    NIGHT,
    DARK,
    GRID,
    SLATE,
    DIM,
    GREY,
    SILVER,
    PALE,
    WHITE,
    GREEN,
    AMBER,
    RED,
    BLUE,
    STEEL,
    MAROON
};
int min(int a, int b);
int max(int a, int b);
int absolute(int a);
int root(int n);
int dist1000(int a, int b);
void new_game(unsigned seed);
int at_cell(int q, int cell);
int count_kind(int q, int lo, int hi);
int health(int system);
int weapon_ready(int missile);
int max_locks(void);
void add_target(int id, int count);
void remove_lock(int index);
void fire_weapon(int missile);
int impulse_to(int cell);
int warp_delta(int q);
int warp_time(int q);
int warp_to(int q);
int can_dock(int id);
void docking(int id);
void toggle_shields(void);
void charge(int side);
void equalize(void);
void transfer(void);
int repair_time(int priority_only);
void repair(int priority_only);
void log_event(int colour, const char *s);
int score(void);
void effect(int kind, int source, int dest);
void play_sound(int id);
void *memset(void *, int, size_t);
void *memcpy(void *, const void *, size_t);
#endif
