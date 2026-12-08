#include "display.h"

extern void write_char(int c), vdu_values(const int *list, int *out), mouse_state(int state[3]);
extern int current_mode(void), pointer_shape(int n);
static const unsigned palette[16] = {0x000, 0x111, 0x222, 0x333, 0x444, 0x666, 0x888, 0xaaa,
                                     0xccc, 0xeed, 0x0b5, 0xe82, 0xf44, 0x48f, 0x345, 0x722};
/* Eight 4bpp pixels per word. During the menu animation the same RAM
   holds one opacity bit per pixel and a journal of changed video bytes. */
static union {
    unsigned pixels[HEIGHT * 80];
    struct {
        Byte opaque[HEIGHT * 80];
        unsigned changes[HEIGHT * 60];
    } title;
} backing;
#define frame backing.pixels
static unsigned art_data[(ART_BYTES + 3) / 4];
static unsigned *screen;
static unsigned *canvas = frame;
static Byte transparent_mask[256];
static int old_mode, old_pointer;
static Byte rings[90 * 90];
static int sy(int y) {
#ifdef VGA
    return y;
#else
    /* The normal layout is within +/- 1024. Here the reciprocal is exact
       for the visible positive range and avoids a software division per dot. */
    if ((unsigned)y <= 1024)
        return (unsigned)((y * 8 + 8) * 4369) >> 16;
    return (y * 8 + 7) / 15;
#endif
}
static void dot(int x, int y, int c) {
    Byte *p;
    if ((unsigned)x >= 640 || (unsigned)y >= HEIGHT)
        return;
    p = ((Byte *)canvas) + y * 320 + (x >> 1);
    if (x & 1)
        *p = (*p & 15) | (c << 4);
    else
        *p = (*p & 240) | c;
}
void pixel(int x, int y, int c) {
    dot(x, sy(y), c);
}
void clear_frame(void) {
    unsigned *p = frame, *end = p + HEIGHT * 80;
    while (p < end)
        *p++ = 0;
}
void present(void) {
    volatile unsigned *out = screen;
    const unsigned *p = frame, *end = p + HEIGHT * 80;
    while (p < end) {
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
        out[3] = p[3];
        out += 4;
        p += 4;
    }
}
/* A volley can cross the whole scanner, but each scanline contains only
   a short stretch of its path. Keep the pristine words under those stretches
   so every frame can be assembled in RAM before the monitor sees it. */
typedef struct {
    Byte left, end;
} ScanSpan;
static ScanSpan combat_rows[HEIGHT];
static int first_row, end_row;
/* The widest diagonal across the 8x8 scanner occupies 3,890 VGA words,
   or 2,101 at standard resolution, including the turning ship. */
static unsigned combat_background[HEIGHT * 9];

static void include_combat_rect(int left, int top, int right, int bottom) {
    int y, first_word = max(0, left) >> 3, end_word = (min(640, right) + 7) >> 3;
    top = max(0, sy(top));
    bottom = min(HEIGHT, sy(bottom) + 1);
    if (first_word >= end_word || top >= bottom)
        return;
    first_row = min(first_row, top);
    end_row = max(end_row, bottom);
    for (y = top; y < bottom; y++) {
        ScanSpan *span = &combat_rows[y];
        if (!span->end || span->left > first_word)
            span->left = first_word;
        if (span->end < end_word)
            span->end = end_word;
    }
}

void prepare_scanner_effect(int kind, int x, int y, int ex, int ey, int rotating) {
    unsigned *background = combat_background;
    int i, row;
    memset(combat_rows, 0, sizeof(combat_rows));
    first_row = HEIGHT;
    end_row = 0;
    if (kind == EXPLOSION) {
        /* The outer particles travel 50 pixels and have a positive-size tail. */
        include_combat_rect(ex - 50, ey - 50, ex + 58, ey + 58);
    } else {
        /* Beam emitters, the phaser ring and the torpedo head all stay
           within 16 pixels of the centreline. */
        int dx = ex - x, dy = ey - y;
        int steps = 1 + (max(absolute(dx), absolute(dy)) >> 3);
        int px = x, py = y;
        for (i = 1; i <= steps; i++) {
            int nx = x + dx * i / steps, ny = y + dy * i / steps;
            include_combat_rect(min(px, nx) - 16, min(py, ny) - 16,
                                max(px, nx) + 17, max(py, ny) + 17);
            px = nx;
            py = ny;
        }
        if (rotating)
            include_combat_rect(x - 28, y - 25, x + 28, y + 26);
    }
    for (row = first_row; row < end_row; row++)
        for (i = combat_rows[row].left; i < combat_rows[row].end; i++)
            *background++ = frame[row * 80 + i];
}

void restore_scanner_background(void) {
    const unsigned *background = combat_background;
    int y, x;
    for (y = first_row; y < end_row; y++)
        for (x = combat_rows[y].left; x < combat_rows[y].end; x++)
            frame[y * 80 + x] = *background++;
}

void present_scanner_effect(void) {
    int y, x;
    for (y = first_row; y < end_row; y++)
        for (x = combat_rows[y].left; x < combat_rows[y].end; x++)
            screen[y * 80 + x] = frame[y * 80 + x];
}

void begin_screen_drawing(void) {
    canvas = screen;
}
void end_screen_drawing(void) {
    canvas = frame;
}
void fill(int x, int y, int w, int h, int c) {
    int row, last = min(HEIGHT, max(sy(y) + 1, sy(y + h))), left = max(0, x),
             right = min(640, x + w);
    if (right <= left || h <= 0)
        return;
    for (row = max(0, sy(y)); row < last; row++) {
        int i = left;
        Byte *p = (Byte *)canvas + row * 320;
        if (i & 1) {
            p[i >> 1] = (p[i >> 1] & 15) | (c << 4);
            i++;
        }
        for (; i + 1 < right; i += 2)
            p[i >> 1] = c * 17;
        if (i < right)
            p[i >> 1] = (p[i >> 1] & 240) | c;
    }
}
void box(int x, int y, int w, int h, int c) {
    fill(x, y, w, 1, c);
    fill(x, y + h - 1, w, 1, c);
    fill(x, y, 1, h, c);
    fill(x + w - 1, y, 1, h, c);
}
void line(int x, int y, int xx, int yy, int c) {
    int dx = absolute(xx - x), sx = x < xx ? 1 : -1, dy, step, error, e;
    y = sy(y);
    yy = sy(yy);
    dy = -absolute(yy - y);
    step = y < yy ? 1 : -1;
    error = dx + dy;
    for (;;) {
        dot(x, y, c);
        if (x == xx && y == yy)
            break;
        e = 2 * error;
        if (e >= dy) {
            error += dy;
            x += sx;
        }
        if (e <= dx) {
            error += dx;
            y += step;
        }
    }
}
static const Byte *asset(int id) {
    return (const Byte *)art_data + art_data[id];
}
static int u16(const Byte *p) {
    return p[0] + (p[1] << 8);
}
void art(int x, int y, int which, int damaged) {
    const Byte *p = asset(which);
    int w = u16(p), h = u16(p + 2), i, j, noise = damaged ? time_cs() : 0;
    p += 4;
    y = sy(y);
    if (!damaged && !(x & 1) && !(w & 1) && x >= 0 && y >= 0 && x + w <= 640 && y + h <= HEIGHT) {
        for (j = 0; j < h; j++) {
            Byte *dest = (Byte *)canvas + (y + j) * 320 + x / 2;
            for (i = 0; i < w / 2; i++) {
                int v = *p++;
                dest[i] = (dest[i] & transparent_mask[v]) | v;
            }
        }
        return;
    }
    for (j = 0; j < h; j++, p += (w + 1) / 2) {
        int shift = damaged ? ((j + noise) % 5 - 2) : 0;
        if (damaged && ((j + noise) % 5 == 0))
            continue;
        for (i = 0; i < w; i++) {
            int c = (p[i >> 1] >> ((i & 1) * 4)) & 15;
            if (c)
                dot(x + i + shift, y + j, c);
        }
    }
}
void warp_ship(int centre_y, int size) {
    const Byte *p = asset(WARP_SHIP);
    int width = u16(p), height = u16(p + 2), left = 320 - size / 2, top = sy(centre_y - size / 2);
    int h = max(1, sy(size)), sx[112], x, y;
    p += 4;
    for (x = 0; x < size; x++)
        sx[x] = x * width / size;
    for (y = 0; y < h; y++) {
        const Byte *row = p + (y * height / h) * ((width + 1) / 2);
        for (x = 0; x < size; x++) {
            int src = sx[x], c = (row[src / 2] >> ((src & 1) * 4)) & 15;
            if (c)
                dot(left + x, top + y, c);
        }
    }
}
static const Byte *glyph(char c) {
    return asset(FONT_START + ((c >= 32 && c <= 126) ? c : '?') - 32);
}
int text_width(const char *s) {
    int w = 0;
    while (*s)
        w += glyph(*s++)[0];
    return w;
}
void text_at(int x, int y, const char *s, int c) {
    int top = sy(y);
    while (*s) {
        const Byte *p = glyph(*s++);
        int w = p[0], h = p[2], j;
        for (j = 0; j < h; j++) {
            unsigned faint = u16(p + 4 + 4 * j), bits = u16(p + 6 + 4 * j);
            int i = 0;
            int shade = c == WHITE   ? GREY
                        : c == PALE  ? DIM
                        : c == RED   ? MAROON
                        : c >= GREEN ? SLATE
                                     : max(1, c - 2);
            while (faint) {
                if (faint & 1)
                    dot(x + i, top + j, shade);
                faint >>= 1;
                i++;
            }
            i = 0;
            while (bits) {
                if (bits & 1)
                    dot(x + i, top + j, c);
                bits >>= 1;
                i++;
            }
        }
        x += w;
    }
}
void centre(int x, int y, int w, const char *s, int c) {
    text_at(x + (w - text_width(s)) / 2, y, s, c);
}
char *number(char *s, int n) {
    char tmp[12];
    int i = 0, j = 0;
    unsigned v = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    if (n < 0)
        s[j++] = '-';
    do {
        tmp[i++] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (i)
        s[j++] = tmp[--i];
    s[j] = 0;
    return s + j;
}
static void prep_rings(void) {
    int x, y;
    for (y = 0; y < 90; y++)
        for (x = 0; x < 90; x++) {
            int dx = x - 45, dy = y - 45, r = root(dx * dx + dy * dy), band = (44 - r) / 7, side;
            if (r > 44 || r < 21 || (44 - r) % 7 >= 3 || absolute(absolute(dx) - absolute(dy)) <= 1)
                continue;
            side = absolute(dx) > absolute(dy) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0);
            rings[y * 90 + x] = 1 + band + side * 4;
        }
}
void shield_ring(int x, int y) {
    int i, j;
    for (j = 0; j < 90; j++)
        for (i = 0; i < 90; i++) {
            int code = rings[j * 90 + i] - 1;
            if (code >= 0) {
                int e = g.shield[code / 4], threshold = (3 - code % 4) * 1250;
                int on = e > 0 && e >= threshold, c = on ? (e < 1250   ? RED
                                                            : e < 2500 ? AMBER
                                                                       : WHITE)
                                                         : STEEL;
                if (!g.raised)
                    c = on ? DIM : DARK;
                pixel(x + i, y + j, c);
            }
        }
    art(x + 30, y + 30, SMALL_SHIP, 0);
}
/* Break the last bridge frame into chunks of screen words. The unmodified
   image in ordinary RAM is the source for every frame of the explosion. */
void break_apart(void) {
    int start = time_cs(), elapsed;
    do {
        int x, y, row, slip;
        unsigned *dest = screen;
        elapsed = time_cs() - start;
        slip = elapsed * elapsed / 80 + elapsed;
        for (row = 0; row < HEIGHT * 80; row++)
            dest[row] = 0;
        for (y = 0; y < 15; y++)
            for (x = 0; x < 20; x++) {
                int velocity = 2 + (x * 3 + y * 7) % 5;
                int tx = x * 4 + (x - 10) * slip * velocity / 160;
                int ty = sy(y * 32 + (y * 32 - 235) * slip * velocity / 360);
                int top = sy(y * 32), bottom = sy((y + 1) * 32);
                if (tx < 0 || tx > 76)
                    continue;
                for (row = 0; row < bottom - top; row++)
                    if ((unsigned)(ty + row) < HEIGHT) {
                        unsigned *to = screen + (ty + row) * 80 + tx;
                        const unsigned *from = frame + (top + row) * 80 + x * 4;
                        to[0] = from[0];
                        to[1] = from[1];
                        to[2] = from[2];
                        to[3] = from[3];
                    }
            }
    } while (elapsed < 150);
}
void final_score(int score) {
    char s[40] = "FINAL SCORE: ";
    const char *p = s;
    int x;
    number(s + 13, score);
    x = 320 - text_width(s);
    while (*p) {
        const Byte *ch = glyph(*p++);
        int row;
        for (row = 0; row < ch[2]; row++) {
            unsigned bits = u16(ch + 6 + row * 4), soft = u16(ch + 4 + row * 4);
            int at = x, y = sy(245) + 2 * row;
            while (bits || soft) {
                if ((bits | soft) & 1) {
                    int c = (bits & 1) ? WHITE : GREY;
                    dot(at, y, c);
                    dot(at + 1, y, c);
                    dot(at, y + 1, c);
                    dot(at + 1, y + 1, c);
                }
                at += 2;
                bits >>= 1;
                soft >>= 1;
            }
        }
        x += 2 * ch[0];
    }
}
/* Camera-space positions and a reciprocal table keep division out of the
   animation loop. A depth cycle takes about 2.2 seconds, as in TS-Trek. */
#ifdef VGA
#define MENU_STARS 400
#else
#define MENU_STARS 208
#endif
typedef struct {
    int x, y;
    unsigned phase, rate;
} MenuStar;
static MenuStar menu_stars[MENU_STARS];
static unsigned change_count;
static unsigned reciprocal[257];

static void init_menu_stars(void) {
    unsigned seed = 42;
    int i;
    for (i = 1; i <= 256; i++)
        reciprocal[i] = 65536u / i;
    for (i = 0; i < MENU_STARS; i++) {
        MenuStar *s = &menu_stars[i];
        do {
            seed = seed * 1664525 + 1013904223;
            s->x = (int)(seed >> 22) - 512;
            seed = seed * 1664525 + 1013904223;
            s->y = (int)(seed >> 22) - 512;
        } while (s->x * s->x + s->y * s->y > 512 * 512);
        s->x = (s->x * 264) >> 9;
        s->y = (s->y * (HEIGHT * 55 / 100)) >> 9;
        seed = seed * 1664525 + 1013904223;
        s->phase = seed >> 16;
        s->rate = 258 + ((seed >> 4) & 255) * 74 / 256;
    }
}

void prepare_menu_mask(void) {
    int i;
    for (i = 0; i < HEIGHT * 80; i++) {
        unsigned word = frame[i];
        unsigned bits = 0, bit;
        for (bit = 1; bit <= 128; bit <<= 1, word >>= 4)
            if (word & 15)
                bits |= bit;
        backing.title.opaque[i] = bits;
    }
    change_count = 0;
}

static void paint_trail(int x, int y, int end_x, int end_y, unsigned colour) {
    int dx = end_x - x, dy = end_y - y;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -640 : 640;
    int pos = y * 640 + x, end = end_y * 640 + end_x, error, twice;
    Byte *video = (Byte *)screen;
    unsigned *log = backing.title.changes + change_count;
    dx = dx < 0 ? -dx : dx;
    dy = dy < 0 ? dy : -dy;
    /* Reserve the longest possible write sequence before entering the loop. */
    if (change_count + (unsigned)(dx > -dy ? dx : -dy) + 1 > HEIGHT * 60)
        return;
    error = dx + dy;
    for (;;) {
        if (!(backing.title.opaque[pos >> 3] & (1 << (pos & 7)))) {
            unsigned offset = (unsigned)pos >> 1, old = video[offset];
            *log++ = (offset << 8) | old;
            video[offset] = pos & 1 ? (old & 15) | (colour << 4) : (old & 240) | colour;
        }
        if (pos == end)
            break;
        twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            pos += sx;
        }
        if (twice <= dx) {
            error += dx;
            pos += sy;
        }
    }
    change_count = log - backing.title.changes;
}

void animate_menu_stars(unsigned now) {
    int i;
    Byte *video = (Byte *)screen;
    /* Reverse order restores the exact original even for overlapping trails
       or for two pixels sharing the same byte. */
    while (change_count) {
        unsigned entry = backing.title.changes[--change_count];
        video[entry >> 8] = (Byte)entry;
    }
    for (i = 0; i < MENU_STARS; i++) {
        const MenuStar *s = &menu_stars[i];
        unsigned z = 256 - (((now * s->rate + s->phase) >> 8) & 255);
        unsigned tail, scale = reciprocal[z];
        int x = 320 + ((s->x * (int)scale) >> 8);
        int y = HEIGHT / 2 + ((s->y * (int)scale) >> 8);
        int start_x, start_y;
        if ((unsigned)x >= 640 || (unsigned)y >= HEIGHT)
            continue;
        tail = z + ((s->rate * 6) >> 8);
        scale = reciprocal[tail < 256 ? tail : 256];
        start_x = 320 + ((s->x * (int)scale) >> 8);
        start_y = HEIGHT / 2 + ((s->y * (int)scale) >> 8);
        paint_trail(start_x, start_y, x, y, 4 + ((256 - z) >> 6));
    }
}

static int star_x[200], star_y[200];
void ending_stars(int t) {
    int i;
    for (i = 0; i < 200; i++) {
        int dx = star_x[i] - 320, dy = star_y[i] - 240;
        int depth = 32 + ((i * 19 + t * (1 + i % 3)) & 255);
        int stretch = depth * depth / 256;
        int x = 320 + dx * stretch / 100, y = 240 + dy * stretch / 100;
        if ((unsigned)x < 640 && (unsigned)y < 480) {
            int tail = 1 + stretch / 25;
            line(x - dx * tail / 180, y - dy * tail / 180, x, y, 2 + min(6, stretch / 30));
        }
    }
}
int display_open(void) {
    static const int vars[] = {148, 11, 12, 9, -1};
#ifdef VGA
    const char *path = "<ArcTrek$Dir>.VGAArt";
#else
    const char *path = "<ArcTrek$Dir>.ClassicArt";
#endif
    int i, v[4], length = file_length(path);
    unsigned seed = 46271;
    if (length <= 0 || length > (int)sizeof(art_data) || !file_load(path, art_data))
        return 0;
    old_mode = current_mode();
    old_pointer = pointer_shape(0);
    write_char(22);
    write_char(MODE);
    vdu_values(vars, v);
    if (v[1] != 639 || v[2] != HEIGHT - 1 || v[3] != 2) {
        display_close();
        return 0;
    }
    screen = (unsigned *)v[0];
    for (i = 0; i < 256; i++)
        transparent_mask[i] = ((i & 15) ? 0 : 15) | ((i & 240) ? 0 : 240);
    for (i = 0; i < 16; i++) {
        unsigned rgb = palette[i];
        write_char(19);
        write_char(i);
        write_char(16);
        write_char(((rgb >> 8) & 15) * 17);
        write_char(((rgb >> 4) & 15) * 17);
        write_char((rgb & 15) * 17);
    }
    write_char(23);
    write_char(1);
    for (i = 0; i < 8; i++)
        write_char(0);
    for (i = 0; i < 200; i++) {
        seed = seed * 1664525 + 1013904223;
        star_x[i] = (seed >> 12) % 640;
        seed = seed * 1664525 + 1013904223;
        star_y[i] = (seed >> 12) % 480;
    }
    init_menu_stars();
    prep_rings();
    pointer_shape(1);
    return 1;
}
void display_close(void) {
    write_char(22);
    write_char(old_mode);
    pointer_shape(old_pointer);
}
void read_mouse(int *x, int *y, int *buttons) {
    int m[3];
    mouse_state(m);
    *x = min(639, max(0, m[0] / 2));
#ifdef VGA
    *y = min(479, max(0, 479 - m[1] / 2));
#else
    *y = min(479, max(0, 479 - m[1] * 480 / 1024));
#endif
    *buttons = m[2];
}
