#include "display.h"

enum Page { TITLE, ABOUT, BRIDGE, FINISHED };
enum Modal { NONE, MAP, STATUS, LOGS, MENU, CONTACT, DESTRUCT, COUNTDOWN };
enum Command {
    NEW = 1,
    CONTINUE,
    HELP,
    WEBSITE,
    QUIT,
    CLOSE,
    OPEN_MAP,
    OPEN_STATUS,
    OPEN_LOGS,
    OPEN_MENU,
    INSPECT,
    SET_QUADRANT,
    SET_WARP,
    ENGAGE,
    PRIORITY,
    FIX,
    FIX_ALL,
    LOG_OLDER,
    LOG_NEWER,
    TO_TITLE,
    ABORT,
    ARM,
    START_TIMER,
    LOCK,
    UNLOCK,
    DOCK,
    TAB,
    POWER,
    FIRE,
    SHIELDS,
    CHARGE,
    TRANSFER,
    EQUALIZE,
    REMOVE,
    DRAG,
    NO_ACTION
};
typedef struct {
    int x, y, w, h, command, arg;
} Hit;
static Hit hits[100];
static int animating_actor, finish_at;
static int nhits, page, modal, selected, destination, tab, drag, mouse_x, mouse_y;
static int drag_dx, drag_dy, log_offset, countdown_at, notice_until, last_count;
static int dirty, save_due, save_error, quit, slider, hovered = -1, clock_frame;
static int website_unavailable;
static const char website_url[] = "https://acornplayground.org/";
static int map_counts[64][3];
static int popup_x, popup_y, popup_w, popup_h;
extern void restore_mission(void);
extern int save_mission(void);
static void redraw(void);
static void mark_save(void) {
    save_due = time_cs() + 80;
}

static void hit(int x, int y, int w, int h, int command, int arg) {
    Hit *a;
    if (nhits >= 100)
        return;
    a = &hits[nhits++];
    a->x = x;
    a->y = y;
    a->w = w;
    a->h = h;
    a->command = command;
    a->arg = arg;
}
static int contains(int x, int y, int w, int h, int px, int py) {
    return px >= x && px < x + w && py >= y && py < y + h;
}
static int find_hit(int x, int y) {
    int i;
    for (i = nhits - 1; i >= 0; i--)
        if (contains(hits[i].x, hits[i].y, hits[i].w, hits[i].h, x, y))
            return i;
    return -1;
}
static void button(int x, int y, int w, int h, const char *s, int c, int cmd, int arg,
                   int enabled) {
    int over = enabled && contains(x, y, w, h, mouse_x, mouse_y);
    if (!enabled)
        c = c == RED ? MAROON : SLATE;
    fill(x, y, w, h, over ? DARK : BLACK);
    box(x, y, w, h, c);
    centre(x, y + (h - 14) / 2, w, s, c);
    hit(x, y, w, h, enabled ? cmd : NO_ACTION, arg);
}
static void metric(int x, int y, int w, const char *label, int value, int maximum, int c, int raw) {
    char s[28], *end;
    int pc = maximum ? min(100, (value * 100 + maximum / 2) / maximum) : 0;
    if (raw < 0) {
        s[0] = '?';
        s[1] = '?';
        s[2] = 0;
    } else {
        end = number(s, (value + 5) / 10);
        *end++ = '/';
        number(end, maximum / 10);
    }
    text_at(x, y, label, c);
    text_at(x + w - text_width(s), y, s, c);
    fill(x, y + 15, w, 5, STEEL);
    if (raw >= 0 && value)
        fill(x, y + 15, max(1, w * pc / 100), 5, pc < 15 ? RED : pc < 30 ? AMBER : WHITE);
}
static void adjuster(int x, int y, int w, const char *label, int val, int hi, int cmd) {
    char s[18], *tail;
    int step;
    text_at(x, y, label, WHITE);
    tail = number(s, val);
    if (cmd == POWER) {
        *tail++ = '/';
        number(tail, hi);
    }
    text_at(x + w - text_width(s), y, s, WHITE);
    for (step = 0; step < 10; step++) {
        int left = x + w * step / 10, right = x + w * (step + 1) / 10;
        fill(left, y + 17, right - left - 2, 6, val * 10 > step * hi ? WHITE : STEEL);
    }
    hit(x, y + 10, w, 17, cmd, 0);
}
static void dateline(char *s, int elapsed) {
    int tenths = 25091 + (elapsed + 50) / 100;
    char *p = number(s, tenths / 10);
    *p++ = '.';
    number(p, tenths % 10);
}
static void popup(int x, int y, int w, int h, const char *heading, int c) {
    nhits = 0;
    popup_x = x;
    popup_y = y;
    popup_w = w;
    popup_h = h;
    fill(x, y, w, h, BLACK);
    box(x, y, w, h, c);
    text_at(x + 10, y + 6, heading, c);
    if (modal != COUNTDOWN)
        button(x + w - 24, y + 3, 21, 20, "x", c, CLOSE, 0, 1);
}
static int art_for(int id) {
    const Object *o = &g.obj[id];
    if (!id)
        return PLAYER_ART;
    if (o->facing && (o->kind == SCOUT || o->kind == WARBIRD))
        return 8 + (o->kind == WARBIRD ? 15 : 0) + o->facing - 1;
    return PLAYER_ART + o->kind;
}
static int cell_at(int x, int y) {
    return contains(4, 24, 400, 400, x, y) ? (x - 4) / 50 + 8 * ((y - 24) / 50) : -1;
}
static int cell_x(int c) {
    return 4 + 50 * (c & 7);
}
static int cell_y(int c) {
    return 24 + 50 * (c >> 3);
}
static void scanner(void) {
    int i, j, broken = health(SENSORS) < 200;
    int held = drag ? cell_at(mouse_x, mouse_y) : -1;
    if (held >= 0)
        fill(cell_x(held) + 1, cell_y(held) + 1, 48, 48, DARK);
    for (i = 1; i < 8; i++)
        for (j = 2; j < 400; j += 5) {
            fill(4 + i * 50, 24 + j, 1, 2, GRID);
            fill(4 + j, 24 + i * 50, 2, 1, GRID);
        }
    if (broken) {
        unsigned noise = (unsigned)clock_frame + 72;
        for (i = 0; i < 2100; i++) {
            noise = noise * 1664525 + 1013904223;
            pixel(5 + (int)((noise >> 16) % 398), 25 + (int)((noise >> 2) % 398),
                  i % 3 ? SLATE : SILVER);
        }
    } else {
        for (i = 1; i < ENTITY_COUNT; i++)
            if (g.obj[i].q == g.q && i != animating_actor) {
                int cell = g.obj[i].cell;
                art(cell_x(cell), cell_y(cell), art_for(i), g.obj[i].impaired);
                if (g.obj[i].kind != STAR)
                    hit(cell_x(cell), cell_y(cell), 50, 50, INSPECT, i);
            }
        art(drag ? mouse_x - drag_dx : cell_x(g.cell), drag ? mouse_y - drag_dy : cell_y(g.cell),
            PLAYER_ART, 0);
        hit(cell_x(g.cell), cell_y(g.cell), 50, 50, DRAG, 0);
    }
    box(4, 24, 401, 401, PALE);
}
static void panel(void) {
    int i;
    char s[32], *end;
    fill(414, 24, 222, 401, BLACK);
    box(414, 24, 222, 401, PALE);
    metric(421, 29, 208, "Hull", g.sys[HULL], sys_max[HULL], WHITE, 0);
    metric(421, 51, 208, "Main Energy", g.energy, FULL_ENERGY, WHITE, 0);
    metric(421, 73, 208, "Shield Generators", g.sys[GENERATORS], sys_max[GENERATORS], WHITE, 0);
    for (i = 0; i < 4; i++) {
        text_at(422, 101 + 21 * i, facing_name[i], WHITE);
        end = number(s, (g.shield[i] + 25) / 50);
        *end++ = '%';
        *end = 0;
        text_at(533 - text_width(s), 101 + 21 * i, s, PALE);
        hit(418, 98 + 21 * i, 114, 20, CHARGE, i);
    }
    shield_ring(538, 97);
    hit(538, 97, 90, 90, SHIELDS, 0);
    button(421, 193, 101, 23, "TRANSFER", WHITE, TRANSFER, 0, 1);
    button(528, 193, 101, 23, "EQUALIZE", WHITE, EQUALIZE, 0, 1);
    fill(414, 222, 222, 1, PALE);
    if (!g.locks)
        centre(415, 252, 220, "No targets selected", GREY);
    for (i = 0; i < g.locks; i++) {
        int x = 421 + i * 70, id = g.target[i], cell = g.obj[id].cell;
        art(x + 9, 233, art_for(id), g.obj[id].impaired);
        box(x, 231, 65, 55, SLATE);
        fill(x + 12, 231, 41, 1, BLACK);
        fill(x + 12, 285, 41, 1, BLACK);
        end = number(s, cell & 7);
        *end++ = ',';
        number(end, cell >> 3);
        text_at(x + 2, 232, s, SILVER);
        hit(x, 231, 65, 55, REMOVE, i);
    }
    if (!tab) {
        adjuster(421, 298, 208, "Energy", g.power / 10, 750, POWER);
        metric(421, 329, 208, "Temperature", g.heat, 15000, WHITE, 0);
        metric(421, 354, 208, "Status", g.sys[LASERS], sys_max[LASERS], WHITE, 0);
    } else {
        text_at(421, 307, "Torpedoes", WHITE);
        for (i = 0; i < 9; i++) {
            int x = 535 + i * 10, c = i >= 9 - g.torps ? WHITE : STEEL;
            fill(x + 1, 311, 5, 6, c);
            fill(x, 313, 7, 2, c);
        }
        metric(421, 349, 208, "Launchers", g.sys[TUBES], sys_max[TUBES], WHITE, 0);
    }
    button(415, 394, 110, 30, "Phasers", tab ? DIM : WHITE, TAB, 0, 1);
    button(525, 394, 110, 30, "Torpedoes", tab ? WHITE : DIM, TAB, 1, 1);
    button(4, 435, 24, 25, "", WHITE, OPEN_MENU, 0, 1);
    for (i = 0; i < 3; i++)
        fill(10, 441 + i * 5, 12, 2, WHITE);
    text_at(35, 442, "Stardate", WHITE);
    dateline(s, g.elapsed);
    text_at(39 + text_width("Stardate"), 442, s, WHITE);
    button(166, 435, 105, 25, "LONG RANGE", WHITE, OPEN_MAP, 0, 1);
    button(277, 435, 62, 25, "STATUS", WHITE, OPEN_STATUS, 0, 1);
    button(345, 435, 59, 25, "LOGS", WHITE, OPEN_LOGS, 0, 1);
    button(414, 435, 86, 25, "PHASERS", RED, FIRE, 0, weapon_ready(0));
    button(506, 435, 99, 25, "TORPEDOES", RED, FIRE, 1, weapon_ready(1));
    button(611, 435, 25, 25, "", RED, ARM, 0, 1);
    fill(618, 447, 10, 6, RED);
    fill(620, 444, 6, 11, RED);
    line(625, 444, 628, 440, AMBER);
}
static void build_counts(void) {
    int i;
    memset(map_counts, 0, sizeof(map_counts));
    for (i = 1; i < ENTITY_COUNT; i++) {
        Object *o = &g.obj[i];
        if (o->q >= 0)
            map_counts[o->q][o->kind >= SCOUT ? 0 : o->kind == BASE ? 1 : 2]++;
    }
}
static void map_view(void) {
    int q, i;
    char s[20];
    popup(10, 45, 394, 381, "Long range scanner", GREEN);
    for (q = 0; q < 64; q++) {
        int x = 16 + 48 * (q & 7), y = 73 + 29 * (q >> 3);
        int bg = q == g.q ? STEEL : ((q + (q >> 3)) & 1) ? NIGHT : DARK;
        fill(x, y, 48, 29, bg);
        for (i = 0; i < 3; i++) {
            int n = map_counts[q][i], c = n ? (i == 0 ? RED : i == 1 ? BLUE : AMBER) : DIM;
            if (g.mapped[q])
                number(s, n);
            else {
                s[0] = '?';
                s[1] = 0;
                c = SLATE;
            }
            centre(x + 16 * i, y + 7, 16, s, c);
        }
        if (q == destination)
            box(x, y, 48, 29, warp_delta(q) + g.energy >= 0 ? GREEN : MAROON);
        hit(x, y, 48, 29, SET_QUADRANT, q);
    }
    adjuster(19, 315, 179, "Speed", g.speed, 10, SET_WARP);
    metric(212, 315, 181, "Engines", g.sys[WARP], sys_max[WARP], WHITE, 0);
    metric(19, 350, 179, "Deflectors", g.sys[DEFLECTORS], sys_max[DEFLECTORS], WHITE, 0);
    metric(212, 350, 181, "Converter", g.sys[CONVERTER], sys_max[CONVERTER], WHITE, 0);
    button(19, 388, 374, 28, "Engage", AMBER, ENGAGE, 0,
           destination != g.q && warp_delta(destination) + g.energy >= 0);
}
static void status_view(void) {
    int i, t = repair_time(0), p = repair_time(1), safe = !count_kind(g.q, SCOUT, CUBUS);
    char s[22], *end;
    popup(17, 145, 510, 279, "System status", GREEN);
    for (i = 0; i < SYSTEMS; i++) {
        int x = 26 + (i % 2) * 248, y = 174 + (i / 2) * 26;
        metric(x, y, 238, sys_name[i], g.sys[i], sys_max[i], g.priority[i] ? AMBER : WHITE, 0);
        hit(x, y, 238, 23, PRIORITY, i);
    }
    if (!g.docked && g.sys[HULL] < sys_max[HULL])
        text_at(27, 334, "Dock at a starbase for hull repairs", RED);
    if (!safe)
        text_at(27, 354, "Cannot stand down with hostiles in range", AMBER);
    else if (t) {
        text_at(27, 354, "Time to repair all systems", WHITE);
        end = number(s, t / 1000);
        *end++ = '.';
        end = number(end, (t % 1000) / 100);
        text_at(267, 354, s, WHITE);
        text_at(302, 354, "days", WHITE);
    } else
        text_at(27, 354, "No repairs pending", GREY);
    button(27, 387, 235, 27, "Repair prioritised", AMBER, FIX, 0, safe && p);
    button(273, 387, 243, 27, "Repair all", WHITE, FIX_ALL, 0, safe && t);
}
static void contact_view(void) {
    Object *o = &g.obj[selected];
    int k = o->kind, i, locked = 0;
    int left = min(359, cell_x(o->cell) + 38), top = min(226, cell_y(o->cell) + 15);
    static const char *const bases[] = {"Starbase Alpha", "Starbase Beta",    "Starbase Gamma",
                                        "Starbase Delta", "Starbase Epsilon", "Starbase Zeta",
                                        "Starbase Eta",   "Starbase Theta",   "Starbase Iota"};
    int raw = (o->impaired && k != BASE) ? -1 : 1;
    popup(left, top, 264, k == BASE ? 188 : 143, k == BASE ? bases[selected - 229] : kind_name[k],
          k == BASE ? BLUE : RED);
    metric(left + 9, top + 29, 246, "Hull", o->hull, hp_max[k], WHITE, raw);
    metric(left + 9, top + 52, 246, "Shields", o->shields, shield_max[k], WHITE, raw);
    metric(left + 9, top + 75, 246, "Energy", o->energy, energy_max[k], WHITE, raw);
    if (k == BASE) {
        metric(left + 9, top + 98, 246, "Torpedo stocks", o->stock * 10, 1000, WHITE, 1);
        if (!can_dock(selected) && !g.docked) {
            text_at(left + 9, top + 125,
                    health(COMMS) < 200 ? "Communications offline"
                                        : "Move adjacent. Lower shields.",
                    AMBER);
        }
        button(left + 9, top + 150, 246, 26, g.docked ? "Undock" : "Dock", WHITE, DOCK, 0,
               can_dock(selected) || g.docked);
    } else {
        for (i = 0; i < g.locks; i++)
            if (g.target[i] == selected)
                locked = 1;
        button(left + 9, top + 105, 119, 28, "Add target", WHITE, LOCK, 1, g.locks < max_locks());
        if (locked)
            button(left + 136, top + 105, 119, 28, "Remove", WHITE, UNLOCK, 0, 1);
        else {
            button(left + 136, top + 105, 55, 28, "x2", WHITE, LOCK, 2, g.locks + 2 <= max_locks());
            button(left + 199, top + 105, 56, 28, "x3", WHITE, LOCK, 3, g.locks + 3 <= max_locks());
        }
    }
}
static void log_view(void) {
    int i, available = min(g.log_count, LOG_SIZE), last = g.log_count - log_offset;
    popup(18, 157, 604, 267, "Ship's log", GREEN);
    if (!available)
        text_at(28, 201, "No log entries", DIM);
    for (i = max(g.log_count - available, last - 9); i < last; i++) {
        Log *l = &g.logs[i % LOG_SIZE];
        int y = 190 + 20 * (i - max(g.log_count - available, last - 9));
        char date[20];
        dateline(date, l->day);
        text_at(28, y, date, GREY);
        text_at(101, y, l->text, l->colour);
    }
    button(29, 386, 111, 26, "Older", WHITE, LOG_OLDER, 0, log_offset + 9 < available);
    button(150, 386, 111, 26, "Newer", WHITE, LOG_NEWER, 0, log_offset > 0);
}
static void scores(int x, int y, int w) {
    static const char *const labels[] = {"Scouts destroyed", "Warbirds destroyed",
                                         "Cubus destroyed",  "Time penalty",
                                         "Defeat penalty",   "Total score"};
    int value[6] = {g.kills[0] * 5,
                    g.kills[1] * 10,
                    g.kills[2] * 50,
                    -(g.elapsed + 499) / 1000,
                    g.result == DEFEAT ? -250 : 0,
                    score()},
        i;
    for (i = 0; i < 6; i++) {
        int c = i < 3 ? GREEN : i < 5 ? AMBER : value[i] < 0 ? RED : GREEN;
        char s[18];
        text_at(x, y + i * 23, labels[i], c);
        number(s, value[i]);
        text_at(x + w - text_width(s), y + i * 23, s, c);
    }
}
static void modal_view(void) {
    int i;
    switch (modal) {
    case MAP:
        map_view();
        break;
    case CONTACT:
        contact_view();
        break;
    case STATUS:
        status_view();
        break;
    case LOGS:
        log_view();
        break;
    case MENU:
        popup(12, 194, 304, 230, "Mission score", GREEN);
        scores(23, 226, 281);
        button(23, 384, 281, 28, "BACK TO TITLE SCREEN", WHITE, TO_TITLE, 0, 1);
        break;
    case DESTRUCT:
        popup(248, 270, 387, 154, "DANGER!!", RED);
        text_at(259, 310, "Self-destruct will destroy ship and crew.", AMBER);
        text_at(259, 337, "You have five seconds to abort.", AMBER);
        button(259, 380, 221, 29, "Activate self-destruct", RED, START_TIMER, 0, 1);
        button(489, 380, 135, 29, "Abort", GREEN, ABORT, 0, 1);
        break;
    case COUNTDOWN: {
        int remaining = max(0, 5 - (clock_frame - countdown_at) / 100);
        popup(167, 157, 306, 159, remaining ? "DANGER!!" : "DESTRUCT!!", RED);
        for (i = 0; i < 5; i++) {
            char n[4];
            number(n, 5 - i);
            centre(177 + 56 * i, 221, 55, n, 5 - i == remaining ? RED : SLATE);
        }
        button(179, 270, 282, 30, "Abort", GREEN, ABORT, 0, remaining > 0);
        break;
    }
    }
}
static int starfield_page(void) {
    return page == TITLE || page == ABOUT;
}
static void menu_buttons(void) {
    if (page == ABOUT) {
        button(50, 388, 540, 27, "Back to title screen", WHITE, TO_TITLE, 0, 1);
        return;
    }
    int x = 12, y = 442, w = text_width(website_url);
    int colour = contains(x, y, w, 33, mouse_x, mouse_y) ? WHITE : BLUE;
    button(133, 378, 122, 31, "NEW GAME", WHITE, NEW, 0, 1);
    button(262, 378, 116, 31, "CONTINUE", WHITE, CONTINUE, 0, g.result == PLAYING);
    button(385, 378, 122, 31, "ABOUT", WHITE, HELP, 0, 1);
    button(565, 448, 64, 23, "Quit", DIM, QUIT, 0, 1);
    fill(x, y, w, 33, BLACK);
    text_at(x, y, website_unavailable ? "Open in a web browser" : "Acorn Playground", PALE);
    text_at(x, y + 15, website_url, colour);
    fill(x, y + 30, w, 1, colour);
    hit(x, y, w, 33, WEBSITE, 0);
}
static void about_background(int colour) {
    fill(36, 46, 568, 388, colour);
}
static void about_view(void) {
    static const char *const help[] = {
        "The Fwingons have invaded. Clear all 64 quadrants.",
        "Drag your ship to an empty square for impulse travel.",
        "Select an enemy to inspect it and assign up to three shots.",
        "Phasers break shields. Torpedoes strike hardest against hull.",
        "Click the ship in the shield display to raise or lower shields.",
        "Click a shield arc to charge it from main energy.",
        "Long Range shows hostiles, bases and stars in each quadrant.",
        "Select a destination and speed, then Engage. Slow warp refuels.",
        "Lower shields beside a base. Select the base to dock and resupply.",
        "Click systems in Status to prioritise repairs. Hull needs a base.",
        "Every combat or impulse turn gives local enemies a reply."};
    int i;
    about_background(BLACK);
    box(36, 46, 568, 388, GREEN);
    text_at(50, 64, "ArcTrek  /  How to play", WHITE);
    for (i = 0; i < 11; i++)
        text_at(50, 99 + i * 22, help[i], i == 0 ? AMBER : PALE);
    text_at(50, 355, "Based on TS-Trek by James Randall", GREY);
}
static void prepare_menu(void) {
    int i;
    nhits = 0;
    clear_frame();
    if (page == ABOUT)
        about_view();
    else {
        art(120, 38, WORDMARK, 0);
        art(94, 119, HERO, 0);
        if (save_error)
            centre(0, 419, 640, "Mission could not be saved to disc", AMBER);
    }
    menu_buttons();
    present();
    /* Black panel and button interiors are opaque to the moving stars too. */
    if (page == ABOUT)
        about_background(WHITE);
    for (i = 0; i < nhits; i++)
        fill(hits[i].x, hits[i].y, hits[i].w, hits[i].h, WHITE);
    prepare_menu_mask();
}
static void redraw(void) {
    nhits = 0;
    clear_frame();
    if (page == FINISHED) {
        ending_stars(clock_frame / 6);
        art(140, 174, g.result == VICTORY ? WIN_ART : LOSS_ART, 0);
        final_score(score());
        button(226, 367, 188, 28, "BACK TO TITLE", WHITE, TO_TITLE, 0, 1);
    } else {
        scanner();
        panel();
        if (modal)
            modal_view();
        else if (notice_until > clock_frame && g.log_count) {
            Log *l = &g.logs[(g.log_count - 1) % LOG_SIZE];
            fill(4, 462, 632, 18, BLACK);
            centre(4, 463, 632, l->text, l->colour);
        }
    }
}

static const int dir_x[16] = {0, 98,  181,  237,  256,  237,  181,  98,
                              0, -98, -181, -237, -256, -237, -181, -98};
static const int dir_y[16] = {-256, -237, -181, -98, 0, 98,  181,  237,
                              256,  237,  181,  98,  0, -98, -181, -237};
static int heading(int dx, int dy) {
    int i, best = 0, highest = -1000000;
    for (i = 0; i < 16; i++) {
        int v = dx * dir_x[i] + dy * dir_y[i];
        if (v > highest) {
            highest = v;
            best = i;
        }
    }
    return best;
}
void effect(int kind, int source, int dest) {
    int a = source ? g.obj[source].cell : g.cell, b = dest ? g.obj[dest].cell : g.cell;
    int x = cell_x(a) + 25, y = cell_y(a) + 25, ex = cell_x(b) + 25, ey = cell_y(b) + 25;
    int start, now, t, frame_time = -1;
    int aim = heading(ex - x, ey - y), initial = g.obj[source].facing,
        delta = (aim - initial + 24) % 16 - 8;
    int turn = (kind == ENEMY_BEAM && g.obj[source].kind != CUBUS) ? 100 : 0;
    int duration = (kind == JUMP        ? 245
                    : kind == EXPLOSION ? 65
                    : kind == MISSILE   ? 65
                    : kind == BEAM      ? 150
                                        : 100) +
                   turn,
        played = 0, first = 1;
    if (kind != JUMP) {
        animating_actor = turn ? source : 0;
        redraw();
        animating_actor = 0;
        prepare_scanner_effect(kind, x, y, ex, ey, turn);
    }
    start = now = time_cs();
    do {
        int i, phase;
        t = now - start;
        if (t == frame_time) {
            now = time_cs();
            continue;
        }
        frame_time = t;
        clock_frame = now;
        if (turn)
            g.obj[source].facing = (16 + initial + delta * min(t, turn) / turn) % 16;
        if (kind != JUMP && !played && t >= turn) {
            play_sound(kind == BEAM         ? 3
                       : kind == ENEMY_BEAM ? 4
                       : kind == MISSILE    ? 5
                       : dest               ? 6
                                            : 7);
            played = 1;
        }
        phase = min(100, max(0, (t - turn) * 100 / (duration - turn)));
        if (kind == JUMP) {
            unsigned seed = 47;
            clear_frame();
            for (i = 0; i < 104; i++) {
                int dx, dy, r, r0;
                seed = 1664525 * seed + 1013904223;
                dx = ((seed >> 16) % 641) - 320;
                seed = 1664525 * seed + 1013904223;
                dy = ((seed >> 16) % 481) - 240;
                r = 12 + ((i * 17 + t * 2) % 150);
                r0 = max(0, r - 3 - t / 9);
                line(320 + dx * r0 / 100, 240 + dy * r0 / 100, 320 + dx * r / 100,
                     240 + dy * r / 100, i % 6 ? SILVER : BLUE);
            }
            if (t < 200) {
                int progress = t * t / 400;
                warp_ship(405 - 165 * progress / 100, 112 - 73 * progress / 100);
            } else if (t < 220) {
                int flash = 9 - absolute(t - 210) * 8 / 10;
                fill(0, 0, 640, 480, flash);
            }
        } else {
            if (!first)
                restore_scanner_background();
            if (turn && health(SENSORS) >= 200)
                art(cell_x(a), cell_y(a), art_for(source), g.obj[source].impaired);
            if (kind == EXPLOSION) {
                for (i = 0; i < 48; i++) {
                    int d = i % 16, r = (i / 16 + 1) * phase / 6, px = ex + dir_x[d] * r / 256,
                        py = ey + dir_y[d] * r / 256;
                    fill(px, py, 2 + (100 - phase) / 15, 2 + (100 - phase) / 15,
                         i % 3 == 0   ? WHITE
                         : i % 3 == 1 ? AMBER
                                      : RED);
                }
            } else if (t >= turn && kind == MISSILE) {
                int px = x + (ex - x) * phase / 100, py = y + (ey - y) * phase / 100;
                line(px, py, x + (ex - x) * max(0, phase - 16) / 100,
                     y + (ey - y) * max(0, phase - 16) / 100, RED);
                fill(px - 2, py - 2, 5, 5, AMBER);
                pixel(px, py, WHITE);
            } else if (kind == BEAM) {
                int start_dir = (aim + 8) % 16, steps = phase < 40 ? phase / 5
                                                        : phase < 65
                                                            ? 8
                                                            : max(0, (90 - phase) * 8 / 25);
                int ox = x, oy = y - 7, j, sign;
                for (sign = -1; sign <= 1; sign += 2)
                    for (j = 0; j < steps; j++) {
                        int a = (32 + (phase < 65 ? start_dir : aim) + sign * j) % 16;
                        int b = (a + 16 + sign) % 16;
                        line(ox + dir_x[a] * 8 / 256, oy + dir_y[a] * 8 / 256,
                             ox + dir_x[b] * 8 / 256, oy + dir_y[b] * 8 / 256, RED);
                    }
                if (phase >= 40) {
                    int progress = min(100, (phase - 40) * 4),
                        retract = max(0, (phase - 85) * 100 / 15);
                    ox += dir_x[aim] * 8 / 256;
                    oy += dir_y[aim] * 8 / 256;
                    line(ox + (ex - ox) * retract / 100, oy + (ey - oy) * retract / 100,
                         ox + (ex - ox) * progress / 100, oy + (ey - oy) * progress / 100, RED);
                }
            } else if (t >= turn) {
                int cross = 12, progress = min(100, phase * 2);
                int x2 = x + (ex - x) * progress / 100, y2 = y + (ey - y) * progress / 100;
                for (i = -1; i <= 1; i += 2) {
                    int sx = x + i * dir_x[(aim + 4) % 16] * cross / 256;
                    int sy = y + i * dir_y[(aim + 4) % 16] * cross / 256;
                    line(sx, sy, x2, y2, kind == BEAM ? RED : GREEN);
                }
                fill(x2 - 1, y2 - 1, 3, 3, WHITE);
            }
        }
        if (kind != JUMP)
            wait_vsync();
        if (kind == JUMP || first)
            present();
        else
            present_scanner_effect();
        first = 0;
        now = time_cs();
    } while (now - start < duration);
    if (kind != JUMP)
        restore_scanner_background();
    if (turn)
        g.obj[source].facing = aim;
    dirty = 1;
}
static void close_overlay(void) {
    modal = NONE;
    drag = 0;
    slider = 0;
    dirty = 1;
}
static void finish_action(int old_logs) {
    if (g.log_count > old_logs)
        notice_until = time_cs() + 260;
    if (g.result == VICTORY || g.result == DEFEAT) {
        if (g.result == VICTORY)
            effect(JUMP, 0, 0);
        else
            break_apart();
        finish_at = time_cs() + 650;
        page = FINISHED;
        close_overlay();
    }
    dirty = 1;
    mark_save();
}
static void flush_save(void) {
    save_due = 0;
    if (!save_mission()) {
        if (!save_error) {
            log_event(AMBER, "Disc save failed. Mission remains in memory.");
            notice_until = time_cs() + 350;
        }
        save_error = 1;
    } else
        save_error = 0;
    dirty = 1;
}
static void slide_to(int cmd, int px) {
    int x = cmd == POWER ? 421 : 19, w = cmd == POWER ? 208 : 179;
    int step = 1 + min(9, max(0, px - x) * 10 / w);
    if (cmd == POWER)
        g.power = step * 750;
    else
        g.speed = step;
    dirty = 1;
    mark_save();
}
static void act(int cmd, int arg) {
    int old_logs = g.log_count, i;
    dirty = 1;
    switch (cmd) {
    case NEW:
        new_game((unsigned)time_cs() * 7919 + g.random);
        page = BRIDGE;
        modal = NONE;
        tab = 0;
        notice_until = 0;
        mark_save();
        break;
    case CONTINUE:
        if (g.result == PLAYING) {
            page = BRIDGE;
            close_overlay();
        }
        break;
    case HELP:
        page = ABOUT;
        break;
    case WEBSITE:
        if (!open_uri(website_url)) {
            website_unavailable = 1;
            break;
        }
        /* Return control to the desktop so its URL handler can run. */
        /* fall through */
    case QUIT:
        if (save_due || (save_error && g.result))
            flush_save();
        quit = 1;
        break;
    case TO_TITLE:
        if (save_due || (save_error && g.result))
            flush_save();
        page = TITLE;
        website_unavailable = 0;
        close_overlay();
        break;
    case CLOSE:
        if (modal != COUNTDOWN)
            close_overlay();
        break;
    case OPEN_MAP:
        modal = MAP;
        destination = g.q;
        build_counts();
        break;
    case OPEN_STATUS:
        modal = STATUS;
        break;
    case OPEN_LOGS:
        modal = LOGS;
        log_offset = 0;
        break;
    case OPEN_MENU:
        modal = MENU;
        break;
    case INSPECT:
        selected = arg;
        modal = CONTACT;
        break;
    case SET_QUADRANT:
        destination = arg;
        break;
    case SET_WARP:
    case POWER:
        slider = cmd;
        slide_to(cmd, mouse_x);
        break;
    case ENGAGE:
        if (destination != g.q && g.energy + warp_delta(destination) >= 0) {
            close_overlay();
            warp_to(destination);
            finish_action(old_logs);
        }
        break;
    case PRIORITY:
        g.priority[arg] = !g.priority[arg];
        mark_save();
        break;
    case FIX:
    case FIX_ALL:
        repair(cmd == FIX);
        finish_action(old_logs);
        break;
    case LOG_OLDER:
        log_offset = min(max(0, min(g.log_count, LOG_SIZE) - 9), log_offset + 9);
        break;
    case LOG_NEWER:
        log_offset = max(0, log_offset - 9);
        break;
    case ARM:
        modal = DESTRUCT;
        break;
    case ABORT:
        if (modal != COUNTDOWN || time_cs() - countdown_at < 500)
            close_overlay();
        break;
    case START_TIMER:
        modal = COUNTDOWN;
        countdown_at = time_cs();
        last_count = -1;
        break;
    case LOCK:
        add_target(selected, arg);
        close_overlay();
        mark_save();
        break;
    case UNLOCK:
        for (i = g.locks - 1; i >= 0; i--)
            if (g.target[i] == selected)
                remove_lock(i);
        close_overlay();
        mark_save();
        break;
    case REMOVE:
        remove_lock(arg);
        mark_save();
        break;
    case DOCK:
        close_overlay();
        docking(selected);
        finish_action(old_logs);
        break;
    case TAB:
        tab = arg;
        break;
    case FIRE:
        fire_weapon(arg);
        finish_action(old_logs);
        break;
    case SHIELDS: {
        int dx = mouse_x - 583, dy = mouse_y - 142, r2 = dx * dx + dy * dy;
        if (arg || r2 < 21 * 21)
            toggle_shields();
        else if (r2 <= 45 * 45)
            charge(absolute(dx) > absolute(dy) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0));
        mark_save();
        break;
    }
    case CHARGE:
        charge(arg);
        mark_save();
        break;
    case TRANSFER:
        transfer();
        mark_save();
        break;
    case EQUALIZE:
        equalize();
        mark_save();
        break;
    case DRAG:
        drag = 1;
        drag_dx = mouse_x - cell_x(g.cell);
        drag_dy = mouse_y - cell_y(g.cell);
        break;
    }
}
static void keyboard(int key) {
    if (key >= 'A' && key <= 'Z')
        key += 32;
    if (page == TITLE) {
        if (key == 'n' || key == 13)
            act(NEW, 0);
        if (key == 'c')
            act(CONTINUE, 0);
        if (key == 'a' || key == 'h')
            act(HELP, 0);
        if (key == 'q' || key == 27)
            act(QUIT, 0);
    } else if (page == ABOUT || page == FINISHED) {
        if (key == 13 || key == 27 || key == ' ')
            act(TO_TITLE, 0);
    } else if (modal == COUNTDOWN) {
        if (key == 27 || key == 'a')
            act(ABORT, 0);
    } else if (modal) {
        if (key == 27)
            act(CLOSE, 0);
        else if (modal == MAP) {
            if (key == 13)
                act(ENGAGE, 0);
            if (key == 136 && (destination & 7) > 0)
                destination--;
            if (key == 137 && (destination & 7) < 7)
                destination++;
            if (key == 138 && destination < 56)
                destination += 8;
            if (key == 139 && destination >= 8)
                destination -= 8;
            if (key == '+' || key == '=') {
                g.speed = min(10, g.speed + 1);
                mark_save();
            }
            if (key == '-') {
                g.speed = max(1, g.speed - 1);
                mark_save();
            }
            dirty = 1;
        } else if (modal == MENU && key == 't')
            act(TO_TITLE, 0);
    } else {
        if (key == 'l')
            act(OPEN_MAP, 0);
        if (key == 's')
            act(OPEN_STATUS, 0);
        if (key == 'g')
            act(OPEN_LOGS, 0);
        if (key == 'm' || key == 27)
            act(OPEN_MENU, 0);
        if (key == ' ')
            act(SHIELDS, 1);
        if (key == 'p' && weapon_ready(0))
            act(FIRE, 0);
        if (key == 't' && weapon_ready(1))
            act(FIRE, 1);
    }
}
void game_main(void) {
    int previous = 0, last_frame = -100;
    if (!display_open()) {
        const char *s = "ArcTrek: unable to open display or artwork.";
        extern void write_char(int);
        while (*s)
            write_char(*s++);
        write_char(13);
        write_char(10);
        return;
    }
    restore_mission();
    sound_open();
    page = TITLE;
    clock_frame = time_cs();
    prepare_menu();
    animate_menu_stars(clock_frame);
    while (!quit) {
        int key, b, old_x = mouse_x, old_y = mouse_y, now = time_cs(), h, old_logs;
        clock_frame = now;
        if (page == FINISHED && now >= finish_at)
            act(TO_TITLE, 0);
        if (save_due && now >= save_due && !drag && !slider)
            flush_save();
        if (modal == COUNTDOWN) {
            int ticks = now - countdown_at, count = min(5, ticks / 100);
            if (ticks >= 800) {
                close_overlay();
                g.result = DEFEAT;
                effect(EXPLOSION, 0, 0);
                finish_action(g.log_count);
            } else if (count != last_count || (count == 5 && now - last_frame >= 15)) {
                play_sound(0);
                last_count = count;
                dirty = 1;
            }
        }
        if (starfield_page()) {
            if (dirty)
                prepare_menu();
            wait_vsync();
            animate_menu_stars(time_cs());
            dirty = 0;
        } else if (dirty || now - last_frame >= 40) {
            redraw();
            present();
            dirty = 0;
            last_frame = now;
        }
        key = poll_key(starfield_page() ? 0 : 2);
        read_mouse(&mouse_x, &mouse_y, &b);
        if (key >= 0)
            keyboard(key);
        h = find_hit(mouse_x, mouse_y);
        if (h != hovered) {
            hovered = h;
            if (starfield_page() && !dirty) {
                /* Buttons stay opaque even when their hover colours change. */
                begin_screen_drawing();
                nhits = 0;
                menu_buttons();
                end_screen_drawing();
            } else
                dirty = 1;
        }
        if ((b & 4) && !(previous & 4)) {
            if (h >= 0)
                act(hits[h].command, hits[h].arg);
            else if (modal && modal != COUNTDOWN &&
                     !contains(popup_x, popup_y, popup_w, popup_h, mouse_x, mouse_y))
                close_overlay();
        } else if ((b & 4) && (old_x != mouse_x || old_y != mouse_y)) {
            if (drag)
                dirty = 1;
            if (slider)
                slide_to(slider, mouse_x);
        } else if (!(b & 4) && (previous & 4)) {
            if (drag) {
                int cell = cell_at(mouse_x, mouse_y);
                drag = 0;
                old_logs = g.log_count;
                if (impulse_to(cell))
                    finish_action(old_logs);
                dirty = 1;
            }
            if (slider) {
                slide_to(slider, mouse_x);
                slider = 0;
            }
        }
        if ((b & 2) && !(previous & 2) && page == BRIDGE && !modal)
            act(OPEN_MENU, 0);
        previous = b;
    }
    sound_close();
    display_close();
}
