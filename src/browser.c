/*
 * Game Java (PS3 / PS4) - game list
 * Lists Java ME games (.jar .jad .zip) found on USB drives and the console's
 * internal storage and starts the chosen one. Settings: language, theme,
 * navigation sound, game volume.
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include <SDL.h>
#include "ui.h"

#define APP_VERSION "1.7"

int vm_peek_game(const char *path, char *name, int nn, char *vendor, int vn, char *version, int vv, uint8_t **icon, int *iconlen);
int ss_exists(const char *game_path, char *when, int n);        /* savestate.c */
extern int gm_savestates;

typedef struct {
    char path[512];
    char file[256];
    char where[16];
    long size;
    int peeked;
    char name[128], vendor[128], version[32];
    uint32_t *img;      /* cover or icon, ARGB */
    int iw, ih;
} BGame;

/* 1 = continue from the save, set by the game list for the game being started */
int m7l_resume_save;

static BGame *g_games;
static int g_ngames, g_capgames;

/* ------------------------------------------------------------------ */
/* games                                                               */
/* ------------------------------------------------------------------ */
static int has_ext2(const char *p, const char *e)
{
    size_t lp = strlen(p), le = strlen(e);
    return lp > le && !strcasecmp(p + lp - le, e);
}

/* file name without its folder, for the duplicate check */
static const char *n_base(const char *path)
{
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}
static void add_dir(const char *dir, const char *where)
{
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        const char *n = e->d_name;
        if (n[0] == '.') continue;
        if (!has_ext2(n, ".jar") && !has_ext2(n, ".jad") && !has_ext2(n, ".zip")) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, n);
        struct stat st;
        long nsz = (!stat(path, &st)) ? (long)st.st_size : 0;
        /* (M7L) same game already listed from another place (internal +
           external folder): skip it, so no duplicates appear */
        int dup = 0;
        for (int i = 0; i < g_ngames; i++)
            if (!strcasecmp(n_base(g_games[i].path), n) && g_games[i].size == nsz) { dup = 1; break; }
        if (dup) continue;
        if (g_ngames == g_capgames) {
            g_capgames = g_capgames ? g_capgames * 2 : 64;
            g_games = realloc(g_games, g_capgames * sizeof(BGame));
        }
        BGame *g = &g_games[g_ngames];
        memset(g, 0, sizeof(*g));
        snprintf(g->path, sizeof(g->path), "%s", path);
        snprintf(g->file, sizeof(g->file), "%s", n);
        char *dot = strrchr(g->file, '.');
        if (dot) *dot = 0;
        snprintf(g->where, sizeof(g->where), "%s", where);
        g->size = nsz;
        g_ngames++;
    }
    closedir(d);
}

static int gcmp(const void *a, const void *b)
{
    const BGame *x = a, *y = b;
    int c = strcasecmp(x->file, y->file);
    if (c) return c;
    /* jar before jad before zip with the same name */
    return (int)has_ext2(x->path, ".jad") - (int)has_ext2(y->path, ".jad");
}

int m7l_verbose;    /* frequent log lines only when <games folder>/m7l_debug.on exists */
void m7l_dbg(const char *msg)
{
    FILE *f = fopen(GJ_DIR "/m7l_debug.txt", "a");
    if (f) { fprintf(f, "%s\n", msg); fclose(f); }
}

/* Games shipped inside the package (USRDIR/games) are moved to the games
 * folder on first start: same disk, so this is instant and takes no extra
 * space. A game that is already in the folder is kept (the extra copy goes). */
char m7l_app_dir[512];          /* USRDIR of the installed package, set by platform.c */
static int g_imported, g_import_dups;
static Uint32 g_import_until;

static int is_media(const char *n)
{
    return has_ext2(n, ".jar") || has_ext2(n, ".jad") || has_ext2(n, ".zip") ||
           has_ext2(n, ".png") || has_ext2(n, ".jpg") || has_ext2(n, ".jpeg");
}
static int copy_file(const char *src, const char *dst)
{
    FILE *a = fopen(src, "rb");
    if (!a) return -1;
    FILE *b = fopen(dst, "wb");
    if (!b) { fclose(a); return -1; }
    static char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) if (fwrite(buf, 1, n, b) != n) { ok = 0; break; }
    fclose(a);
    if (fclose(b) != 0) ok = 0;
    if (!ok) remove(dst);
    return ok ? 0 : -1;
}
static void import_bundled(const char *to)
{
    if (!m7l_app_dir[0]) return;
    char dir[600];
    snprintf(dir, sizeof(dir), "%s/games", m7l_app_dir);
    DIR *d = opendir(dir);
    if (!d) return;
    /* list first, then move (the folder changes while moving) */
    static char names[512][256];
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < 512)
        if (e->d_name[0] != '.' && is_media(e->d_name)) snprintf(names[n++], 256, "%s", e->d_name);
    closedir(d);
    for (int i = 0; i < n; i++) {
        char src[900], dst[900];
        struct stat st;
        snprintf(src, sizeof(src), "%s/%s", dir, names[i]);
        snprintf(dst, sizeof(dst), "%s/%s", to, names[i]);
        int game = !has_ext2(names[i], ".png") && !has_ext2(names[i], ".jpg") && !has_ext2(names[i], ".jpeg");
#ifdef M7L_PS4
        /* the package folder (/app0) is read-only: copy once, keep the original */
        if (stat(dst, &st) == 0) continue;
        if (copy_file(src, dst) != 0) continue;
#else
        if (stat(dst, &st) == 0) { remove(src); if (game) g_import_dups++; continue; }
        if (rename(src, dst) != 0) {
            if (copy_file(src, dst) != 0) continue;
            remove(src);
        }
#endif
        if (game) g_imported++;
    }
    if (g_imported || g_import_dups) {
        char msg[128];
        snprintf(msg, sizeof(msg), "import: %d new game(s), %d already there", g_imported, g_import_dups);
        m7l_dbg(msg);
        g_import_until = SDL_GetTicks() + 8000;
    }
}

static void scan(void)
{
    /* the games folder on the console's internal memory, created on first run */
    mkdir(GJ_DIR, 0777);
    import_bundled(GJ_DIR);
    /* (M7L) external media use ONE folder only: "gamejava" */
    char p[256], w[16];
#ifdef M7L_PS4
    add_dir(GJ_DIR, "PS4");
#define USB_ROOT "/mnt/usb%d"
#else
#define USB_ROOT "/dev_usb00%d"
#endif
    /* USB ports: make and read <stick>/gamejava only */
    for (int u = 0; u < 8; u++) {
        char root[64];
        snprintf(root, sizeof(root), USB_ROOT, u);
        DIR *r = opendir(root);
        if (!r) continue;
        closedir(r);
        snprintf(p, sizeof(p), "%s/gamejava", root);
        mkdir(p, 0777);
        snprintf(w, sizeof(w), "USB%d", u + 1);
        add_dir(p, w);
    }
#ifdef M7L_PS4
    /* external hard disk: /mnt/ext0../mnt/ext3, folder "gamejava" only
       (skip it if it is the internal games folder, so no duplicates) */
    for (int x = 0; x < 4; x++) {
        char root[64];
        snprintf(root, sizeof(root), "/mnt/ext%d", x);
        DIR *r = opendir(root);
        if (!r) continue;
        closedir(r);
        snprintf(p, sizeof(p), "%s/gamejava", root);
        mkdir(p, 0777);
        if (strcmp(p, GJ_DIR)) add_dir(p, "HDD");
    }
#else
    add_dir(GJ_DIR, "HDD");
    { char hp[256]; snprintf(hp, sizeof(hp), "/dev_hdd0/gamejava");
      if (strcmp(hp, GJ_DIR)) add_dir(hp, "HDD"); }
#endif
#if !defined(__PPU__) && !defined(M7L_PS4)
    add_dir("java", "PC");
#endif
    qsort(g_games, g_ngames, sizeof(BGame), gcmp);
    /* a .jad next to its .jar is the same game */
    int k = 0;
    for (int i = 0; i < g_ngames; i++) {
        if (k && has_ext2(g_games[i].path, ".jad") && !strcasecmp(g_games[k - 1].file, g_games[i].file)) continue;
        g_games[k++] = g_games[i];
    }
    g_ngames = k;
}

static void peek(BGame *g)
{
    if (g->peeked) return;
    g->peeked = 1;
    uint8_t *icon = NULL;
    int il = 0;
    vm_peek_game(g->path, g->name, sizeof(g->name), g->vendor, sizeof(g->vendor), g->version, sizeof(g->version), &icon, &il);
    /* a picture with the same name wins over the small MIDlet icon */
    static const char *ex[] = { ".png", ".jpg", ".jpeg", ".PNG", ".JPG", NULL };
    char base[512];
    snprintf(base, sizeof(base), "%s", g->path);
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    for (int i = 0; ex[i] && !g->img; i++) {
        char p[600];
        snprintf(p, sizeof(p), "%s%s", base, ex[i]);
        g->img = ui_load_img(p, &g->iw, &g->ih);
    }
    if (!g->img && icon) g->img = ui_decode(icon, il, &g->iw, &g->ih);
    free(icon);
}

/* ------------------------------------------------------------------ */
/* screens                                                             */
/* ------------------------------------------------------------------ */
static void draw_list(int sel, int top)
{
    ui_background();
    char cnt[96];
    snprintf(cnt, sizeof(cnt), T(S_NGAMES), g_ngames);
    if (g_import_until && SDL_GetTicks() < g_import_until && g_imported) {
        char nw[64];
        snprintf(nw, sizeof(nw), T(S_NEWPKG), g_imported);
        size_t l = strlen(cnt);
        snprintf(cnt + l, sizeof(cnt) - l, "  \xE2\x80\xA2  %s", nw);
    }
    ui_header(cnt);
    if (!g_ngames) {
        ui_rrect(190, 170, 900, 380, 22, TH->panel, 235);
        ui_text(2, T(S_NOGAMES), CW / 2, 200, TH->t1, 1, 0);
        ui_text(0, T(S_PUTGAMES), CW / 2, 284, TH->t2, 1, 860);
        ui_text(1, GJ_DIR, CW / 2, 336, TH->accent2, 1, 0);
        ui_text(1, T(S_USB_HINT), CW / 2, 384, TH->accent2, 1, 0);
        ui_text(3, T(S_COVERNOTE), CW / 2, 450, TH->t3, 1, 860);
        ui_footer(T(S_HINT_EMPTY));
        return;
    }
    /* list */
    int lx = 48, ly = 116, lw = 720, rows = 11, rh = 46;
    ui_rrect(lx - 8, ly - 10, lw + 16, rows * rh + 20, 18, TH->panel, 220);
    for (int r = 0; r < rows; r++) {
        int i = top + r;
        if (i >= g_ngames) break;
        int y = ly + r * rh;
        BGame *g = &g_games[i];
        if (i == sel) ui_rrect(lx, y, lw, rh - 4, 12, TH->accent, 255);
        else if (r & 1) ui_fill(lx, y, lw, rh - 4, TH->t1, 6);
        const char *nm = g->peeked && g->name[0] ? g->name : g->file;
        ui_text(0, nm, lx + 18, y + 8, i == sel ? TH->sel_text : TH->t2, 0, lw - 120);
        ui_text(3, g->where, lx + lw - 16, y + 11, i == sel ? TH->sel_text : TH->t4, 2, 0);
    }
    if (g_ngames > rows) {
        int th = rows * rh, bh = th * rows / g_ngames;
        if (bh < 24) bh = 24;
        int by = ly + (th - bh) * top / (g_ngames - rows);
        ui_fill(lx + lw + 2, ly, 3, th, TH->t1, 25);
        ui_fill(lx + lw + 2, by, 3, bh, TH->accent, 255);
    }
    /* details */
    BGame *g = &g_games[sel];
    int px = 808, py = 106, pw = 424;
    ui_rrect(px, py, pw, 340, 20, TH->panel, 230);
    if (g->img) {
        float sc = SDL_min(380.0f / g->iw, 300.0f / g->ih);
        if (g->iw < 100 && sc > 4) sc = (float)(int)sc;    /* small icons: whole steps */
        int w = (int)(g->iw * sc), h = (int)(g->ih * sc);
        ui_blit(g->img, g->iw, g->ih, px + pw / 2 - w / 2, py + 170 - h / 2, w, h);
    } else {
        ui_rrect(px + pw / 2 - 70, py + 100, 140, 140, 26, TH->accent, 120);
        ui_text(2, "J", px + pw / 2, py + 140, TH->t1, 1, 0);
    }
    int ty = py + 360, rtl = UI_AR;
    int tx = rtl ? px + pw - 4 : px + 4, al = rtl ? 2 : 0;
    ui_text(1, g->name[0] ? g->name : g->file, px + 4, ty, TH->t1, 0, pw - 8);
    ty += 40;
    char line[400];
    if (g->vendor[0]) { snprintf(line, sizeof(line), "%s  %s", T(S_VENDOR), g->vendor); ui_text(3, line, tx, ty, TH->t2, al, pw - 8); ty += 28; }
    if (g->version[0]) { snprintf(line, sizeof(line), "%s  %s", T(S_VERSION), g->version); ui_text(3, line, tx, ty, TH->t2, al, pw - 8); ty += 28; }
    snprintf(line, sizeof(line), "%s  %s  (%ld KB)", T(S_FILE), strrchr(g->path, '/') + 1, g->size / 1024);
    ui_text(3, line, tx, ty, TH->t3, al, pw - 8);
    ty += 28;
    snprintf(line, sizeof(line), "%d / %d", sel + 1, g_ngames);
    ui_text(3, line, rtl ? px + 4 : px + pw - 4, ty, TH->t4, rtl ? 0 : 2, 0);
    ui_footer(T(S_HINT_LIST));
}

static void draw_about(void)
{
    ui_background();
    ui_header(T(S_ABOUT));
    ui_rrect(240, 118, 800, 520, 24, TH->panel, 235);
    if (g_icon) ui_blit(g_icon, g_icon_w, g_icon_h, CW / 2 - 175, 140, 150, 150);
    if (g_logo) ui_blit(g_logo, g_logo_w, g_logo_h, CW / 2 + 25, 140, 150, 150);
    ui_text(2, "Game Java  " APP_VERSION, CW / 2, 304, TH->t1, 1, 0);
    ui_text(3, T(S_ABOUT_LINE), CW / 2, 356, TH->accent2, 1, 0);
    if (g_credits) {
        if (g_ui.theme == UI_NTHEMES - 1) ui_rrect(CW / 2 - g_cred_w / 2 - 14, 380, g_cred_w + 28, g_cred_h + 12, 14, 0x1E293B, 255);
        ui_blit(g_credits, g_cred_w, g_cred_h, CW / 2 - g_cred_w / 2, 386, g_cred_w, g_cred_h);
    }
    ui_footer(T(S_BACK_HINT));
}

/* settings: language, theme, navigation sound, game volume */
static void set_text(int i, char *b, int n)
{
    switch (i) {
    case 0: snprintf(b, n, "%s", g_ui.lang ? "\xd8\xa7\xd9\x84\xd8\xb9\xd8\xb1\xd8\xa8\xd9\x8a\xd8\xa9" : "English"); break;
    case 1: snprintf(b, n, "%s", UI_AR ? g_themes[g_ui.theme].name_ar : g_themes[g_ui.theme].name_en); break;
    case 2: snprintf(b, n, "%s", ui_sound_name(g_ui.sound)); break;
    default: snprintf(b, n, "%d%%", g_ui.gamevol); break;
    }
}
static void draw_settings(int sel)
{
    static const int labels[4] = { S_LANGUAGE, S_THEME, S_SOUNDS, S_GAMEVOL };
    ui_background();
    ui_header(T(S_SETTINGS));
    int rtl = UI_AR, lx = 240, lw = 800, ly = 150, rh = 70;
    ui_rrect(lx - 12, ly - 20, lw + 24, 4 * rh + 30, 22, TH->panel, 235);
    for (int i = 0; i < 4; i++) {
        int y = ly + i * rh, on = i == sel;
        if (on) ui_rrect(lx, y, lw, rh - 10, 14, TH->accent, 255);
        char v[96];
        set_text(i, v, sizeof(v));
        int vw = ui_text_w(1, v);
        int vx = rtl ? lx + 50 : lx + lw - 50 - vw;
        ui_text(1, T(labels[i]), rtl ? lx + lw - 30 : lx + 30, y + 14, on ? TH->sel_text : TH->t2, rtl ? 2 : 0, 0);
        ui_text(1, v, vx, y + 14, on ? TH->sel_text : TH->t1, 0, 0);
        if (on) {
            for (int k = 0; k < 9; k++) {
                int hh = 8 - k;
                ui_fill(vx - 26 + 4 - k, y + 30 - hh, 1, hh * 2 + 1, TH->sel_text, 255);
                ui_fill(vx + vw + 18 - 4 + k, y + 30 - hh, 1, hh * 2 + 1, TH->sel_text, 255);
            }
        }
    }
    /* theme samples */
    int sx = CW / 2 - (UI_NTHEMES * 52) / 2;
    for (int t = 0; t < UI_NTHEMES; t++) {
        int x = sx + t * 52, y = ly + 4 * rh + 40;
        if (t == g_ui.theme) ui_rrect(x - 4, y - 4, 48, 48, 12, TH->t1, 255);
        ui_rrect(x, y, 40, 40, 10, g_themes[t].bg0, 255);
        ui_rrect(x + 8, y + 8, 24, 24, 7, g_themes[t].accent, 255);
    }
    ui_footer(T(S_SET_HINT));
}
static void settings_change(int sel, int d)
{
    switch (sel) {
    case 0: g_ui.lang = !g_ui.lang; break;
    case 1: g_ui.theme = (g_ui.theme + d + UI_NTHEMES) % UI_NTHEMES; break;
    case 2: g_ui.sound = (g_ui.sound + d + UI_NSOUNDS) % UI_NSOUNDS; break;
    case 3: g_ui.gamevol += 10 * d; if (g_ui.gamevol < 0) g_ui.gamevol = 0; if (g_ui.gamevol > 100) g_ui.gamevol = 100; break;
    }
}

/* the game has a save: continue from it or start again */
static char g_ss_when[64];
static void draw_prompt(BGame *g, int sel)
{
    draw_list((int)(g - g_games), 0);
    ui_fill(0, 0, CW, CH, 0x000000, 150);
    int bw = 620, bh = 330, bx = (CW - bw) / 2, by = (CH - bh) / 2;
    ui_rrect(bx, by, bw, bh, 24, TH->panel, 255);
    ui_fill(bx + 30, by + 74, bw - 60, 2, TH->accent, 255);
    ui_text(1, g->name[0] ? g->name : g->file, CW / 2, by + 26, TH->t1, 1, bw - 40);
    ui_text(3, T(S_CONT_TITLE), CW / 2, by + 92, TH->t3, 1, 0);
    static const int opts[2] = { S_CONTINUE, S_NEWGAME };
    for (int i = 0; i < 2; i++) {
        int y = by + 134 + i * 64;
        if (i == sel) ui_rrect(bx + 40, y, bw - 80, 52, 14, TH->accent, 255);
        ui_text(1, T(opts[i]), CW / 2, y + 11, i == sel ? TH->sel_text : TH->t2, 1, 0);
    }
    if (g_ss_when[0]) {
        char l[128];
        snprintf(l, sizeof(l), T(S_SAVED_AT), g_ss_when);
        ui_text(3, l, CW / 2, by + bh - 40, TH->t3, 1, 0);
    }
    ui_footer(T(S_CONT_HINT));
}


/* returns the chosen game path, or NULL to quit */
const char *browser_run(SDL_Renderer *ren)
{
    ui_init();
    m7l_dbg("browser: ready");
    {
        /* "restart game" in the game menu: start it again at once */
        static char again[512];
        FILE *f = fopen(GJ_DIR "/m7l_relaunch.txt", "rb");
        if (f) {
            int ok = fgets(again, sizeof(again), f) != NULL;
            char mode[32] = "";
            if (ok && !fgets(mode, sizeof(mode), f)) mode[0] = 0;
            fclose(f);
            m7l_resume_save = !strncmp(mode, "resume", 6);
            remove(GJ_DIR "/m7l_relaunch.txt");
            size_t l = strlen(again);
            while (l && (again[l - 1] == '\n' || again[l - 1] == '\r')) again[--l] = 0;
            struct stat st;
            if (ok && l && stat(again, &st) == 0) { m7l_dbg(m7l_resume_save ? "browser: load save" : "browser: restart game"); return again; }
            m7l_resume_save = 0;
        }
    }
    scan();
    {
        char m[64];
        snprintf(m, sizeof(m), "browser: scanned, %d games", g_ngames);
        m7l_dbg(m);
    }
    enum { SC_LIST, SC_ABOUT, SC_SETTINGS, SC_PROMPT };
    int sel = 0, top = 0, screen = SC_LIST, dirty = 1, ssel = 0, psel = 0;
    unsigned prev = ui_pad();
    Uint32 held_t = 0, rep_t = 0;
    static char chosen[512];
    const char *script = getenv("M7L_BROWSER_SCRIPT"), *shot = getenv("M7L_SHOT");
    int sp = 0, frames = 0;
    static int beat;
    int need_present = 1;
    UiSettings before = g_ui;
    for (;;) {
        SDL_PumpEvents();
        beat++;
        if (m7l_verbose && beat % 300 == 0) m7l_dbg("browser loop alive");
        unsigned b = ui_pad(), p = b & ~prev;
#if !defined(__PPU__) && !defined(M7L_PS4)
        if (script) {
            p = 0;
            if (++frames % 10 == 0) {
                char c = script[sp];
                if (!c) {
                    if (shot) {
                        SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(g_cv, CW, CH, 32, CW * 4, SDL_PIXELFORMAT_ARGB8888);
                        SDL_SaveBMP(sf, shot);
                        SDL_FreeSurface(sf);
                    }
                    return NULL;
                }
                sp++;
                p = c == 'D' ? BD : c == 'U' ? BU : c == 'L' ? BL : c == 'R' ? BR : c == 'x' ? BX : c == 't' ? BT : c == 'o' ? BO :
                    c == 's' ? BSQ : c == '1' ? BR1 : 0;
                if (c == 'x' && screen == SC_LIST) p = 0;    /* never launch from the script */
            }
        }
#endif
        Uint32 now = SDL_GetTicks();
        /* auto repeat for the d-pad */
        if (b & (BU | BD | BL | BR)) {
            if (!held_t) held_t = now;
            else if (now - held_t > 380 && now - rep_t > 70) { p |= b & (BU | BD | BL | BR); rep_t = now; }
        } else held_t = 0;
        prev = b;
        if (ui_quit) { m7l_dbg("browser: xmb quit"); return NULL; }
        if (screen == SC_ABOUT) {
            if (p & (BO | BT | BX)) { screen = SC_LIST; dirty = 1; ui_sound(UI_SND_BACK); }
        } else if (screen == SC_SETTINGS) {
            int old = ssel;
            if (p & BD) ssel = (ssel + 1) % 4;
            if (p & BU) ssel = (ssel + 3) % 4;
            if (ssel != old) { ui_sound(UI_SND_MOVE); dirty = 1; }
            if (p & (BL | BR | BX)) {
                settings_change(ssel, (p & BL) ? -1 : 1);
                ui_sound(ssel == 2 ? UI_SND_OK : UI_SND_CHANGE);
                dirty = 1;
            }
            if (p & (BO | BSQ)) {
                if (memcmp(&before, &g_ui, sizeof(g_ui))) { ui_settings_save(); before = g_ui; }
                screen = SC_LIST;
                dirty = 1;
                ui_sound(UI_SND_BACK);
            }
        } else if (screen == SC_PROMPT) {
            if (p & (BU | BD)) { psel = !psel; ui_sound(UI_SND_MOVE); dirty = 1; }
            if (p & BO) { screen = SC_LIST; dirty = 1; ui_sound(UI_SND_BACK); }
            if (p & BX) {
                ui_sound(UI_SND_OK);
                m7l_resume_save = psel == 0;
                snprintf(chosen, sizeof(chosen), "%s", g_games[sel].path);
                m7l_dbg(chosen);
                m7l_dbg(m7l_resume_save ? "browser: continue from save" : "browser: new game");
                return chosen;
            }
        } else {
            int old = sel;
            if (p & BD) sel++;
            if (p & BU) sel--;
            if (p & BR1) sel += 11;
            if (p & BL1) sel -= 11;
            if (sel >= g_ngames) sel = (p & (BR1)) ? g_ngames - 1 : 0;
            if (sel < 0) sel = (p & BL1) ? 0 : g_ngames - 1;
            if (g_ngames == 0) sel = 0;
            if (sel < top) top = sel;
            if (sel >= top + 11) top = sel - 10;
            if (sel != old) { dirty = 1; ui_sound(UI_SND_MOVE); }
            if (p & BT) { screen = SC_ABOUT; dirty = 1; ui_sound(UI_SND_OK); }
            if (p & BSQ) { screen = SC_SETTINGS; ssel = 0; dirty = 1; ui_sound(UI_SND_OK); }
            if (p & BO) { m7l_dbg("browser: circle pressed"); ui_sound(UI_SND_BACK); SDL_Delay(150); return NULL; }
            if ((p & BX) && g_ngames) {
                ui_sound(UI_SND_OK);
                m7l_resume_save = 0;
                if (gm_savestates && ss_exists(g_games[sel].path, g_ss_when, sizeof(g_ss_when))) {
                    screen = SC_PROMPT;
                    psel = 0;
                    dirty = 1;
                } else {
                    snprintf(chosen, sizeof(chosen), "%s", g_games[sel].path);
                    m7l_dbg(chosen);
                    SDL_Delay(120);
                    return chosen;
                }
            }
        }
        if (g_ngames && !g_games[sel].peeked) { peek(&g_games[sel]); dirty = 1; }
        /* fill in names of the visible rows in the background */
        for (int i = top; i < top + 11 && i < g_ngames; i++) if (!g_games[i].peeked) { peek(&g_games[i]); dirty = 1; break; }
        if (dirty) {
            if (screen == SC_ABOUT) draw_about();
            else if (screen == SC_SETTINGS) draw_settings(ssel);
            else if (screen == SC_PROMPT) draw_prompt(&g_games[sel], psel);
            else draw_list(sel, top);
            dirty = 0;
            need_present = 1;
        }
        /* draw only when something changed (plus a slow refresh), not 60 times a second */
        if (need_present || beat % 60 == 0) {
            ui_present(ren);
            need_present = 0;
        }
        SDL_Delay(25);
    }
}
