/*
 * M7L JAVA - platform layer (SDL2): screen, input, timing, main()
 * Builds for the PS2 (M7L_PS2), PS3 (M7L_PS3), PS4 (M7L_PS4) and the
 * desktop (testing).
 * PS3 / PS4: in-game menu (gamemenu.c), picture filters (filters.c),
 * settings per game (gamecfg.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <SDL.h>
#include "vm.h"
#include "rt_jar.h"
#include "filters.h"
#include "gamecfg.h"

#ifdef M7L_PS2
#include <kernel.h>
#include <sifrpc.h>
#include <iopcontrol.h>
#include <sbv_patches.h>
#include <libpad.h>
#include <ps2_filesystem_driver.h>
#include <ps2_joystick_driver.h>
#include <elf-loader.h>
#else
#define M7L_MENU 1          /* game menu, menu fonts and the game list exist */
#include "ui.h"
#endif
#ifdef M7L_PS4
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#endif
#ifndef GJ_DIR
#define GJ_DIR "/dev_hdd0/gamejava"
#endif
#if defined(M7L_PS3) || defined(M7L_PS4)
#ifdef M7L_PS3
#include <io/pad.h>
#include <sysutil/sysutil.h>
#include <sys/process.h>
SYS_PROCESS_PARAM(1001, 0x100000);
const padData *ui_ps3_pad(void);
#endif
const char *browser_run(SDL_Renderer *ren);
void m7l_dbg(const char *msg);
static int g_dbg_frames;
#define PS3DBG(...) do { char _b[200]; snprintf(_b, sizeof(_b), __VA_ARGS__); m7l_dbg(_b); } while (0)
extern int m7l_verbose;
#define PS3VDBG(...) do { if (m7l_verbose) PS3DBG(__VA_ARGS__); } while (0)
static void ps3_native_trace(Method *m)
{
    PS3DBG("native %s.%s%s #%u t=%u", m->owner->name, m->name, m->desc, (unsigned)m->calls, (unsigned)SDL_GetTicks());
}
#else
#define PS3DBG(...) do { } while (0)
#define PS3VDBG(...) do { } while (0)
#endif

void midp_push_event(int type, int code);
int m7l_video_mode = 0;    /* used by the patched SDL PS2 renderer: 0 480i 1 576i 2 480p 3 720p 4 1080i */
extern char g_rms_dir[512];
void vm_set_log(FILE *f);
void snd_pause_game(int on);
extern int snd_game_volume;

static int JW = 240, JH = 320;
static char g_cfg_path[700];
static char g_game_name[128];
static char g_jar_path[512];
static int g_scr_started;

static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static int g_dirty;
static int g_out_w = 640, g_out_h = 448;
static uint32_t *g_frame;
static int g_have_frame;

GameCfg g_gc;
extern int gm_savestates;
int ss_save(int jw, int jh, int64_t now_ms);
int ss_load(const char *game_path, int jw, int jh, int64_t *now_ms);
int ss_exists(const char *game_path, char *when, int n);
extern int m7l_resume_save;
static int g_have_save;
const short g_scr_sizes[NSCR][2] = { { 0, 0 }, { 128, 160 }, { 176, 208 }, { 176, 220 }, { 208, 208 }, { 240, 320 },
    { 240, 400 }, { 240, 432 }, { 320, 240 }, { 320, 480 }, { 352, 416 }, { 360, 640 }, { 480, 800 }, { 640, 360 }, { 640, 640 } };

int plat_screen_w(void) { return JW; }
int plat_screen_h(void) { return JH; }
int plat_touch(void) { return g_gc.touch; }
const char *plat_game_name(void) { return g_game_name; }

/* ------------------------------------------------------------------ */
/* game clock: stops while the menu is open, runs at the chosen speed  */
/* ------------------------------------------------------------------ */
static uint32_t g_clk_real0, g_pause_at;
static int64_t g_clk_v0;
static int g_clk_speed = 100, g_paused;
int64_t vm_time_ms(void)
{
    uint32_t now = g_paused ? g_pause_at : SDL_GetTicks();
    return g_clk_v0 + (int64_t)(uint32_t)(now - g_clk_real0) * g_clk_speed / 100;
}
static void clock_set_speed(int pct)
{
    g_clk_v0 = vm_time_ms();
    g_clk_real0 = g_paused ? g_pause_at : SDL_GetTicks();
    g_clk_speed = pct < 10 ? 10 : pct;
}
static void clock_pause(int on)
{
    if (on && !g_paused) { g_pause_at = SDL_GetTicks(); g_paused = 1; }
    else if (!on && g_paused) {
        g_clk_v0 = vm_time_ms();
        g_clk_real0 = SDL_GetTicks();
        g_paused = 0;
    }
}
uint64_t vm_time_us(void)
{
    /* no overflow: SDL on PS4 counts microseconds since 1970 */
    static uint64_t f;
    if (!f) f = SDL_GetPerformanceFrequency();
    uint64_t c = SDL_GetPerformanceCounter();
    return (c / f) * 1000000ull + (c % f) * 1000000ull / f;
}

/* where the program is (for the PS4 watchdog log) */
volatile const char *m7l_where = "start";
volatile unsigned m7l_progress;
#define WHERE(s) (m7l_where = (s))

/* ------------------------------------------------------------------ */
/* settings of this game                                               */
/* ------------------------------------------------------------------ */
void gc_default_map(unsigned char *m)
{
    static const unsigned char def[NBTN] = {
        PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_FIRE, PK_SOFT2, PK_0 + 5, PK_STAR,
        PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 };
    memcpy(m, def, NBTN);
}
static void gc_builtin(GameCfg *c)
{
    memset(c, 0, sizeof(*c));
    c->size = 94;
    c->width = 135;
    c->aspect = 0;   /* keep the game's own shape by default */
    c->filter = FLT_SCALE2X;
    c->smooth = 1;
    c->speed = 100;
    c->rotkeys = 1;
    gc_default_map(c->map);
}
static int g_gc_detected;      /* the touch check was done for this game */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void gc_check(GameCfg *c)
{
    c->rot &= 3;
    c->size = clampi(c->size, 50, 100);
    if (c->width) c->width = clampi(c->width, 100, 200);
    c->filter = clampi(c->filter, 0, FLT_COUNT - 1);
    c->superres = clampi(c->superres, 0, 2);
    c->speed = clampi(c->speed, 25, 300);
    c->frameskip = clampi(c->frameskip, 0, 3);
    c->scr = clampi(c->scr, 0, NSCR - 1);
    for (int i = 0; i < NBTN; i++) if (c->map[i] >= PK_TOUCH) c->map[i] = PK_NONE;
    c->touch = 0;
}
static int gc_read(const char *path, GameCfg *c)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char line[160];
    int v;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "rot=%d", &v) == 1) c->rot = v;
        else if (sscanf(line, "size=%d", &v) == 1) c->size = v;
        else if (sscanf(line, "width=%d", &v) == 1) c->width = v;
        else if (sscanf(line, "filter=%d", &v) == 1) c->filter = v;
        else if (sscanf(line, "intscale=%d", &v) == 1) c->intscale = v != 0;
        else if (sscanf(line, "aspect=%d", &v) == 1) c->aspect = v;
        else if (sscanf(line, "superres=%d", &v) == 1) c->superres = v;
        else if (sscanf(line, "smooth=%d", &v) == 1) c->smooth = v != 0;
        else if (sscanf(line, "fps=%d", &v) == 1) c->fps = v != 0;
        else if (sscanf(line, "speed=%d", &v) == 1) c->speed = v;
        else if (sscanf(line, "frameskip=%d", &v) == 1) c->frameskip = v;
        else if (sscanf(line, "rotkeys=%d", &v) == 1) c->rotkeys = v != 0;
        else if (sscanf(line, "touch=%d", &v) == 1) c->touch = 0;   /* touch screen: removed */
        else if (sscanf(line, "screen=%d", &v) == 1) c->scr = v;
        else if (sscanf(line, "detected=%d", &v) == 1) g_gc_detected = v;
        else if (!strncmp(line, "map=", 4)) {
            char *p = line + 4;
            for (int i = 0; i < NBTN && *p; i++) {
                c->map[i] = (unsigned char)strtol(p, &p, 10);
                while (*p == ',' || *p == ' ') p++;
            }
        }
    }
    fclose(f);
    gc_check(c);
    return 1;
}
static void gc_write(const char *path, const GameCfg *c, int with_keys)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "rot=%d\nsize=%d\nwidth=%d\nfilter=%d\nintscale=%d\naspect=%d\nsuperres=%d\nsmooth=%d\nfps=%d\nspeed=%d\nframeskip=%d\nrotkeys=%d\ntouch=%d\n",
            c->rot, c->size, c->width, c->filter, c->intscale, c->aspect, c->superres, c->smooth, c->fps, c->speed, c->frameskip, c->rotkeys, c->touch);
    if (with_keys) {
        fprintf(f, "screen=%d\ndetected=%d\n", c->scr, g_gc_detected);
        fprintf(f, "map=");
        for (int i = 0; i < NBTN; i++) fprintf(f, "%s%d", i ? "," : "", c->map[i]);
        fprintf(f, "\n");
    }
    fclose(f);
}
static char g_gc_path[700];
void gc_defaults(GameCfg *c)
{
    gc_builtin(c);
    if (gc_read(GJ_DIR "/m7l_defaults.cfg", c)) return;
    /* settings of the older versions (L3 / R3 / SELECT + X) */
    FILE *f = fopen(g_cfg_path, "rb");
    if (f) {
        char line[64];
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "view=phone", 10)) c->width = 100;
            if (!strncmp(line, "view=full", 9)) c->width = 0;
            if (!strncmp(line, "filter=smooth", 13)) c->filter = FLT_OFF;
            if (!strncmp(line, "filter=sharp", 12)) { c->filter = FLT_OFF; c->smooth = 0; }
        }
        fclose(f);
    }
}
static void gc_load(void)
{
    snprintf(g_gc_path, sizeof(g_gc_path), "%s/m7l_game.cfg", g_rms_dir);
    gc_defaults(&g_gc);   /* (M7L) settings are global: the same for every game */
    char kp[700];
    snprintf(kp, sizeof(kp), "%s/m7l_keys.cfg", g_rms_dir);
    FILE *f = fopen(kp, "rb");
    if (f) {
        char line[64];
        while (fgets(line, sizeof(line), f)) if (!strncmp(line, "x=jump", 6)) g_gc.map[BTN_X] = PK_UP;
        fclose(f);
    }
}
void gc_save(void) { gc_write(GJ_DIR "/m7l_defaults.cfg", &g_gc, 1); }
void gc_save_global(void) { gc_write(GJ_DIR "/m7l_defaults.cfg", &g_gc, 1); }
void gc_reset(void)
{
    int scr = g_gc.scr;         /* a new phone screen size needs a restart: kept */
    gc_defaults(&g_gc);
    gc_default_map(g_gc.map);
    g_gc.scr = scr;
    remove(g_gc_path);
}

/* ------------------------------------------------------------------ */
/* games made for smaller phones draw only in the top-left corner of the
 * 240x320 canvas: find the part that is really used and show only that */
static int g_frames_seen, g_crop_w, g_crop_h, g_win_x, g_win_y, g_win_n;
static void snap(int mx, int my, int *ow, int *oh)
{
    static const int sizes[][2] = { { 128, 128 }, { 128, 160 }, { 132, 176 }, { 176, 208 }, { 176, 220 },
                                    { 208, 208 }, { 240, 260 }, { 240, 266 }, { 240, 320 }, { 240, 400 }, { 320, 240 },
                                    { 320, 480 }, { 360, 640 }, { 480, 320 }, { 640, 360 }, { 640, 400 }, { 480, 640 }, { 640, 480 }, { 0, 0 } };
    int w = JW, h = JH;
    for (int i = 0; sizes[i][0]; i++)
        if (sizes[i][0] <= JW && sizes[i][1] <= JH && sizes[i][0] >= mx + 1 && sizes[i][1] >= my + 1 &&
            sizes[i][0] * sizes[i][1] < w * h) { w = sizes[i][0]; h = sizes[i][1]; }
    *ow = w; *oh = h;
}
static void set_crop(int w, int h)
{
    if (w != g_crop_w || h != g_crop_h) vm_log("screen area %dx%d\n", w, h);
    g_crop_w = w; g_crop_h = h;
    g_dirty = 1;
}
static void update_crop(void)
{
    /* a turned screen or a chosen phone size: the game uses the whole canvas */
    if ((g_gc.rot & 3) || (g_gc.scr && g_gc.scr != NSCR - 1)) {
        if (g_crop_w) { g_crop_w = g_crop_h = 0; g_dirty = 1; }
        return;
    }
    if (++g_frames_seen % 3) return;
    /* right-most / bottom-most pixel that is not (nearly) black */
    int mx = 0, my = 0;
    for (int y = 0; y < JH; y += 2) {
        const uint32_t *row = g_frame + y * JW;
        for (int x = JW - 1; x > mx; x--) if (row[x] & 0xF0F0F0) { mx = x; break; }
        if (y > my) for (int x = 0; x < JW; x += 2) if (row[x] & 0xF0F0F0) { my = y; break; }
    }
    if (mx < 8 && my < 8) return;           /* blank frame: says nothing */
    int w, h;
    snap(mx, my, &w, &h);
    if (!g_crop_w) { set_crop(w, h); return; }
    /* content outside the shown area: grow at once */
    if (w > g_crop_w || h > g_crop_h) {
        set_crop(w > g_crop_w ? w : g_crop_w, h > g_crop_h ? h : g_crop_h);
        g_win_x = g_win_y = g_win_n = 0;
        return;
    }
    /* smaller for a while (about 4 s): shrink, so a white start-up screen or a
       full-screen logo does not keep a small game tiny for ever */
    if (mx > g_win_x) g_win_x = mx;
    if (my > g_win_y) g_win_y = my;
    if (++g_win_n >= 25) {
        snap(g_win_x, g_win_y, &w, &h);
        if (w < g_crop_w || h < g_crop_h) set_crop(w, h);
        g_win_x = g_win_y = g_win_n = 0;
    }
}

/* ------------------------------------------------------------------ */
/* picture: crop -> rotate -> touch cursor -> filter -> super resolution */
/* ------------------------------------------------------------------ */
static uint32_t *g_rot, *g_fa, *g_fb;
static size_t g_rot_cap, g_fa_cap, g_fb_cap;
static uint32_t *need(uint32_t **p, size_t *cap, size_t n)
{
    if (n > *cap) {
        free(*p);
        *p = malloc(n * 4);
        *cap = *p ? n : 0;
    }
    return *p;
}

/* touch cursor, in game screen coordinates */
static float g_cur_x = -1, g_cur_y = -1;
static int g_touch_down;

static void game_to_rot(int x, int y, int cw, int ch, int *rx, int *ry)
{
    switch (g_gc.rot & 3) {
    case 1: *rx = ch - 1 - y; *ry = x; break;
    case 2: *rx = cw - 1 - x; *ry = ch - 1 - y; break;
    case 3: *rx = y; *ry = cw - 1 - x; break;
    default: *rx = x; *ry = y; break;
    }
}
static void draw_cursor(uint32_t *px, int w, int h, int cx, int cy)
{
    int m = w > h ? w : h;
    float r1 = m / 36.0f, r2;
    if (r1 < 5.0f) r1 = 5.0f;
    r2 = r1 + (r1 > 8 ? 2.5f : 1.6f);
    uint32_t fillc = g_touch_down ? 0xFFFF8C1A : 0xFFFFFFFF;
    int R = (int)r2 + 1;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            int x = cx + i, y = cy + j;
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            float d = (float)(i * i + j * j);
            float th = r1 > 8 ? 2.6f : 1.6f;
            if (d <= th * th || (d >= (r1 - th) * (r1 - th) && d <= r1 * r1)) px[y * w + x] = fillc;
            else if (d > r1 * r1 && d <= r2 * r2) px[y * w + x] = 0xFF000000u;
        }
}

static void run_filter(int id, const uint32_t *src, int w, int h, uint32_t *dst);
static int g_pic_w, g_pic_h, g_log_w, g_log_h;
static const uint32_t *g_pic;
static const uint32_t *pipeline(void)
{
    int cw = g_crop_w ? g_crop_w : JW, ch = g_crop_h ? g_crop_h : JH;
    int r = g_gc.rot & 3;
    int rw = (r & 1) ? ch : cw, rh = (r & 1) ? cw : ch;
    if (!need(&g_rot, &g_rot_cap, (size_t)cw * ch)) return NULL;
    flt_rotate(g_frame, cw, ch, JW, r, g_rot);
    if (g_gc.touch && g_cur_x >= 0) {
        int x, y;
        game_to_rot((int)g_cur_x, (int)g_cur_y, cw, ch, &x, &y);
        draw_cursor(g_rot, rw, rh, x, y);
    }
    g_log_w = rw;
    g_log_h = rh;
    const uint32_t *cur = g_rot;
    int W = rw, H = rh;
    if (g_gc.filter != FLT_OFF) {
        int f = flt_factor(g_gc.filter);
        if (!need(&g_fa, &g_fa_cap, (size_t)W * H * f * f)) return NULL;
        run_filter(g_gc.filter, cur, W, H, g_fa);
        cur = g_fa;
        W *= f;
        H *= f;
    }
    /* super resolution: xBR doubling while the picture stays below ~1440 pixels */
    for (int pass = 0; pass < g_gc.superres; pass++) {
        if ((W > H ? W : H) * 2 > 1440) break;
        uint32_t **dst = cur == g_fa ? &g_fb : &g_fa;
        size_t *cap = cur == g_fa ? &g_fb_cap : &g_fa_cap;
        if (!need(dst, cap, (size_t)W * H * 4)) break;
        run_filter(FLT_XBR, cur, W, H, *dst);
        cur = *dst;
        W *= 2;
        H *= 2;
    }
    g_pic = cur;
    g_pic_w = W;
    g_pic_h = H;
    return cur;
}

const uint32_t *plat_preview(int *w, int *h, int *lw, int *lh)
{
    if (!g_frame || !g_have_frame) return NULL;
    const uint32_t *p = pipeline();
    *w = g_pic_w; *h = g_pic_h; *lw = g_log_w; *lh = g_log_h;
    g_dirty = 1;
    return p;
}

/* where the picture goes on the TV */
static void dest_rect(int lw, int lh, SDL_Rect *d)
{
    /* 1) target shape from the chosen aspect ratio */
    int tw, th;
    if (g_gc.aspect == 4) {                  /* fill: stretch to the whole screen */
        tw = g_out_w;
        th = g_out_h;
    } else {
        int h = g_out_h * g_gc.size / 100;   /* picture height, % of the TV */
        double ar;
        if (g_gc.aspect == 1) ar = 4.0 / 3.0;
        else if (g_gc.aspect == 2) ar = 16.0 / 9.0;
        else if (g_gc.aspect == 3) ar = 16.0 / 10.0;
        else ar = (double)lw / lh;           /* 0 = the game's own shape */
        int w = (int)((double)h * ar + 0.5);
#ifdef M7L_PS2
        /* 640x448 is shown at 4:3: pixels are not square */
        if (g_gc.aspect == 0) w = (int)((int64_t)w * g_out_w * 3 / (g_out_h * 4));
#endif
        if (g_gc.aspect == 0) w = w * g_gc.width / 100;
        if (w > g_out_w) w = g_out_w;
        tw = w;
        th = h;
    }
    /* 2) sharp integer zoom: snap each axis to a whole multiple of the game
          pixels (works with every aspect ratio above) */
    if (g_gc.intscale && lw > 0 && lh > 0) {
        int kx = tw / lw; if (kx < 1) kx = 1;
        int ky = th / lh; if (ky < 1) ky = 1;
        tw = kx * lw;
        th = ky * lh;
        if (tw > g_out_w) tw = g_out_w;
        if (th > g_out_h) th = g_out_h;
    }
    d->w = tw;
    d->h = th;
    d->x = (g_out_w - tw) / 2;
    d->y = (g_out_h - th) / 2;
}

/* ---- upload + draw ---- */
static SDL_Texture *g_gtex;
static int g_gtw, g_gth;
static uint32_t *g_up;
static size_t g_up_cap;
static void drop_tex(void)
{
    if (g_gtex) SDL_DestroyTexture(g_gtex);
    g_gtex = NULL;
    g_gtw = g_gth = 0;
}

/* the heavy picture work (filters, the final resize on PS4) is shared
   between threads: PS4 4, PS3 2 (the PPU runs two threads) */
#if defined(M7L_PS4)
#define NPAR 4
#elif defined(M7L_PS3)
#define NPAR 2
#else
#define NPAR 1
#endif
typedef void (*ParFn)(int y0, int y1);
static ParFn g_pfn;
static int g_pn, g_par_ok;
static SDL_sem *g_go[NPAR], *g_done;
static int par_worker(void *u)
{
    int k = (int)(intptr_t)u;
    for (;;) {
        SDL_SemWait(g_go[k]);
        g_pfn(g_pn * k / NPAR, g_pn * (k + 1) / NPAR);
        SDL_SemPost(g_done);
    }
    return 0;
}
static void par_init(void)
{
    if (NPAR < 2 || getenv("M7L_ONE_THREAD")) return;
    g_done = SDL_CreateSemaphore(0);
    if (!g_done) return;
    for (int k = 1; k < NPAR; k++) {
        g_go[k] = SDL_CreateSemaphore(0);
        if (!g_go[k] || !SDL_CreateThread(par_worker, "picture", (void *)(intptr_t)k)) return;
    }
    g_par_ok = 1;
    PS3DBG("picture: %d threads", NPAR);
}
static void par_run(ParFn fn, int n)
{
    if (!g_par_ok || n < NPAR * 8) { fn(0, n); return; }
    g_pfn = fn;
    g_pn = n;
    for (int k = 1; k < NPAR; k++) SDL_SemPost(g_go[k]);
    fn(0, n / NPAR);
    for (int k = 1; k < NPAR; k++) SDL_SemWait(g_done);
}

static int g_fid;
static uint32_t *g_fdst;
static void filt_band(int y0, int y1) { flt_rows(g_fid, g_fdst, y0, y1); }
static void run_filter(int id, const uint32_t *src, int w, int h, uint32_t *dst)
{
    if (id == FLT_SCALE4X) {
        uint32_t *mid = dst + (size_t)w * h * 12;
        run_filter(FLT_SCALE2X, src, w, h, mid);
        run_filter(FLT_SCALE2X, mid, w * 2, h * 2, dst);
        return;
    }
    if (!flt_prepare(id, src, w, h, w)) return;
    g_fid = id;
    g_fdst = dst;
    par_run(filt_band, h);
}

#ifdef M7L_PS4
/* SDL 2.0.9's software renderer only scales with nearest pixels: the
   smooth resize to the final size is done here */
static struct { const uint32_t *src; int sw, sh; uint32_t *dst; int dw, dh, smooth; int *xs, *xf; } g_job;
static void rs_band(int y0, int y1)
{
    ui_resample_band(g_job.src, g_job.sw, g_job.sh, g_job.sw, g_job.dst, g_job.dw, g_job.dh, g_job.dw, g_job.smooth, 1,
                     g_job.xs, g_job.xf, y0, y1);
}
static void resize_par(const uint32_t *src, int sw, int sh, uint32_t *dst, int dw, int dh, int smooth)
{
    static int *xs, *xf, cap;
    if (dw > cap) { free(xs); free(xf); cap = dw; xs = malloc(cap * sizeof(int)); xf = malloc(cap * sizeof(int)); }
    if (!xs || !xf) return;
    ui_resample_tab(sw, dw, smooth, xs, xf);
    g_job.src = src; g_job.sw = sw; g_job.sh = sh; g_job.dst = dst;
    g_job.dw = dw; g_job.dh = dh; g_job.smooth = smooth; g_job.xs = xs; g_job.xf = xf;
    par_run(rs_band, dh);
}
#endif

static int g_pic_ok;        /* the texture holds the current picture */
static void show_picture(void)
{
    SDL_Rect d;
    if (!g_pic_ok) {
        if (!pipeline()) return;
    }
    dest_rect(g_log_w, g_log_h, &d);
    if (d.w <= 0 || d.h <= 0) return;
#ifdef M7L_PS4
    static int last_dw, last_dh;
    if (!g_pic_ok || last_dw != d.w || last_dh != d.h) {
        if (!g_gtex || g_gtw != d.w || g_gth != d.h) {
            drop_tex();
            g_gtex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_BGR888, SDL_TEXTUREACCESS_STREAMING, d.w, d.h);
            if (!g_gtex) return;
            g_gtw = d.w;
            g_gth = d.h;
        }
        if (!need(&g_up, &g_up_cap, (size_t)d.w * d.h)) return;
        resize_par(g_pic, g_pic_w, g_pic_h, g_up, d.w, d.h, g_gc.intscale ? 0 : g_gc.smooth);
        SDL_UpdateTexture(g_gtex, NULL, g_up, d.w * 4);
        last_dw = d.w;
        last_dh = d.h;
    }
    SDL_RenderCopy(g_ren, g_gtex, NULL, &d);
#elif defined(M7L_PS3)
    /* the RSX blit wants rows of a multiple of 64 bytes, the picture at (0,0) */
    int tw = (g_pic_w + 15) & ~15;
    if (!g_pic_ok) {
        if (!g_gtex || g_gtw != tw || g_gth != g_pic_h) {
            drop_tex();
            g_gtex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, tw, g_pic_h);
            if (!g_gtex) return;
            g_gtw = tw;
            g_gth = g_pic_h;
        }
        if (!need(&g_up, &g_up_cap, (size_t)tw * g_pic_h)) return;
        for (int y = 0; y < g_pic_h; y++) memcpy(g_up + (size_t)y * tw, g_pic + (size_t)y * g_pic_w, (size_t)g_pic_w * 4);
        SDL_UpdateTexture(g_gtex, NULL, g_up, tw * 4);
    }
    SDL_SetTextureScaleMode(g_gtex, (g_gc.smooth && !g_gc.intscale) ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    SDL_Rect s = { 0, 0, g_pic_w, g_pic_h };
    SDL_RenderCopy(g_ren, g_gtex, &s, &d);
#elif defined(M7L_PS2)
    /* the GS wraps textures (repeat) and filters across the edge: upload with
       a 1-pixel border copied from the picture's own edge, draw the inside */
    int sw = g_pic_w + 2, sh = g_pic_h + 2;
    if (!g_pic_ok) {
        if (!g_gtex || g_gtw != sw || g_gth != sh) {
            drop_tex();
            g_gtex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, sw, sh);
            if (!g_gtex) return;
            g_gtw = sw;
            g_gth = sh;
        }
        if (!need(&g_up, &g_up_cap, (size_t)sw * sh)) return;
        for (int y = 0; y < g_pic_h; y++) {
            uint32_t *o = g_up + (size_t)(y + 1) * sw;
            const uint32_t *r = g_pic + (size_t)y * g_pic_w;
            for (int x = 0; x < g_pic_w; x++) {
                uint32_t c = r[x];
                o[x + 1] = 0xFF000000u | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
            }
            o[0] = o[1];
            o[sw - 1] = o[sw - 2];
        }
        memcpy(g_up, g_up + sw, sw * 4);
        memcpy(g_up + (size_t)(sh - 1) * sw, g_up + (size_t)(sh - 2) * sw, sw * 4);
        SDL_UpdateTexture(g_gtex, NULL, g_up, sw * 4);
    }
    SDL_Rect s = { 1, 1, g_pic_w, g_pic_h };
    SDL_RenderCopy(g_ren, g_gtex, &s, &d);
#else
    if (!g_pic_ok) {
        if (!g_gtex || g_gtw != g_pic_w || g_gth != g_pic_h) {
            drop_tex();
            g_gtex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, g_pic_w, g_pic_h);
            if (!g_gtex) return;
            g_gtw = g_pic_w;
            g_gth = g_pic_h;
        }
        SDL_UpdateTexture(g_gtex, NULL, g_pic, g_pic_w * 4);
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(g_gtex, (g_gc.smooth && !g_gc.intscale) ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#endif
    SDL_RenderCopy(g_ren, g_gtex, NULL, &d);
#endif
    g_pic_ok = 1;
}

/* ---- text boxes over the game: frames per second, short messages ---- */
static char g_toast[96];
static uint32_t g_toast_until;
#ifdef M7L_MENU
typedef struct { char text[100]; SDL_Texture *tex; int tw, th, dw, dh; } Ovl;
static Ovl g_ov_fps, g_ov_toast;
static void ovl_draw(Ovl *o, const char *msg, int font, int pos)
{
    if (!g_cv) return;
    if (!o->tex || strcmp(o->text, msg)) {
        snprintf(o->text, sizeof(o->text), "%s", msg);
        if (o->tex) SDL_DestroyTexture(o->tex);
        o->tex = NULL;
        int tw = ui_text_w(font, msg) + 30, th = ui_font_h(font) + 14;
        if (tw > CW) tw = CW;
        ui_fill(0, 0, tw, th, 0x0C1018, 255);
        ui_fill(0, 0, tw, 2, TH->accent, 255);
        ui_text(font, msg, 15, 7, 0xFFFFFF, 0, CW - 30);
        int dw = tw * g_out_h / 720, dh = th * g_out_h / 720;
        if (dw < 1 || dh < 1) return;
#ifdef M7L_PS4
        uint32_t *buf = malloc((size_t)dw * dh * 4);
        if (!buf) return;
        ui_resample(g_cv, tw, th, CW, buf, dw, dh, dw, 1, 1);
        o->tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_BGR888, SDL_TEXTUREACCESS_STREAMING, dw, dh);
        if (o->tex) SDL_UpdateTexture(o->tex, NULL, buf, dw * 4);
        free(buf);
#else
        int pw = (tw + 15) & ~15;
        uint32_t *buf = calloc((size_t)pw * th, 4);
        if (!buf) return;
        for (int y = 0; y < th; y++) memcpy(buf + (size_t)y * pw, g_cv + (size_t)y * CW, (size_t)tw * 4);
        o->tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, pw, th);
        if (o->tex) {
            SDL_UpdateTexture(o->tex, NULL, buf, pw * 4);
#if SDL_VERSION_ATLEAST(2, 0, 12)
            SDL_SetTextureScaleMode(o->tex, SDL_ScaleModeLinear);
#endif
        }
        free(buf);
#endif
        o->tw = tw; o->th = th; o->dw = dw; o->dh = dh;
    }
    if (!o->tex) return;
    SDL_Rect d = { g_out_w * 3 / 100, g_out_h * 3 / 100, o->dw, o->dh };
    if (pos == 1) { d.x = (g_out_w - o->dw) / 2; d.y = g_out_h - g_out_h * 7 / 100 - o->dh; }
#ifdef M7L_PS4
    SDL_RenderCopy(g_ren, o->tex, NULL, &d);
#else
    SDL_Rect s = { 0, 0, o->tw, o->th };
    SDL_RenderCopy(g_ren, o->tex, &s, &d);
#endif
}
#endif

static int g_fps_shown, g_fps_count;
static uint32_t g_fps_t0;
static void render(void)
{
    WHERE("render");
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    if (g_have_frame) {
        if (g_dirty) g_pic_ok = 0;
        g_dirty = 0;
        show_picture();
    }
#ifdef M7L_MENU
    if (g_gc.fps) {
        char b[32];
        snprintf(b, sizeof(b), "FPS %d", g_fps_shown);
        ovl_draw(&g_ov_fps, b, 1, 0);
    }
    if (g_toast_until) ovl_draw(&g_ov_toast, g_toast, 1, 1);
#endif
    WHERE("render: present");
    SDL_RenderPresent(g_ren);
    WHERE("render: done");
}

static void toast(const char *msg)
{
    snprintf(g_toast, sizeof(g_toast), "%s", msg);
    g_toast_until = SDL_GetTicks() + 2500;
}

static uint32_t g_last_present;
static unsigned g_present_n;
extern uint64_t vm_busy_us;
void plat_present(const int32_t *px, int w, int h)
{
    if (w != JW || h != JH) return;
#if defined(M7L_PS3) || defined(M7L_PS4)
    g_dbg_frames++;
    if (g_dbg_frames <= 3 || g_dbg_frames % 120 == 0) PS3VDBG("game frame %d", g_dbg_frames);
#endif
    uint64_t t0 = vm_time_us();
    memcpy(g_frame, px, (size_t)JW * JH * 4);
    g_have_frame = 1;
    g_dirty = 1;
    update_crop();
    /* frames per second of the game */
    uint32_t now = SDL_GetTicks();
    g_fps_count++;
    if (now - g_fps_t0 >= 1000) {
        g_fps_shown = (int)(g_fps_count * 1000u / (now - g_fps_t0));
        g_fps_count = 0;
        g_fps_t0 = now;
    }
    if (g_gc.frameskip && (g_present_n++ % (unsigned)(g_gc.frameskip + 1))) {
        vm_busy_us -= vm_time_us() - t0;
        return;
    }
    render();
    g_last_present = SDL_GetTicks();
    vm_busy_us -= vm_time_us() - t0;    /* stats: count VM work only */
}

/* ------------------------------------------------------------------ */
/* input                                                               */
/* ------------------------------------------------------------------ */
static const int PKCODE[NPK] = { 0, -1, -2, -3, -4, -5, -6, -7, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 42, 35, 0 };
static int g_down[NPK];
static uint32_t g_down_t[NPK], g_rep_t[NPK];

static void key_set(int k, int down)
{
    if (k <= PK_NONE || k >= PK_TOUCH) return;
    if (down && !g_down[k]) {
        g_down[k] = 1;
        g_down_t[k] = g_rep_t[k] = SDL_GetTicks();
        midp_push_event(1, PKCODE[k]);
    } else if (!down && g_down[k]) {
        g_down[k] = 0;
        midp_push_event(2, PKCODE[k]);
    }
}

static void key_repeat(void)
{
    uint32_t now = SDL_GetTicks();
    for (int k = 1; k < PK_TOUCH; k++)
        if (g_down[k] && now - g_down_t[k] > 400 && now - g_rep_t[k] > 110) {
            g_rep_t[k] = now;
            midp_push_event(3, PKCODE[k]);
        }
}

static void release_all(void)
{
    for (int k = 1; k < PK_TOUCH; k++) key_set(k, 0);
    if (g_touch_down) {
        g_touch_down = 0;
        midp_push_event(7, ((int)g_cur_x << 12) | (int)g_cur_y);
    }
}

#ifdef M7L_PS2
static char g_padbuf[256] __attribute__((aligned(64)));
static int g_pad_ok;
static void pad_open(void)
{
    padInit(0);
    g_pad_ok = padPortOpen(0, 0, g_padbuf) > 0;
}
static uint16_t pad_read(void)
{
    struct padButtonStatus b;
    if (!g_pad_ok) return 0;
    int st = padGetState(0, 0);
    if (st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1) return 0;
    if (padRead(0, 0, &b) == 0) return 0;
    return 0xFFFF ^ b.btns;
}
#endif

#ifdef M7L_PS3
static void ps3_sys_cb(u64 status, u64 param, void *ud)
{
    (void)param; (void)ud;
    if (status == SYSUTIL_EXIT_GAME) vm_exit_requested = 2;   /* PS button -> Quit game: back to the XMB */
}
static void pad_open(void)
{
    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT3, ps3_sys_cb, NULL);
}
#endif

#ifdef M7L_PS4
/* the DualShock 4, read directly (SDL's joystick part is not used) */
static int32_t g_pad_h = -1;
static void pad_open(void)
{
    int32_t uid = -1;
    sceUserServiceInitialize(NULL);
    sceUserServiceGetInitialUser(&uid);
    scePadInit();
    g_pad_h = scePadOpen(uid, 0, 0, NULL);
    PS3DBG("pad: user %d handle 0x%x", (int)uid, (unsigned)g_pad_h);
}
static OrbisPadData g_pd4;
static int ps4_read(void)
{
    static int ok;
    OrbisPadData d;
    if (g_pad_h < 0) return 0;
    if (scePadReadState(g_pad_h, &d) != 0) return ok;
    if (!d.connected) { memset(&g_pd4, 0, sizeof(g_pd4)); g_pd4.leftStick.x = g_pd4.leftStick.y = 128;
                        g_pd4.rightStick.x = g_pd4.rightStick.y = 128; return ok = 0; }
    g_pd4 = d;
    return ok = 1;
}
/* ORBIS_PAD_BUTTON_* bits; the left stick works as the d-pad too (menus) */
unsigned m7l_ps4_buttons(void)
{
    if (!ps4_read()) return 0;
    unsigned b = g_pd4.buttons;
    if (g_pd4.leftStick.y < 48) b |= ORBIS_PAD_BUTTON_UP;
    if (g_pd4.leftStick.y > 208) b |= ORBIS_PAD_BUTTON_DOWN;
    if (g_pd4.leftStick.x < 48) b |= ORBIS_PAD_BUTTON_LEFT;
    if (g_pd4.leftStick.x > 208) b |= ORBIS_PAD_BUTTON_RIGHT;
    return b;
}
#endif

typedef struct {
    unsigned char b[NBTN];
    unsigned char menu;         /* PS4 touch pad / desktop Tab */
    int lx, ly, rx, ry;         /* sticks, -128..127 */
} PadState;

/* touch: the stick moves the cursor, X (or a button set to "Touch") touches */
static uint32_t g_cur_t;
static void touch_update(const PadState *p, int tap)
{
    if (!g_gc.touch) {
        if (g_touch_down) release_all();
        return;
    }
    int cw = g_crop_w ? g_crop_w : JW, ch = g_crop_h ? g_crop_h : JH;
    if (g_cur_x < 0) { g_cur_x = cw / 2.0f; g_cur_y = ch / 2.0f; g_dirty = 1; }
    if (g_cur_x > cw - 1) g_cur_x = cw - 1;     /* the shown area may have shrunk */
    if (g_cur_y > ch - 1) g_cur_y = ch - 1;
    uint32_t now = SDL_GetTicks();
    float dt = (now - g_cur_t) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    g_cur_t = now;
    float sx = 0, sy = 0;
    int v[4] = { p->lx, p->ly, p->rx, p->ry };
    for (int i = 0; i < 4; i++) {
        int a = v[i] < 0 ? -v[i] : v[i];
        float f = a < 28 ? 0 : (a - 28) / 100.0f;
        if (f > 1) f = 1;
        f = f * f * (v[i] < 0 ? -1 : 1);
        if (i & 1) sy += f; else sx += f;
    }
    /* the screen may be turned: stick direction on the TV -> game direction */
    float gx = sx, gy = sy;
    switch (g_gc.rot & 3) {
    case 1: gx = sy; gy = -sx; break;
    case 2: gx = -sx; gy = -sy; break;
    case 3: gx = -sy; gy = sx; break;
    }
    if (gx || gy) {
        float speed = (cw > ch ? cw : ch) * 0.9f;
        g_cur_x += gx * speed * dt;
        g_cur_y += gy * speed * dt;
        if (g_cur_x < 0) g_cur_x = 0;
        if (g_cur_y < 0) g_cur_y = 0;
        if (g_cur_x > cw - 1) g_cur_x = cw - 1;
        if (g_cur_y > ch - 1) g_cur_y = ch - 1;
        g_dirty = 1;
        if (g_touch_down) midp_push_event(8, ((int)g_cur_x << 12) | (int)g_cur_y);
    }
    int code = ((int)g_cur_x << 12) | (int)g_cur_y;
    if (tap && !g_touch_down) { g_touch_down = 1; midp_push_event(6, code); g_dirty = 1; }
    else if (!tap && g_touch_down) { g_touch_down = 0; midp_push_event(7, code); g_dirty = 1; }
}

static int g_request_exit;
static uint32_t g_exit_deadline;
#ifdef M7L_PS2
static uint32_t g_exit_hold;
#endif
static void request_exit(void)
{
    if (g_request_exit) return;
    g_request_exit = 1;
    midp_push_event(5, 0);          /* destroyApp + exit */
    g_exit_deadline = SDL_GetTicks() + 2500;
}

#ifdef M7L_MENU
static void open_menu(void);
#endif

/* the same controller layout on PS2, PS3 and PS4 (PS4: OPTIONS = START;
   PS3: SELECT + START and PS4: touch pad = game menu) */
static void pad_apply(const PadState *p)
{
    static PadState prev;
    static int eat, sel_used, pound_up;
    unsigned char b[NBTN];
    memcpy(b, p->b, NBTN);
#ifdef M7L_MENU
    int menu = p->menu && !prev.menu;
#ifdef M7L_PS3
    if (b[BTN_START] && b[BTN_SELECT] && !(prev.b[BTN_START] && prev.b[BTN_SELECT])) menu = 1;
#endif
    if (menu && !eat) {
        prev = *p;
        sel_used = 1;
        open_menu();
        eat = 1;
        return;
    }
#endif
    /* after the menu: nothing until every button is let go */
    if (eat) {
        int any = p->menu;
        for (int i = 0; i < NBTN; i++) any |= b[i];
        prev = *p;
        if (any) return;
        eat = 0;
        sel_used = 0;
    }
    if (pound_up) { key_set(pound_up, 0); pound_up = 0; }
    /* turn the d-pad with the screen */
    if (g_gc.rotkeys && (g_gc.rot & 3)) {
        unsigned char u = b[BTN_UP], dn = b[BTN_DOWN], l = b[BTN_LEFT], r = b[BTN_RIGHT];
        switch (g_gc.rot & 3) {
        case 1: b[BTN_UP] = r; b[BTN_RIGHT] = dn; b[BTN_DOWN] = l; b[BTN_LEFT] = u; break;
        case 2: b[BTN_UP] = dn; b[BTN_DOWN] = u; b[BTN_LEFT] = r; b[BTN_RIGHT] = l; break;
        case 3: b[BTN_UP] = l; b[BTN_LEFT] = dn; b[BTN_DOWN] = r; b[BTN_RIGHT] = u; break;
        }
    }
    int want[NPK];
    memset(want, 0, sizeof(want));
    int tap = 0;
    for (int i = 0; i < NBTN; i++) {
        if (!b[i]) continue;
        if (i == BTN_SELECT) continue;          /* below */
        if (i == BTN_START && p->b[BTN_SELECT]) continue;   /* SELECT + START is the menu */
        if (i == BTN_X && g_gc.touch) { tap = 1; continue; }
        if (g_gc.map[i] == PK_TOUCH) tap = 1;
        else want[g_gc.map[i]] = 1;
    }
    /* SELECT: sent when it is let go, unless it was used for SELECT + START */
    if (p->b[BTN_SELECT] && p->b[BTN_START]) sel_used = 1;
    if (!p->b[BTN_SELECT] && prev.b[BTN_SELECT]) {
        int k = g_gc.map[BTN_SELECT];
        if (!sel_used && k > PK_NONE && k < PK_TOUCH) { key_set(k, 1); pound_up = k; }
        sel_used = 0;
    }
    for (int k = 1; k < PK_TOUCH; k++) if (k != pound_up) key_set(k, want[k]);
    touch_update(p, tap);
    /* touch games: the d-pad works as a finger that presses at the cursor and
       drags in the pressed direction (the on-screen joystick of such games) */
    if (g_gc.touch && !tap) {
        static int vdown, ax, ay;
        int dx = (p->b[BTN_RIGHT] ? 1 : 0) - (p->b[BTN_LEFT] ? 1 : 0), dy = (p->b[BTN_DOWN] ? 1 : 0) - (p->b[BTN_UP] ? 1 : 0);
        /* d-pad on the TV -> game direction when the screen is turned */
        int gx = dx, gy = dy;
        switch (g_gc.rot & 3) { case 1: gx = dy; gy = -dx; break; case 2: gx = -dx; gy = -dy; break; case 3: gx = -dy; gy = dx; break; }
        int cw = g_crop_w ? g_crop_w : JW, ch = g_crop_h ? g_crop_h : JH;
        if ((gx || gy) && !vdown) {
            vdown = 1;
            ax = (int)g_cur_x; ay = (int)g_cur_y;
            midp_push_event(6, (ax << 12) | ay);
        }
        if (vdown) {
            static int lx_, ly_;
            if (gx || gy) {
                int r = (cw > ch ? cw : ch) / 8;
                int x = ax + gx * r, y = ay + gy * r;
                if (x < 0) x = 0; if (y < 0) y = 0; if (x > cw - 1) x = cw - 1; if (y > ch - 1) y = ch - 1;
                if (x != lx_ || y != ly_) { midp_push_event(8, (x << 12) | y); lx_ = x; ly_ = y; }
            } else {
                midp_push_event(7, (lx_ << 12) | ly_);
                vdown = 0;
                lx_ = ly_ = -1;
            }
        }
    }
#ifdef M7L_PS2
    /* PS2 (no game menu): START + SELECT held 1.5 s goes back */
    if (p->b[BTN_START] && p->b[BTN_SELECT]) {
        if (!g_exit_hold) g_exit_hold = SDL_GetTicks();
        else if (SDL_GetTicks() - g_exit_hold > 1500) request_exit();
    } else g_exit_hold = 0;
#endif
    prev = *p;
}

/* scripted input for desktop tests: M7L_KEYS="ms:code[:hold],..." */
typedef struct { uint32_t at; int code, hold, done; } ScriptKey;
static ScriptKey g_skeys[256];
static int g_nskeys;
typedef struct { uint32_t at; char path[256]; int done; } ScriptShot;
static ScriptShot g_shots[64];
static int g_nshots;
static uint32_t g_end_at;

static void script_init(void)
{
    const char *k = getenv("M7L_KEYS");
    while (k && *k && g_nskeys < 256) {
        ScriptKey *s = &g_skeys[g_nskeys];
        s->hold = 120;
        if (sscanf(k, "%u:%d:%d", &s->at, &s->code, &s->hold) >= 2) g_nskeys++;
        k = strchr(k, ',');
        if (k) k++;
    }
    const char *sh = getenv("M7L_SHOTS");
    while (sh && *sh && g_nshots < 64) {
        ScriptShot *s = &g_shots[g_nshots];
        const char *c = strchr(sh, ':');
        if (!c) break;
        s->at = atoi(sh);
        const char *e = strchr(c, ',');
        int l = e ? (int)(e - c - 1) : (int)strlen(c + 1);
        snprintf(s->path, sizeof(s->path), "%.*s", l, c + 1);
        g_nshots++;
        sh = e ? e + 1 : NULL;
    }
    const char *en = getenv("M7L_END");
    if (en) g_end_at = atoi(en);
}

static void script_poll(void)
{
    uint32_t now = SDL_GetTicks();
    for (int i = 0; i < g_nskeys; i++) {
        ScriptKey *s = &g_skeys[i];
        if (s->done == 0 && now >= s->at) { midp_push_event(1, s->code); s->done = 1; }
        if (s->done == 1 && now >= s->at + s->hold) { midp_push_event(2, s->code); s->done = 2; }
    }
    for (int i = 0; i < g_nshots; i++) {
        ScriptShot *s = &g_shots[i];
        if (!s->done && now >= s->at) {
            s->done = 1;
            if (getenv("M7L_WINSHOT")) {
                render();
                SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, g_out_w, g_out_h, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch);
                SDL_SaveBMP(sf, s->path);
                SDL_FreeSurface(sf);
            } else {
                SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(g_frame, JW, JH, 32, JW * 4, SDL_PIXELFORMAT_ARGB8888);
                SDL_SaveBMP(sf, s->path);
                SDL_FreeSurface(sf);
            }
        }
    }
    if (g_end_at && now >= g_end_at) vm_exit_requested = 1;
    {
        /* test: M7L_TAP="ms:x:y" one touch at game coordinates */
        static int done;
        unsigned at, x, y;
        const char *tp = getenv("M7L_TAP");
        if (tp && !done && sscanf(tp, "%u:%u:%u", &at, &x, &y) == 3 && now >= at) {
            done = 1;
            g_cur_x = (float)x; g_cur_y = (float)y;
            midp_push_event(6, (int)((x << 12) | y));
            midp_push_event(7, (int)((x << 12) | y));
        }
    }
}

#ifdef M7L_MENU
/* the game menu: the game stops (clock, sound) until it is closed */
static void apply_runtime_settings(void)
{
    clock_set_speed(g_gc.speed);
    snd_game_volume = g_ui.gamevol;
    g_dirty = 1;
#ifdef M7L_PS4
    drop_tex();
#endif
    if (g_ov_toast.tex) { SDL_DestroyTexture(g_ov_toast.tex); g_ov_toast.tex = NULL; }
    if (g_ov_fps.tex) { SDL_DestroyTexture(g_ov_fps.tex); g_ov_fps.tex = NULL; }
}
void plat_settings_changed(void) { g_dirty = 1; g_pic_ok = 0; }

static void open_menu(void)
{
    release_all();
    clock_pause(1);
    snd_pause_game(1);
    PS3DBG("menu: open");
    int act = gm_run(g_ren, g_have_save);
    PS3DBG("menu: closed, action %d", act);
    ui_present_free();
    if (act == GM_SAVE) {
        if (ss_save(JW, JH, vm_time_ms())) { g_have_save = 1; toast(T(S_GAME_SAVED)); }
        else toast(T(S_SAVE_FAIL));
    } else if (act == GM_LOAD) {
        /* loading means a fresh start of the app with "continue" */
        FILE *f = fopen(GJ_DIR "/m7l_relaunch.txt", "wb");
        if (f) { fprintf(f, "%s\nresume\n", g_jar_path); fclose(f); }
        act = GM_EXIT;
    }
    snd_pause_game(0);
    clock_pause(0);
    apply_runtime_settings();
    if (act == GM_RESTART || g_gc.scr != g_scr_started) {
        /* start this game again (also when the phone screen size changed) */
        FILE *f = fopen(GJ_DIR "/m7l_relaunch.txt", "wb");
        if (f) { fprintf(f, "%s\n", g_jar_path); fclose(f); }
        PS3DBG("menu: restart %s", g_jar_path);
        act = GM_EXIT;
    }
    if (act == GM_EXIT) {
        toast(T(S_EXITING));
        request_exit();
    }
    render();
}
#endif

void plat_poll(void)
{
    WHERE("poll");
    m7l_progress++;
#if defined(M7L_PS3) || defined(M7L_PS4)
    {
        static uint32_t last_beat;
        uint32_t now = SDL_GetTicks();
        extern volatile unsigned g_audio_cbs;
        if (now - last_beat >= 2000) { last_beat = now; PS3VDBG("vm alive %u ms, frames %d, audio %u", (unsigned)now, g_dbg_frames, g_audio_cbs); }
    }
#endif
    PadState ps;
    memset(&ps, 0, sizeof(ps));
    SDL_Event e;
#if !defined(M7L_PS2) && !defined(M7L_PS3) && !defined(M7L_PS4)
    /* desktop: keyboard as a controller */
    static unsigned char kb[NBTN], kmenu;
#endif
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) vm_exit_requested = 1;
#if !defined(M7L_PS2) && !defined(M7L_PS3) && !defined(M7L_PS4)
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            if (e.key.repeat) continue;
            int d = e.type == SDL_KEYDOWN, k = -1;
            switch (e.key.keysym.sym) {
            case SDLK_UP: k = BTN_UP; break; case SDLK_DOWN: k = BTN_DOWN; break;
            case SDLK_LEFT: k = BTN_LEFT; break; case SDLK_RIGHT: k = BTN_RIGHT; break;
            case SDLK_RETURN: case SDLK_SPACE: k = BTN_X; break;
            case SDLK_ESCAPE: case SDLK_x: k = BTN_O; break;
            case SDLK_a: k = BTN_SQ; break; case SDLK_s: k = BTN_TRI; break;
            case SDLK_q: k = BTN_L1; break; case SDLK_w: k = BTN_R1; break;
            case SDLK_e: k = BTN_L2; break; case SDLK_r: k = BTN_R2; break;
            case SDLK_z: k = BTN_START; break; case SDLK_h: k = BTN_SELECT; break;
            case SDLK_TAB: kmenu = d; break;
            case SDLK_0: case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
            case SDLK_5: case SDLK_6: case SDLK_7: case SDLK_8: case SDLK_9:
                key_set(PK_0 + (e.key.keysym.sym - SDLK_0), d); break;
            }
            if (k >= 0) kb[k] = d;
        }
#endif
    }
#if !defined(M7L_PS2) && !defined(M7L_PS3) && !defined(M7L_PS4)
    memcpy(ps.b, kb, NBTN);
    ps.menu = kmenu;
    pad_apply(&ps);
#endif
#ifdef M7L_PS2
    {
        uint16_t b = pad_read();
        unsigned char v[NBTN] = {
            (b & PAD_UP) != 0, (b & PAD_DOWN) != 0, (b & PAD_LEFT) != 0, (b & PAD_RIGHT) != 0,
            (b & PAD_CROSS) != 0, (b & PAD_CIRCLE) != 0, (b & PAD_SQUARE) != 0, (b & PAD_TRIANGLE) != 0,
            (b & PAD_L1) != 0, (b & PAD_R1) != 0, (b & PAD_L2) != 0, (b & PAD_R2) != 0,
            (b & PAD_START) != 0, (b & PAD_SELECT) != 0, (b & PAD_L3) != 0, (b & PAD_R3) != 0 };
        memcpy(ps.b, v, NBTN);
        pad_apply(&ps);
    }
#endif
#ifdef M7L_PS3
    {
        const padData *d = ui_ps3_pad();
        unsigned char v[NBTN] = {
            d->BTN_UP, d->BTN_DOWN, d->BTN_LEFT, d->BTN_RIGHT, d->BTN_CROSS, d->BTN_CIRCLE, d->BTN_SQUARE, d->BTN_TRIANGLE,
            d->BTN_L1, d->BTN_R1, d->BTN_L2, d->BTN_R2, d->BTN_START, d->BTN_SELECT, d->BTN_L3, d->BTN_R3 };
        memcpy(ps.b, v, NBTN);
        if (d->len) {
            ps.lx = d->ANA_L_H - 128; ps.ly = d->ANA_L_V - 128;
            ps.rx = d->ANA_R_H - 128; ps.ry = d->ANA_R_V - 128;
        }
        /* left stick = d-pad, unless it moves the touch cursor */
        if (!g_gc.touch && d->len) {
            if (ps.ly < -80) ps.b[BTN_UP] = 1;
            if (ps.ly > 80) ps.b[BTN_DOWN] = 1;
            if (ps.lx < -80) ps.b[BTN_LEFT] = 1;
            if (ps.lx > 80) ps.b[BTN_RIGHT] = 1;
        }
        pad_apply(&ps);
    }
#endif
#ifdef M7L_PS4
    {
        ps4_read();
        unsigned b = g_pd4.buttons;
        unsigned char v[NBTN] = {
            (b & ORBIS_PAD_BUTTON_UP) != 0, (b & ORBIS_PAD_BUTTON_DOWN) != 0, (b & ORBIS_PAD_BUTTON_LEFT) != 0,
            (b & ORBIS_PAD_BUTTON_RIGHT) != 0, (b & ORBIS_PAD_BUTTON_CROSS) != 0, (b & ORBIS_PAD_BUTTON_CIRCLE) != 0,
            (b & ORBIS_PAD_BUTTON_SQUARE) != 0, (b & ORBIS_PAD_BUTTON_TRIANGLE) != 0,
            (b & ORBIS_PAD_BUTTON_L1) != 0, (b & ORBIS_PAD_BUTTON_R1) != 0, (b & ORBIS_PAD_BUTTON_L2) != 0,
            (b & ORBIS_PAD_BUTTON_R2) != 0, (b & ORBIS_PAD_BUTTON_OPTIONS) != 0, 0,
            (b & ORBIS_PAD_BUTTON_L3) != 0, (b & ORBIS_PAD_BUTTON_R3) != 0 };
        memcpy(ps.b, v, NBTN);
        /* game menu: the touch pad click, or a finger resting on the touch pad
           for half a second, or L3 + R3 together */
        {
            static uint32_t touch_since;
            static int logged;
            int click = (b & ORBIS_PAD_BUTTON_TOUCH_PAD) != 0;
            int finger = g_pd4.touch.fingers > 0;
            uint32_t now = SDL_GetTicks();
            if (finger) { if (!touch_since) touch_since = now; } else touch_since = 0;
            int held = finger && now - touch_since >= 500;
            int l3r3 = (b & ORBIS_PAD_BUTTON_L3) && (b & ORBIS_PAD_BUTTON_R3);
            ps.menu = click || held || l3r3;
            if (ps.menu && !logged) { logged = 1; PS3DBG("menu button: click %d finger %d l3r3 %d buttons 0x%x", click, held, l3r3, b); }
        }
        if (g_pd4.leftStick.x || g_pd4.leftStick.y) {
            ps.lx = g_pd4.leftStick.x - 128; ps.ly = g_pd4.leftStick.y - 128;
            ps.rx = g_pd4.rightStick.x - 128; ps.ry = g_pd4.rightStick.y - 128;
        }
        if (!g_gc.touch) {
            if (ps.ly < -80) ps.b[BTN_UP] = 1;
            if (ps.ly > 80) ps.b[BTN_DOWN] = 1;
            if (ps.lx < -80) ps.b[BTN_LEFT] = 1;
            if (ps.lx > 80) ps.b[BTN_RIGHT] = 1;
        }
        pad_apply(&ps);
    }
#endif
    key_repeat();
    script_poll();
    if (g_request_exit && g_exit_deadline && SDL_GetTicks() > g_exit_deadline) {
        PS3DBG("game did not close itself: leaving");
        vm_exit_requested = 1;
    }
    if (g_toast_until && SDL_GetTicks() >= g_toast_until) { g_toast_until = 0; render(); }
    /* keep the picture alive even if the game stops presenting (and show the cursor moving) */
    if (g_have_frame && (SDL_GetTicks() - g_last_present > 500 || (g_dirty && g_gc.touch && SDL_GetTicks() - g_last_present > 30))) {
        render();
        g_last_present = SDL_GetTicks();
    }
}

void plat_idle(int ms) { WHERE("idle"); if (ms > 0) SDL_Delay(ms); WHERE("vm"); }

#ifdef M7L_PS4
/* Watchdog: every 3 s one line with the frame / audio counters, and a line
   saying where the program is when it has not moved for 3 s. */
static int watchdog(void *u)
{
    (void)u;
    unsigned last = m7l_progress, still = 0;
    extern volatile unsigned g_audio_cbs;
    for (int n = 0;; n++) {
        SDL_Delay(1000);
        unsigned p = m7l_progress;
        if (p == last && !g_paused) {
            if (++still == 3) PS3DBG("STUCK at '%s' t=%u frames=%d audio=%u", (const char *)m7l_where, (unsigned)SDL_GetTicks(), g_dbg_frames, g_audio_cbs);
        } else {
            if (still >= 3) PS3DBG("moving again at t=%u", (unsigned)SDL_GetTicks());
            still = 0;
        }
        last = p;
        if (n % 3 == 2 && n < 600) PS3DBG("alive t=%u frames=%d audio=%u at '%s'", (unsigned)SDL_GetTicks(), g_dbg_frames, g_audio_cbs, (const char *)m7l_where);
    }
    return 0;
}
#endif

void snd_init(void);


/* ------------------------------------------------------------------ */
#ifdef M7L_PS2
static char g_self_return[256];
static void return_to_menu(void)
{
    static const char *cands[] = { "mass:/APPS/M7LRETRO/M7LRETRO.ELF", "mass:/APPS/M7LRETRO.ELF", "mass:/M7LRETRO.ELF", NULL };
    if (g_pad_ok) padPortClose(0, 0);
    if (g_self_return[0]) LoadELFFromFile(g_self_return, 0, NULL);
    for (int i = 0; cands[i]; i++) {
        FILE *f = fopen(cands[i], "rb");
        if (!f) continue;
        fclose(f);
        static char p[256];
        strcpy(p, cands[i]);
        LoadELFFromFile(p, 0, NULL);
    }
    Exit(0);
}
#endif

#ifdef M7L_PS3
static char g_self[512];
/* start EBOOT again: a clean process for the game browser */
static void return_to_menu(void)
{
    void m7l_dbg(const char *msg);
    m7l_dbg("return_to_menu");
    if (vm_exit_requested == 2 || !g_self[0]) { SDL_Quit(); exit(0); }
    SDL_Quit();
    sysProcessExitSpawn2(g_self, NULL, NULL, NULL, 0, 1001, SYS_PROCESS_SPAWN_STACK_SIZE_1M);
    exit(0);
}
#endif

#ifdef M7L_PS4
/* A PS4 app must not just return from main(): the system shows error
   CE-34878-0. LoadExec("exit") closes it the proper way. */
static void ps4_exit(void)
{
    m7l_dbg("exit");
    SDL_Quit();
    int r = sceSystemServiceLoadExec("exit", NULL);
    PS3DBG("LoadExec(exit) returned 0x%x", (unsigned)r);
    exit(0);
}
/* start eboot.bin again: a clean process for the game browser */
static void return_to_menu(void)
{
    m7l_dbg("return_to_menu");
    SDL_Quit();
    int r = sceSystemServiceLoadExec("/app0/eboot.bin", NULL);
    PS3DBG("LoadExec(eboot) returned 0x%x", (unsigned)r);
    r = sceSystemServiceLoadExec("exit", NULL);
    PS3DBG("LoadExec(exit) returned 0x%x", (unsigned)r);
    exit(0);
}
#endif

int main(int argc, char **argv)
{
    const char *jar = argc > 1 ? argv[1] : "game.jar";
#ifdef M7L_PS3
    snprintf(g_self, sizeof(g_self), "%s", (argc > 0 && argv[0] && argv[0][0]) ? argv[0] : "/dev_hdd0/game/MLJV00001/USRDIR/EBOOT.BIN");
    {
        /* USRDIR of the package: games shipped in USRDIR/games are moved to gamejava */
        extern char m7l_app_dir[512];
        snprintf(m7l_app_dir, sizeof(m7l_app_dir), "%s", g_self);
        char *sl = strrchr(m7l_app_dir, '/');
        if (sl) *sl = 0; else m7l_app_dir[0] = 0;
    }
    mkdir("/dev_hdd0/gamejava", 0777);
    {
        struct stat dst;
        m7l_verbose = stat("/dev_hdd0/gamejava/m7l_debug.on", &dst) == 0;
        /* keep the log small: start a new one when it gets big */
        if (stat("/dev_hdd0/gamejava/m7l_debug.txt", &dst) == 0 && dst.st_size > 64 * 1024) remove("/dev_hdd0/gamejava/m7l_debug.txt");
    }
    PS3DBG("start argc=%d argv0=%s build %s", argc, g_self, M7L_BUILD);
    pad_open();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        PS3DBG("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    {
        /* the PS3 renderer's framebuffers have the TV's real size (e.g. 1920x1080);
           a smaller window is drawn only in the top-left corner */
        SDL_DisplayMode dm;
        int dw = 1280, dh = 720;
        if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w >= 640 && dm.h >= 480) { dw = dm.w; dh = dm.h; }
        g_win = SDL_CreateWindow("Game Java", 0, 0, dw, dh, 0);
    }
    g_ren = SDL_CreateRenderer(g_win, -1, 0);
    SDL_GetRendererOutputSize(g_ren, &g_out_w, &g_out_h);
    PS3DBG("step: after renderer, output %dx%d", g_out_w, g_out_h);
    par_init();
    if (argc < 2) {
        jar = browser_run(g_ren);
        if (!jar) { SDL_Quit(); return 0; }
    }
#endif
#ifdef M7L_PS4
    {
        /* games shipped in the package (/app0/games) are copied to /data/gamejava */
        extern char m7l_app_dir[512];
        snprintf(m7l_app_dir, sizeof(m7l_app_dir), "/app0");
    }
    mkdir(GJ_DIR, 0777);
    {
        struct stat dst;
        m7l_verbose = stat(GJ_DIR "/m7l_debug.on", &dst) == 0;
        if (stat(GJ_DIR "/m7l_debug.txt", &dst) == 0 && dst.st_size > 64 * 1024) remove(GJ_DIR "/m7l_debug.txt");
    }
    PS3DBG("start argc=%d build %s", argc, M7L_BUILD);
    pad_open();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { PS3DBG("SDL_Init failed: %s", SDL_GetError()); ps4_exit(); }
    {
        SDL_DisplayMode dm;
        int dw = 1920, dh = 1080;
        if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w >= 640 && dm.h >= 480) { dw = dm.w; dh = dm.h; }
        if (getenv("M7L_OUT")) sscanf(getenv("M7L_OUT"), "%dx%d", &dw, &dh);     /* desktop tests */
        g_win = SDL_CreateWindow("Game Java", 0, 0, dw, dh, 0);
    }
    if (!g_win) { PS3DBG("window failed: %s", SDL_GetError()); ps4_exit(); }
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    if (!g_ren) { PS3DBG("renderer failed: %s", SDL_GetError()); ps4_exit(); }
    SDL_GetRendererOutputSize(g_ren, &g_out_w, &g_out_h);
    PS3DBG("video %dx%d", g_out_w, g_out_h);
    {
        /* the system keeps its start-up picture over the app until it is told
           to hide it; without this the game runs behind it (seen on 13.52) */
        int a = (int)sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
        int b = sceSystemServiceHideSplashScreen();
        PS3DBG("splash: module %x hide %x", a, b);
    }
    par_init();
    if (argc < 2) {
        jar = browser_run(g_ren);
        if (!jar) ps4_exit();
    }
#endif
#ifdef M7L_PS2
    SifInitRpc(0);
    while (!SifIopReset(NULL, 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    sbv_patch_fileio();
    init_ps2_filesystem_driver();
    init_joystick_driver(true);
    pad_open();
    ChangeThreadPriority(GetThreadId(), 64);   /* the audio thread runs above the VM */
    if (argc > 2) snprintf(g_self_return, sizeof(g_self_return), "%s", argv[2]);
    waitUntilDeviceIsReady((char *)jar);
#endif
    /* saves: <jar folder>/rms/<jar name>/ */
    {
        char dir[512];
        snprintf(dir, sizeof(dir), "%s", jar);
        char *sl = strrchr(dir, '/');
        const char *base = sl ? sl + 1 : dir;
        char name[256];
        snprintf(name, sizeof(name), "%s", base);
        char *dot = strrchr(name, '.');
        if (dot) *dot = 0;
        snprintf(g_game_name, sizeof(g_game_name), "%s", name);
        snprintf(g_jar_path, sizeof(g_jar_path), "%s", jar);
        if (sl) *sl = 0; else strcpy(dir, ".");
        char rms[512];
        snprintf(rms, sizeof(rms), "%s/rms", dir);
        mkdir(rms, 0777);
        snprintf(g_rms_dir, sizeof(g_rms_dir), "%s/rms/%.200s", dir, name);
        mkdir(g_rms_dir, 0777);
        char lp[700];
        snprintf(lp, sizeof(lp), "%s/m7ljava.log", dir);
        FILE *lf = fopen(lp, "wb");
        if (lf) vm_set_log(lf);
        snprintf(g_cfg_path, sizeof(g_cfg_path), "%s/m7ljava.cfg", dir);
        gc_load();
    }
#ifdef M7L_PS2
    {
        /* same display mode as M7L GAME PS2 */
        static const char *names[] = { "480i", "576i", "480p", "720p", "1080i" };
        FILE *f = fopen("mass:/m7lretro/settings.ini", "rb");
        if (f) {
            char line[128];
            while (fgets(line, sizeof(line), f))
                if (!strncmp(line, "video=", 6))
                    for (int i = 0; i < 5; i++) if (!strncmp(line + 6, names[i], strlen(names[i]))) m7l_video_mode = i;
            fclose(f);
        }
    }
#endif
#if !defined(M7L_PS3) && !defined(M7L_PS4)
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { vm_log("SDL: %s\n", SDL_GetError()); return 1; }
#endif
#if !defined(M7L_PS2) && !defined(M7L_PS3) && !defined(M7L_PS4)
    g_out_w = 480; g_out_h = 640;
    if (getenv("M7L_OUT")) sscanf(getenv("M7L_OUT"), "%dx%d", &g_out_w, &g_out_h);
#endif
#ifdef M7L_PS2
    {
        /* window = GS buffer of the selected mode (must match the patched renderer) */
        static const int fbw[5] = { 640, 640, 640, 640, 960 }, fbh[5] = { 448, 512, 448, 720, 540 };
        if (m7l_video_mode < 0 || m7l_video_mode > 4) m7l_video_mode = 0;
        g_out_w = fbw[m7l_video_mode];
        g_out_h = fbh[m7l_video_mode];
    }
#endif
#if !defined(M7L_PS3) && !defined(M7L_PS4)
    g_win = SDL_CreateWindow("Game Java", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, g_out_w, g_out_h, 0);
    g_ren = SDL_CreateRenderer(g_win, -1, 0);
    SDL_GetRendererOutputSize(g_ren, &g_out_w, &g_out_h);
#endif
#ifdef M7L_MENU
    ui_init();      /* menu fonts, settings (already done when the game list ran) */
#endif
    script_init();
    snd_init();
#ifdef M7L_MENU
    snd_game_volume = g_ui.gamevol;
#endif
    clock_set_speed(g_gc.speed);

    PS3DBG("game: vm_init %s", jar);
#ifdef M7L_PS4
    SDL_CreateThread(watchdog, "watchdog", NULL);
#endif
#if defined(M7L_PS3) || defined(M7L_PS4)
    if (m7l_verbose) vm_native_trace = ps3_native_trace;
#endif
    if (vm_init(rt_jar, sizeof(rt_jar), jar) != 0) {
        vm_log("cannot start %s\n", jar);
#if defined(M7L_PS2) || defined(M7L_PS3) || defined(M7L_PS4)
        SDL_Delay(3000);
        return_to_menu();
#endif
        return 1;
    }
    /* screen size the game was made for (Nokia attributes), else 240x320 */
    {
        const char *keys[] = { "Nokia-MIDlet-Original-Display-Size", "Nokia-MIDlet-Target-Display-Size", "MIDlet-Display-Size", NULL };
        for (int i = 0; keys[i]; i++) {
            const char *v = vm_manifest(keys[i]);
            int w, h;
            if (v && sscanf(v, "%d%*[ ,x]%d", &w, &h) == 2 && w >= 96 && h >= 64 && w <= 640 && h <= 640) { JW = w; JH = h; break; }
        }
        /* (M7L) some games declare no size and are really drawn for a smaller
           phone screen, so the default 240x320 leaves them in a corner. Known
           titles get their real native size here (fixes Bounce). */
        if (g_gc.scr == 0 && JW == 240 && JH == 320) {
            const char *mn = vm_manifest("MIDlet-1"); if (!mn) mn = "";
            static const struct { const char *key; short w, h; } nativ[] = {
                { "com.nokia.mid.appl.boun.Bounce", 128, 160 },
                { NULL, 0, 0 } };
            for (int i = 0; nativ[i].key; i++)
                if (strstr(mn, nativ[i].key) || (jar && strstr(jar, nativ[i].key))) { JW = nativ[i].w; JH = nativ[i].h; break; }
        }
        /* a touch-screen game (Nokia 5800 and the like) with no settings yet:
           touch on, and its phone's screen size when the file name says so */
        {
            int vm_game_uses_touch(void);
            if (0 && !g_gc_detected && vm_game_uses_touch()) {
                g_gc.touch = 1;
                static const char *ts[] = { "5800", "5530", "5230", "5228", "5250", "N97", "X6", "C6", "S60v5", "S60_5", "360x640", "640x360", "_TS", "touch", "Touch", NULL };
                for (int i = 0; ts[i]; i++)
                    if (strstr(jar, ts[i])) { g_gc.scr = NSCR - 1; break; }   /* 640x640, cut to the drawn part */
                PS3DBG("touch game: touch on, screen %d", g_gc.scr);
            }
            if (!g_gc_detected) { g_gc_detected = 1; gc_save(); }
        }
        /* chosen in the game menu */
        g_scr_started = g_gc.scr;
        if (g_gc.scr > 0) { JW = g_scr_sizes[g_gc.scr][0]; JH = g_scr_sizes[g_gc.scr][1]; }
        g_frame = calloc((size_t)JW * JH, 4);
        PS3DBG("game: screen %dx%d output %dx%d", JW, JH, g_out_w, g_out_h);
    }
    const char *m1 = vm_manifest("MIDlet-1");
    char cls[256] = "";
    if (m1) {
        /* "Name, icon, class" */
        const char *c = strrchr(m1, ',');
        snprintf(cls, sizeof(cls), "%s", c ? c + 1 : m1);
        char *p = cls;
        while (*p == ' ') p++;
        memmove(cls, p, strlen(p) + 1);
        size_t l = strlen(cls);
        while (l && (cls[l - 1] == ' ' || cls[l - 1] == '\r')) cls[--l] = 0;
    }
    if (!cls[0]) { int vm_guess_midlet(char *out, int n); vm_guess_midlet(cls, sizeof(cls)); }
    vm_log("M7L JAVA: %s main class %s screen %dx%d\n", jar, cls, JW, JH);
    Class *mc = vm_find_class("javax/microedition/midlet/MIDlet");
    Method *mm = mc ? vm_find_method(mc, "m7lMain", "(Ljava/lang/String;)V") : NULL;
    if (!mm || !cls[0]) {
        vm_log("no MIDlet\n");
#if defined(M7L_PS2) || defined(M7L_PS3) || defined(M7L_PS4)
        return_to_menu();
#endif
        return 1;
    }
    {
        char when[64];
        g_have_save = ss_exists(jar, when, sizeof(when));
    }
    int64_t saved_now = 0;
    if (m7l_resume_save && g_have_save && ss_load(jar, JW, JH, &saved_now)) {
        /* the game clock continues where it was */
        g_clk_v0 = saved_now;
        g_clk_real0 = SDL_GetTicks();
        PS3DBG("game: continued from the save");
    } else {
        JThread *t = vm_new_thread(NULL);
        Slot arg;
        arg.a = vm_new_string(cls);
        vm_push_frame(t, mm, &arg);
        vm_init_class(t, mc);
    }
#ifdef M7L_MENU
    toast(T(S_MENU_OPEN_HINT));
    g_toast_until = SDL_GetTicks() + 4000;
#endif
    PS3DBG("game: start %s", cls);
    vm_run();
    PS3DBG("game: vm_run returned, exit=%d", (int)vm_exit_requested);
    if (getenv("M7L_STATS")) { void vm_dump_profile(void); vm_dump_profile(); }
    vm_log("M7L JAVA: exit\n");
#if defined(M7L_PS2) || defined(M7L_PS3) || defined(M7L_PS4)
    return_to_menu();
#endif
    SDL_Quit();
    return 0;
}
