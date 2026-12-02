/*
 * Game Java - menu toolkit shared by the game list (browser.c) and the
 * in-game menu (gamemenu.c): 1280x720 canvas, fonts with Arabic shaping,
 * themes, English / Arabic strings, navigation sounds, pad reading.
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#ifndef M7L_UI_H
#define M7L_UI_H
#include <stdint.h>
#include <SDL.h>

#ifdef M7L_PS4
#ifndef GJ_DIR
#define GJ_DIR "/data/gamejava"
#endif
#define PLATFORM_NAME "PlayStation 4"
#else
#ifndef GJ_DIR
#define GJ_DIR "/dev_hdd0/gamejava"
#endif
#define PLATFORM_NAME "PlayStation 3"
#endif

#define CW 1280
#define CH 720
extern uint32_t *g_cv;          /* canvas, ARGB */

/* ---- themes ---- */
typedef struct {
    const char *name_en, *name_ar;
    uint32_t bg0, bg1;          /* background gradient top / bottom */
    uint32_t accent;            /* selection, bars */
    uint32_t accent2;           /* light accent (second word of the title) */
    uint32_t panel, header;     /* boxes, header / footer bars */
    uint32_t line;
    uint32_t t1, t2, t3, t4;    /* text: bright, normal, dim, faint */
    uint32_t sel_text;          /* text on the accent colour */
} UiTheme;
#define UI_NTHEMES 12
extern const UiTheme g_themes[UI_NTHEMES];
#define TH (&g_themes[g_ui.theme])

/* ---- global settings (GJ_DIR/m7l_settings.cfg) ---- */
typedef struct { int lang, theme, sound, gamevol; } UiSettings;
extern UiSettings g_ui;
void ui_settings_load(void);
void ui_settings_save(void);
#define UI_NSOUNDS 13          /* 0 = off, 1..12 sound sets */
const char *ui_sound_name(int i);

/* ---- strings ---- */
enum {
    S_NGAMES, S_NEWPKG, S_NOGAMES, S_PUTGAMES, S_COVERNOTE, S_HINT_LIST, S_HINT_EMPTY, S_VENDOR, S_VERSION, S_FILE,
    S_ABOUT, S_ABOUT_LINE, S_BACK_HINT, S_SETTINGS, S_SET_HINT, S_LANGUAGE, S_THEME, S_SOUNDS, S_GAMEVOL,
    S_LANG_NAME, S_OFF, S_ON, S_MAX, S_FULL,
    S_GAMEMENU, S_SEC_GAME, S_SEC_SCREEN, S_SEC_PICTURE, S_SEC_CONTROLS, S_SEC_PERF, S_SEC_UI,
    S_RESUME, S_SAVE, S_LOAD, S_EXIT, S_ROTATION, S_SIZE, S_WIDTH, S_FILTER, S_SUPERRES, S_SMOOTH,
    S_MAPPING, S_DPAD, S_ARROWS, S_NUMBERS, S_ROTKEYS, S_TOUCH, S_FPS, S_SPEED, S_FRAMESKIP,
    S_ALLGAMES, S_RESET, S_MENU_HINT, S_MAP_HINT, S_TOUCH_HELP, S_SAVED_ALL, S_RESET_DONE,
    S_K_NONE, S_K_UP, S_K_DOWN, S_K_LEFT, S_K_RIGHT, S_K_FIRE, S_K_SOFTL, S_K_SOFTR, S_K_NUM, S_K_STAR, S_K_POUND, S_K_TOUCH,
    S_GAME_SAVED, S_GAME_LOADED, S_SAVE_FAIL, S_LOAD_FAIL, S_NO_SAVE, S_CONTINUE, S_NEWGAME, S_CONT_TITLE, S_CONT_HINT,
    S_SAVED_AT, S_MENU_OPEN_HINT, S_EXITING, S_PREVIEW, S_USB_HINT, S_RESTART, S_PHONESCR, S_AUTO, S_RESTART_NOTE, S_PRESET, S_P_STD, S_P_JUMP, S_P_ACTION, S_P_RACING, S_P_NUM, S_P_CUSTOM,
    S_INTSCALE, S_ASPECT,
    S_COUNT
};
const char *T(int id);
#define UI_AR (g_ui.lang == 1)

/* ---- drawing on the canvas ---- */
void ui_init(void);                     /* canvas, pictures, settings (once) */
uint32_t ui_blend(uint32_t d, uint32_t s, int a);
void ui_fill(int x, int y, int w, int h, uint32_t c, int a);
void ui_rrect(int x, int y, int w, int h, int r, uint32_t c, int a);
int ui_text_w(int f, const char *s);
/* align: 0 left, 1 centre, 2 right; maxw > 0 cuts with "..." */
int ui_text(int f, const char *s, int x, int y, uint32_t col, int align, int maxw);
int ui_font_h(int f);
void ui_blit(const uint32_t *img, int iw, int ih, int x, int y, int w, int h);
void ui_blit_nearest(const uint32_t *img, int iw, int ih, int stride, int x, int y, int w, int h);
uint32_t *ui_decode(const uint8_t *d, int len, int *w, int *h);
uint32_t *ui_load_img(const char *path, int *w, int *h);
void ui_background(void);
void ui_header(const char *right);
void ui_footer(const char *hints);
extern uint32_t *g_logo, *g_credits, *g_icon;
extern int g_logo_w, g_logo_h, g_cred_w, g_cred_h, g_icon_w, g_icon_h;

/* upload the canvas and show it (3% margin for TV overscan) */
void ui_present(SDL_Renderer *ren);
void ui_present_free(void);

/* ---- pad ---- */
enum { BU = 1, BD = 2, BL = 4, BR = 8, BX = 16, BO = 32, BT = 64, BL1 = 128, BR1 = 256, BS = 512,
       BSQ = 1024, BSEL = 2048, BTP = 4096, BL2 = 8192, BR2 = 16384, BL3 = 32768, BR3 = 65536 };
unsigned ui_pad(void);
extern int ui_quit;                     /* PS3 XMB "quit game" / window closed */

/* ---- sounds ---- */
enum { UI_SND_MOVE, UI_SND_OK, UI_SND_BACK, UI_SND_CHANGE };
void ui_sound(int kind);

/* bilinear / nearest resize (src and dst ARGB); swap_rb: write ABGR */
void ui_resample(const uint32_t *src, int sw, int sh, int sstride, uint32_t *dst, int dw, int dh, int dstride, int smooth, int swap_rb);
/* the same in parts (rows y0..y1), for several threads: tables from ui_resample_tab */
void ui_resample_tab(int sw, int dw, int smooth, int *xs, int *xf);
void ui_resample_band(const uint32_t *src, int sw, int sh, int sstride, uint32_t *dst, int dw, int dh, int dstride,
                      int smooth, int swap_rb, const int *xs, const int *xf, int y0, int y1);
#endif
