#ifndef ARCTREK_DISPLAY_H
#define ARCTREK_DISPLAY_H
#include "game.h"
#ifdef VGA
#define HEIGHT 480
#define MODE 27
#define ART_BYTES 142000
#else
#define HEIGHT 256
#define MODE 12
#define ART_BYTES 78000
#endif
enum {
    HERO,
    WORDMARK,
    PLAYER_ART,
    STAR_ART,
    BASE_ART,
    SCOUT_ART,
    WARBIRD_ART,
    CUBE_ART,
    SMALL_SHIP = 38,
    FONT_START = 39,
    WARP_SHIP = 134,
    LOSS_ART,
    WIN_ART
};
int display_open(void);
void display_close(void);
void present(void);
void prepare_scanner_effect(int kind, int x, int y, int ex, int ey, int rotating);
void restore_scanner_background(void);
void present_scanner_effect(void), begin_screen_drawing(void), end_screen_drawing(void);
void clear_frame(void);
void pixel(int x, int y, int colour);
void fill(int x, int y, int w, int h, int colour);
void line(int x0, int y0, int x1, int y1, int colour);
void box(int x, int y, int w, int h, int colour);
void art(int x, int y, int which, int damaged);
void break_apart(void);
void final_score(int score);
void warp_ship(int centre_y, int size);
void text_at(int x, int y, const char *s, int colour);
int text_width(const char *s);
void centre(int x, int y, int width, const char *s, int colour);
void ending_stars(int t);
void prepare_menu_mask(void), animate_menu_stars(unsigned now), wait_vsync(void);
void shield_ring(int x, int y);
void read_mouse(int *x, int *y, int *buttons);
void game_main(void);
int open_uri(const char *uri);
int poll_key(int timeout), time_cs(void), file_length(const char *path),
    file_load(const char *path, void *ptr), file_save(const char *path, void *ptr, int len);
void sound_open(void), sound_close(void);
char *number(char *s, int n);
void sound_note(int pitch, int duration);
#endif
