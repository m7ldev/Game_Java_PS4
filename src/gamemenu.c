/*
 * Game Java - menu over a paused game (PS4: touch pad, PS3: SELECT + START).
 * Screen (rotation, size, width), picture (filter, super resolution,
 * smoothing), controls (button mapping, d-pad keys, touch cursor),
 * performance (FPS, speed, frame skip), interface (language, theme, sounds).
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "ui.h"
#include "gamecfg.h"
#include "filters.h"

int gm_savestates = 1;      /* save / load available (savestate.c) */

enum { R_SECTION, R_OPTION, R_ACTION };
enum { O_PRESET, O_SCR, O_ROT, O_SIZE, O_WIDTH, O_INT, O_ASPECT, O_FILTER, O_SUPER, O_SMOOTH, O_DPAD, O_ROTKEYS, O_TOUCH, O_FPS, O_SPEED, O_SKIP,
       O_LANG, O_THEME, O_SOUND, O_VOL };
enum { A_RESUME, A_SAVE, A_LOAD, A_EXIT, A_MAP, A_ALL, A_RESET, A_RESTART };
typedef struct { int kind, label, id; } Row;
static Row g_rows[48];
static int g_nrows;
static char g_msg[96];
static Uint32 g_msg_until;

static void add(int kind, int label, int id)
{
    if (g_nrows < 48) { g_rows[g_nrows].kind = kind; g_rows[g_nrows].label = label; g_rows[g_nrows].id = id; g_nrows++; }
}
static void build_rows(int have_save)
{
    g_nrows = 0;
    add(R_SECTION, S_SEC_GAME, 0);
    add(R_ACTION, S_RESUME, A_RESUME);
    if (gm_savestates) {
        add(R_ACTION, S_SAVE, A_SAVE);
        if (have_save) add(R_ACTION, S_LOAD, A_LOAD);
    }
    add(R_ACTION, S_RESTART, A_RESTART);
    add(R_ACTION, S_EXIT, A_EXIT);
    add(R_SECTION, S_SEC_SCREEN, 0);
    add(R_OPTION, S_ROTATION, O_ROT);
    add(R_OPTION, S_ASPECT, O_ASPECT);
    add(R_OPTION, S_INTSCALE, O_INT);
    add(R_SECTION, S_SEC_PICTURE, 0);
    add(R_OPTION, S_FILTER, O_FILTER);
    add(R_OPTION, S_SUPERRES, O_SUPER);
    add(R_OPTION, S_SMOOTH, O_SMOOTH);
    add(R_SECTION, S_SEC_CONTROLS, 0);
    add(R_OPTION, S_PRESET, O_PRESET);
    add(R_ACTION, S_MAPPING, A_MAP);
    add(R_OPTION, S_DPAD, O_DPAD);
    add(R_OPTION, S_ROTKEYS, O_ROTKEYS);
    add(R_SECTION, S_SEC_PERF, 0);
    add(R_OPTION, S_FPS, O_FPS);
    add(R_OPTION, S_SPEED, O_SPEED);
    add(R_OPTION, S_FRAMESKIP, O_SKIP);
    add(R_SECTION, S_SEC_UI, 0);
    add(R_OPTION, S_LANGUAGE, O_LANG);
    add(R_OPTION, S_THEME, O_THEME);
    add(R_OPTION, S_SOUNDS, O_SOUND);
    add(R_OPTION, S_GAMEVOL, O_VOL);
}

static const int SPEEDS[] = { 25, 50, 75, 100, 125, 150, 200, 300 };
#define NSPEEDS 8

/* button presets: up down left right X O square triangle L1 R1 L2 R2 start select L3 R3 */
#define NPRESET 5
static const unsigned char PRESETS[NPRESET][NBTN] = {
    { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_FIRE, PK_SOFT2, PK_0 + 5, PK_STAR, PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 },
    { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_UP, PK_SOFT2, PK_0 + 5, PK_STAR, PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 },
    { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_0 + 5, PK_SOFT2, PK_UP, PK_STAR, PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 },
    { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_UP, PK_SOFT2, PK_DOWN, PK_0 + 5, PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 },
    { PK_0 + 2, PK_0 + 8, PK_0 + 4, PK_0 + 6, PK_0 + 5, PK_SOFT2, PK_0, PK_STAR, PK_0 + 1, PK_0 + 3, PK_0 + 7, PK_0 + 9, PK_SOFT1, PK_POUND, PK_POUND, PK_0 },
};
static const int PRESET_NAMES[NPRESET] = { S_P_STD, S_P_JUMP, S_P_ACTION, S_P_RACING, S_P_NUM };
static int cur_preset(void)
{
    for (int i = 0; i < NPRESET; i++) if (!memcmp(PRESETS[i], g_gc.map, NBTN)) return i;
    return -1;
}

static int dpad_numbers(void)
{
    return g_gc.map[BTN_UP] == PK_0 + 2 && g_gc.map[BTN_DOWN] == PK_0 + 8 &&
           g_gc.map[BTN_LEFT] == PK_0 + 4 && g_gc.map[BTN_RIGHT] == PK_0 + 6;
}

static void opt_text(int id, char *b, int n)
{
    switch (id) {
    case O_PRESET: { int i = cur_preset(); snprintf(b, n, "%s", T(i < 0 ? S_P_CUSTOM : PRESET_NAMES[i])); break; }
    case O_SCR: if (g_gc.scr == NSCR - 1) snprintf(b, n, "%s 640", T(S_AUTO)); else if (g_gc.scr) snprintf(b, n, "%dx%d", g_scr_sizes[g_gc.scr][0], g_scr_sizes[g_gc.scr][1]); else snprintf(b, n, "%s", T(S_AUTO)); break;
    case O_ROT: snprintf(b, n, "%d\xC2\xB0", g_gc.rot * 90); break;
    case O_SIZE: snprintf(b, n, "%d%%", g_gc.size); break;
    case O_WIDTH: if (g_gc.width) snprintf(b, n, "%d%%", g_gc.width); else snprintf(b, n, "%s", T(S_FULL)); break;
    case O_ASPECT: {
        static const char *en[] = { "Original", "4:3", "16:9", "16:10", "Fill" };
        static const char *ar[] = { "\xd8\xa3\xd8\xb5\xd9\x84\xd9\x8a", "4:3", "16:9", "16:10", "\xd8\xaa\xd8\xb9\xd8\xa8\xd8\xa6\xd8\xa9" };
        int a = g_gc.aspect; if (a < 0) a = 0; if (a > 4) a = 4;
        snprintf(b, n, "%s", g_ui.lang ? ar[a] : en[a]);
        break;
    }
    case O_INT: snprintf(b, n, "%s", T(g_gc.intscale ? S_ON : S_OFF)); break;
    case O_FILTER: snprintf(b, n, "%s", g_gc.filter ? flt_name(g_gc.filter) : T(S_OFF)); break;
    case O_SUPER: snprintf(b, n, "%s", T(g_gc.superres == 2 ? S_MAX : g_gc.superres ? S_ON : S_OFF)); break;
    case O_SMOOTH: snprintf(b, n, "%s", T(g_gc.smooth ? S_ON : S_OFF)); break;
    case O_DPAD: snprintf(b, n, "%s", T(dpad_numbers() ? S_NUMBERS : S_ARROWS)); break;
    case O_ROTKEYS: snprintf(b, n, "%s", T(g_gc.rotkeys ? S_ON : S_OFF)); break;
    case O_TOUCH: snprintf(b, n, "%s", T(g_gc.touch ? S_ON : S_OFF)); break;
    case O_FPS: snprintf(b, n, "%s", T(g_gc.fps ? S_ON : S_OFF)); break;
    case O_SPEED: snprintf(b, n, "%d%%", g_gc.speed); break;
    case O_SKIP: if (g_gc.frameskip) snprintf(b, n, "%d", g_gc.frameskip); else snprintf(b, n, "%s", T(S_OFF)); break;
    case O_LANG: snprintf(b, n, "%s", g_ui.lang ? "\xd8\xa7\xd9\x84\xd8\xb9\xd8\xb1\xd8\xa8\xd9\x8a\xd8\xa9" : "English"); break;
    case O_THEME: snprintf(b, n, "%s", UI_AR ? g_themes[g_ui.theme].name_ar : g_themes[g_ui.theme].name_en); break;
    case O_SOUND: snprintf(b, n, "%s", ui_sound_name(g_ui.sound)); break;
    case O_VOL: snprintf(b, n, "%d%%", g_ui.gamevol); break;
    default: b[0] = 0;
    }
}

static int cyc(int v, int d, int n) { v += d; if (v < 0) v = n - 1; if (v >= n) v = 0; return v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void opt_change(int id, int d)
{
    switch (id) {
    case O_PRESET: { int i = cur_preset(); i = i < 0 ? (d > 0 ? 0 : NPRESET - 1) : cyc(i, d, NPRESET); memcpy(g_gc.map, PRESETS[i], NBTN); break; }
    case O_SCR: g_gc.scr = cyc(g_gc.scr, d, NSCR); break;
    case O_ROT: g_gc.rot = cyc(g_gc.rot, d, 4); break;
    case O_SIZE: g_gc.size = clampi(g_gc.size + 2 * d, 50, 100); break;
    case O_WIDTH: {
        int i = g_gc.width ? (g_gc.width - 100) / 5 : 21;
        i = clampi(i + d, 0, 21);
        g_gc.width = i == 21 ? 0 : 100 + i * 5;
        break;
    }
    case O_ASPECT: g_gc.aspect = cyc(g_gc.aspect, d, 5); break;
    case O_INT: g_gc.intscale = !g_gc.intscale; break;
    case O_FILTER: g_gc.filter = cyc(g_gc.filter, d, FLT_COUNT); break;
    case O_SUPER: g_gc.superres = cyc(g_gc.superres, d, 3); break;
    case O_SMOOTH: g_gc.smooth = !g_gc.smooth; break;
    case O_DPAD:
        if (dpad_numbers()) {
            g_gc.map[BTN_UP] = PK_UP; g_gc.map[BTN_DOWN] = PK_DOWN; g_gc.map[BTN_LEFT] = PK_LEFT; g_gc.map[BTN_RIGHT] = PK_RIGHT;
            if (g_gc.map[BTN_X] == PK_0 + 5) g_gc.map[BTN_X] = PK_FIRE;
        } else {
            g_gc.map[BTN_UP] = PK_0 + 2; g_gc.map[BTN_DOWN] = PK_0 + 8; g_gc.map[BTN_LEFT] = PK_0 + 4; g_gc.map[BTN_RIGHT] = PK_0 + 6;
            if (g_gc.map[BTN_X] == PK_FIRE) g_gc.map[BTN_X] = PK_0 + 5;
        }
        break;
    case O_ROTKEYS: g_gc.rotkeys = !g_gc.rotkeys; break;
    case O_TOUCH: g_gc.touch = !g_gc.touch; break;
    case O_FPS: g_gc.fps = !g_gc.fps; break;
    case O_SPEED: {
        int i = 3;
        for (int k = 0; k < NSPEEDS; k++) if (SPEEDS[k] == g_gc.speed) i = k;
        g_gc.speed = SPEEDS[clampi(i + d, 0, NSPEEDS - 1)];
        break;
    }
    case O_SKIP: g_gc.frameskip = cyc(g_gc.frameskip, d, 4); break;
    case O_LANG: g_ui.lang = !g_ui.lang; break;
    case O_THEME: g_ui.theme = cyc(g_ui.theme, d, UI_NTHEMES); break;
    case O_SOUND: g_ui.sound = cyc(g_ui.sound, d, UI_NSOUNDS); break;
    case O_VOL: g_ui.gamevol = clampi(g_ui.gamevol + 10 * d, 0, 100); break;
    }
}

static void say(const char *m)
{
    snprintf(g_msg, sizeof(g_msg), "%s", m);
    g_msg_until = SDL_GetTicks() + 2200;
}

/* small filled triangle pointing left (-1) or right (1) */
static void tri(int cx, int cy, int dir, uint32_t col)
{
    for (int i = 0; i < 9; i++) {
        int x = dir > 0 ? cx - 4 + i : cx + 4 - i, hh = 8 - i;
        ui_fill(x, cy - hh, 1, hh * 2 + 1, col, 255);
    }
}

/* the paused game, with the current screen and picture settings */
static void draw_preview(int bx, int by, int bw, int bh)
{
    ui_rrect(bx, by, bw, bh, 20, TH->panel, 230);
    int w, h, lw, lh;
    const uint32_t *pic = plat_preview(&w, &h, &lw, &lh);
    int ax = bx + 20, ay = by + 20, aw = bw - 40, ah = bh - 80;
    if (pic && w > 0 && h > 0) {
        /* the shape it has on the TV */
        double asp = g_gc.width ? (double)lw / lh * g_gc.width / 100.0 : 16.0 / 9.0;
        int pw = aw, ph = (int)(aw / asp);
        if (ph > ah) { ph = ah; pw = (int)(ah * asp); }
        int px = ax + (aw - pw) / 2, py = ay + (ah - ph) / 2;
        ui_fill(px - 3, py - 3, pw + 6, ph + 6, 0x000000, 255);
        ui_resample(pic, w, h, w, g_cv + (size_t)py * CW + px, pw, ph, CW, g_gc.smooth, 0);
    }
    char info[128];
    snprintf(info, sizeof(info), "%s  \xE2\x80\xA2  %dx%d \xE2\x86\x92 %dx%d", T(S_PREVIEW), lw, lh, w, h);
    ui_text(3, info, bx + bw / 2, by + bh - 48, TH->t3, 1, bw - 30);
}

static void draw_rows(int sel, int top, int vis, int lx, int ly, int lw, int rh)
{
    int rtl = UI_AR;
    ui_rrect(lx - 10, ly - 12, lw + 20, vis * rh + 24, 20, TH->panel, 230);
    for (int r = 0; r < vis; r++) {
        int i = top + r;
        if (i >= g_nrows) break;
        Row *row = &g_rows[i];
        int y = ly + r * rh;
        int nx = rtl ? lx + lw - 18 : lx + 18, al = rtl ? 2 : 0;
        if (row->kind == R_SECTION) {
            ui_text(3, T(row->label), nx, y + 14, TH->accent2, al, 0);
            int tw = ui_text_w(3, T(row->label));
            if (rtl) ui_fill(lx + 10, y + 26, lw - tw - 46, 1, TH->line, 255);
            else ui_fill(lx + 18 + tw + 14, y + 26, lw - tw - 46, 1, TH->line, 255);
            continue;
        }
        int on = i == sel;
        if (on) ui_rrect(lx, y + 2, lw, rh - 6, 12, TH->accent, 255);
        uint32_t tc = on ? TH->sel_text : TH->t2;
        if (row->kind == R_OPTION) {
            char v[96];
            opt_text(row->id, v, sizeof(v));
            int vw = ui_text_w(0, v);
            int vx = rtl ? lx + 40 : lx + lw - 40 - vw;
            ui_text(0, T(row->label), nx, y + 8, tc, al, lw - vw - 110);
            ui_text(0, v, vx, y + 8, on ? TH->sel_text : TH->t1, 0, 0);
            if (on) { tri(vx - 18, y + 20, -1, TH->sel_text); tri(vx + vw + 18, y + 20, 1, TH->sel_text); }
        } else {
            ui_text(0, T(row->label), nx, y + 8, tc, al, lw - 60);
            if (row->id == A_MAP) tri(rtl ? lx + 24 : lx + lw - 24, y + 20, rtl ? -1 : 1, tc);
        }
    }
    if (g_nrows > vis) {
        int th = vis * rh, bh = th * vis / g_nrows;
        if (bh < 24) bh = 24;
        int by = ly + (th - bh) * top / (g_nrows - vis);
        int sx = rtl ? lx - 6 : lx + lw + 4;
        ui_fill(sx, ly, 3, th, TH->t1, 25);
        ui_fill(sx, by, 3, bh, TH->accent, 255);
    }
}

static void draw_msg(void)
{
    if (!g_msg[0] || SDL_GetTicks() > g_msg_until) { g_msg[0] = 0; return; }
    int w = ui_text_w(1, g_msg) + 60;
    ui_rrect(CW / 2 - w / 2, CH - 140, w, 56, 16, TH->accent, 255);
    ui_text(1, g_msg, CW / 2, CH - 128, TH->sel_text, 1, 0);
}

static void draw_menu(int sel, int top)
{
    ui_background();
    char hdr[200];
    snprintf(hdr, sizeof(hdr), "%s  \xE2\x80\xA2  %s", T(S_GAMEMENU), plat_game_name());
    ui_header(hdr);
    int rtl = UI_AR;
    int lx = rtl ? 40 : 670, pvx = rtl ? 660 : 40;
    draw_preview(pvx, 112, 580, 528);
    draw_rows(sel, top, 11, lx, 124, 570, 46);
    if (g_rows[sel].kind == R_OPTION && g_rows[sel].id == O_SCR)
        ui_text(3, T(S_RESTART_NOTE), pvx + 290, 112 + 528 - 24, TH->accent2, 1, 560);
    ui_footer(T(S_MENU_HINT));
    draw_msg();
}

/* ---- button mapping ---- */
static const char *btn_label(int b)
{
    static const char *names[NBTN] = {
        "\xE2\x86\x91", "\xE2\x86\x93", "\xE2\x86\x90", "\xE2\x86\x92", "\xE2\x9C\x95", "\xE2\x97\x8B", "\xE2\x96\xA1", "\xE2\x96\xB3",
        "L1", "R1", "L2", "R2",
#ifdef M7L_PS4
        "OPTIONS",
#else
        "START",
#endif
        "SELECT", "L3", "R3" };
    return names[b];
}
static void pk_name(int k, char *b, int n)
{
    if (k >= PK_0 && k <= PK_9) { snprintf(b, n, T(S_K_NUM), '0' + (k - PK_0)); return; }
    static const int ids[NPK] = { S_K_NONE, S_K_UP, S_K_DOWN, S_K_LEFT, S_K_RIGHT, S_K_FIRE, S_K_SOFTL, S_K_SOFTR,
                                  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, S_K_STAR, S_K_POUND, S_K_TOUCH };
    snprintf(b, n, "%s", T(ids[k]));
}
static int g_mbtn[NBTN], g_nmbtn;
static void draw_map(int sel, int top)
{
    ui_background();
    char hdr[200];
    snprintf(hdr, sizeof(hdr), "%s  \xE2\x80\xA2  %s", T(S_MAPPING), plat_game_name());
    ui_header(hdr);
    int rtl = UI_AR, vis = 11, rh = 46, lx = 190, lw = 900, ly = 124;
    ui_rrect(lx - 10, ly - 12, lw + 20, vis * rh + 24, 20, TH->panel, 230);
    for (int r = 0; r < vis; r++) {
        int i = top + r;
        if (i >= g_nmbtn) break;
        int b = g_mbtn[i], y = ly + r * rh, on = i == sel;
        if (on) ui_rrect(lx, y + 2, lw, rh - 6, 12, TH->accent, 255);
        char v[64];
        pk_name(g_gc.map[b], v, sizeof(v));
        int vw = ui_text_w(0, v);
        int bxp = rtl ? lx + lw - 30 : lx + 30, vx = rtl ? lx + 60 : lx + lw - 60 - vw;
        ui_text(1, btn_label(b), bxp, y + 6, on ? TH->sel_text : TH->t1, rtl ? 2 : 0, 0);
        ui_text(0, v, vx, y + 8, on ? TH->sel_text : TH->t2, 0, 0);
        if (on) { tri(vx - 18, y + 20, -1, TH->sel_text); tri(vx + vw + 18, y + 20, 1, TH->sel_text); }
    }
    ui_footer(T(S_MAP_HINT));
    draw_msg();
}

/* auto-repeat for the d-pad */
static unsigned g_prev;
static Uint32 g_held_t, g_rep_t;
static unsigned presses(void)
{
    unsigned b = ui_pad(), p = b & ~g_prev;
    Uint32 now = SDL_GetTicks();
    unsigned dirs = b & (BU | BD | BL | BR);
    if (dirs) {
        if (!g_held_t) g_held_t = now;
        else if (now - g_held_t > 380 && now - g_rep_t > 75) { p |= dirs; g_rep_t = now; }
    } else g_held_t = 0;
    g_prev = b;
    return p;
}

static void map_menu(SDL_Renderer *ren)
{
    g_nmbtn = 0;
    for (int b = 0; b < NBTN; b++) {
#ifdef M7L_PS4
        if (b == BTN_SELECT) continue;      /* the touch pad opens this menu */
#endif
        g_mbtn[g_nmbtn++] = b;
    }
    int sel = 0, top = 0, dirty = 1;
    for (;;) {
        unsigned p = presses();
        if (ui_quit) return;
        int old = sel;
        if (p & BD) sel = sel + 1 >= g_nmbtn ? 0 : sel + 1;
        if (p & BU) sel = sel - 1 < 0 ? g_nmbtn - 1 : sel - 1;
        if (sel != old) { ui_sound(UI_SND_MOVE); dirty = 1; }
        if (sel < top) top = sel;
        if (sel >= top + 11) top = sel - 10;
        if (p & (BL | BR | BX)) {
            int b = g_mbtn[sel];
            g_gc.map[b] = (unsigned char)cyc(g_gc.map[b], (p & BL) ? -1 : 1, PK_TOUCH);
            ui_sound(UI_SND_CHANGE);
            dirty = 1;
        }
        if (p & BT) {
            gc_default_map(g_gc.map);
            say(T(S_RESET_DONE));
            ui_sound(UI_SND_OK);
            dirty = 1;
        }
        if (p & BO) { ui_sound(UI_SND_BACK); return; }
        if (g_msg[0] && SDL_GetTicks() > g_msg_until) dirty = 1;
        if (dirty) { draw_map(sel, top); ui_present(ren); dirty = 0; }
        SDL_Delay(16);
    }
}

int gm_run(SDL_Renderer *ren, int have_save)
{
    build_rows(have_save);
    int sel = 1, top = 0, dirty = 1, result = GM_RESUME;
    GameCfg before = g_gc;
    UiSettings ui_before = g_ui;
    g_prev = ui_pad();      /* the button that opened the menu is still down */
    g_held_t = 0;
    g_msg[0] = 0;
    ui_sound(UI_SND_OK);
    for (;;) {
        unsigned p = presses();
        if (ui_quit) { result = GM_EXIT; break; }
        int old = sel;
        if (p & BD) { do sel = sel + 1 >= g_nrows ? 0 : sel + 1; while (g_rows[sel].kind == R_SECTION); }
        if (p & BU) { do sel = sel - 1 < 0 ? g_nrows - 1 : sel - 1; while (g_rows[sel].kind == R_SECTION); }
        if (p & BL1) { for (int k = sel - 1; k >= 0; k--) if (g_rows[k].kind == R_SECTION && k + 1 < sel) { sel = k + 1; break; } }
        if (p & BR1) { for (int k = sel + 1; k < g_nrows - 1; k++) if (g_rows[k].kind == R_SECTION) { sel = k + 1; break; } }
        if (sel != old) { ui_sound(UI_SND_MOVE); dirty = 1; }
        /* keep the section title in view */
        int want_top = sel - 1 >= 0 && g_rows[sel - 1].kind == R_SECTION ? sel - 1 : sel;
        if (want_top < top) top = want_top;
        if (sel >= top + 11) top = sel - 10;
        Row *row = &g_rows[sel];
        if (row->kind == R_OPTION && (p & (BL | BR | BX))) {
            opt_change(row->id, (p & BL) ? -1 : 1);
            if (row->id == O_SOUND) ui_sound(UI_SND_OK); else ui_sound(UI_SND_CHANGE);
            plat_settings_changed();
            dirty = 1;
        } else if (row->kind == R_ACTION && (p & BX)) {
            ui_sound(UI_SND_OK);
            if (row->id == A_RESUME) { result = GM_RESUME; break; }
            if (row->id == A_EXIT) { result = GM_EXIT; break; }
            if (row->id == A_SAVE) { result = GM_SAVE; break; }
            if (row->id == A_LOAD) { result = GM_LOAD; break; }
            if (row->id == A_RESTART) { result = GM_RESTART; break; }
            if (row->id == A_MAP) { map_menu(ren); g_prev = ui_pad(); }
            if (row->id == A_ALL) { gc_save_global(); say(T(S_SAVED_ALL)); }
            if (row->id == A_RESET) { gc_reset(); plat_settings_changed(); say(T(S_RESET_DONE)); }
            dirty = 1;
        }
        /* close: circle, or the menu button again */
#ifdef M7L_PS4
        if (p & BTP) { ui_sound(UI_SND_BACK); break; }
#elif defined(M7L_PS3)
        if ((g_prev & (BS | BSEL)) == (BS | BSEL) && (p & (BS | BSEL))) { ui_sound(UI_SND_BACK); break; }
#else
        if (p & BTP) { ui_sound(UI_SND_BACK); break; }
#endif
        if (p & BO) { ui_sound(UI_SND_BACK); break; }
        if (g_msg[0] && SDL_GetTicks() > g_msg_until) dirty = 1;
        if (dirty) { draw_menu(sel, top); ui_present(ren); dirty = 0; }
        SDL_Delay(16);
    }
    if (memcmp(&before, &g_gc, sizeof(g_gc))) gc_save();
    if (memcmp(&ui_before, &g_ui, sizeof(g_ui))) ui_settings_save();
    /* wait until the buttons are let go (they would reach the game) */
    for (int i = 0; i < 100 && ui_pad(); i++) SDL_Delay(16);
    return result;
}
