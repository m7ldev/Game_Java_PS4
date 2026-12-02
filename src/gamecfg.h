/*
 * Game Java - settings of the running game (screen, picture, controls,
 * performance). From v1.5 the settings are GLOBAL: one shared file
 * GJ_DIR/m7l_defaults.cfg is read and written for every game.
 */
#ifndef M7L_GAMECFG_H
#define M7L_GAMECFG_H

/* controller buttons */
enum { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_X, BTN_O, BTN_SQ, BTN_TRI, BTN_L1, BTN_R1, BTN_L2, BTN_R2,
       BTN_START, BTN_SELECT, BTN_L3, BTN_R3, NBTN };
/* phone keys a button can send */
enum { PK_NONE, PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_FIRE, PK_SOFT1, PK_SOFT2, PK_0, PK_9 = PK_0 + 9,
       PK_STAR, PK_POUND, PK_TOUCH, NPK };

typedef struct {
    int rot;            /* screen turned by rot * 90 degrees clockwise */
    int size;           /* picture height, % of the TV picture (50..100) */
    int width;          /* % of the natural width (100..200); 0 = whole screen */
    int filter;         /* FLT_* (filters.h) */
    int intscale;       /* 1 = pixel-perfect integer scale (sharpest), works with every aspect */
    int aspect;         /* 0 original, 1 = 4:3, 2 = 16:9, 3 = 16:10, 4 = fill screen */
    int superres;       /* 0 off, 1 on (one xBR pass), 2 max (two passes) */
    int smooth;         /* 1 = smooth (bilinear) scaling, 0 = sharp pixels */
    int fps;            /* show frames per second */
    int speed;          /* game clock, % */
    int frameskip;      /* show 1 of (frameskip + 1) frames */
    int rotkeys;        /* turn the d-pad with the screen */
    int touch;          /* touch screen: cursor on the stick, X touches */
    int scr;            /* phone screen size: 0 = what the game asks for, else g_scr_sizes[scr] */
    unsigned char map[NBTN];
} GameCfg;

extern GameCfg g_gc;
#define NSCR 15
extern const short g_scr_sizes[NSCR][2];
void gc_defaults(GameCfg *c);
void gc_default_map(unsigned char *map);
void gc_save(void);                 /* this game */
void gc_save_global(void);          /* defaults for all games */
void gc_reset(void);                /* this game back to the defaults */

/* gamemenu.c: the menu shown over a paused game */
enum { GM_RESUME, GM_EXIT, GM_SAVE, GM_LOAD, GM_RESTART };
struct SDL_Renderer;
int gm_run(struct SDL_Renderer *ren, int have_save);

/* platform.c, for the menu */
const uint32_t *plat_preview(int *w, int *h, int *lw, int *lh);    /* processed picture, logical size */
void plat_settings_changed(void);
const char *plat_game_name(void);
#endif
