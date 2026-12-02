/*
 * Game Java - menu toolkit (see ui.h).
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <SDL.h>
#include "stb_image.h"
#include "ui.h"
#include "../ps3/uifont.h"
#include "../ps3/credits_png.h"
#include "../ps3/team_logo.h"
#include "../ps3/app_icon.h"

uint32_t *g_cv;
uint32_t *g_logo, *g_credits, *g_icon;
int g_logo_w, g_logo_h, g_cred_w, g_cred_h, g_icon_w, g_icon_h;
UiSettings g_ui = { 0, 0, 1, 100 };
void m7l_dbg(const char *msg);

/* ------------------------------------------------------------------ */
/* themes                                                              */
/* ------------------------------------------------------------------ */
const UiTheme g_themes[UI_NTHEMES] = {
    { "Ocean", "\xd9\x85\xd8\xad\xd9\x8a\xd8\xb7", 0x0E224E, 0x0A142C, 0x2F7BF5, 0x9EC3FF, 0x0B1430, 0x050A18, 0x2A3B5E, 0xFFFFFF, 0xD5DCEA, 0x8C99B5, 0x6B7895, 0xFFFFFF },
    { "Royal purple", "\xd8\xa8\xd9\x86\xd9\x81\xd8\xb3\xd8\xac\xd9\x8a \xd9\x85\xd9\x84\xd9\x83\xd9\x8a", 0x2A1450, 0x120A24, 0x8B5CF6, 0xC4B5FD, 0x1A0F33, 0x0C0618, 0x3D2A66, 0xFFFFFF, 0xE2DCF0, 0x9C8FB8, 0x76699A, 0xFFFFFF },
    { "Emerald", "\xd8\xb2\xd9\x85\xd8\xb1\xd8\xaf\xd9\x8a", 0x0B3A2E, 0x06201A, 0x10B981, 0x86EFC0, 0x0A2A22, 0x04140F, 0x1E5546, 0xFFFFFF, 0xD6EDE5, 0x8BB3A6, 0x668C80, 0xFFFFFF },
    { "Crimson", "\xd9\x82\xd8\xb1\xd9\x85\xd8\xb2\xd9\x8a", 0x46141C, 0x22090E, 0xE5484D, 0xFCA5A5, 0x300D13, 0x16050A, 0x5E2630, 0xFFFFFF, 0xF0DADC, 0xB88D93, 0x8F6970, 0xFFFFFF },
    { "Sunset", "\xd8\xba\xd8\xb1\xd9\x88\xd8\xa8", 0x4A2410, 0x221006, 0xF97316, 0xFDBA74, 0x33190B, 0x170A04, 0x63371C, 0xFFFFFF, 0xF3E1D4, 0xBD9A82, 0x92765F, 0xFFFFFF },
    { "Gold", "\xd8\xb0\xd9\x87\xd8\xa8\xd9\x8a", 0x3A3010, 0x1A1606, 0xCA9A0A, 0xFDE68A, 0x2A230B, 0x131004, 0x5A4C1C, 0xFFFFFF, 0xEFE8D2, 0xB5A980, 0x8C835F, 0xFFFFFF },
    { "Sakura", "\xd9\x88\xd8\xb1\xd8\xaf\xd9\x8a", 0x47163A, 0x220A1B, 0xEC4899, 0xF9A8D4, 0x320F28, 0x170612, 0x612650, 0xFFFFFF, 0xF2DAE9, 0xBA8BAA, 0x916883, 0xFFFFFF },
    { "Aqua", "\xd9\x81\xd9\x8a\xd8\xb1\xd9\x88\xd8\xb2\xd9\x8a", 0x0B3A48, 0x061D24, 0x06B6D4, 0x67E8F9, 0x0A2A34, 0x041318, 0x1C5566, 0xFFFFFF, 0xD5ECF1, 0x89B0BA, 0x658C96, 0xFFFFFF },
    { "Graphite", "\xd8\xb1\xd9\x85\xd8\xa7\xd8\xaf\xd9\x8a", 0x2E3238, 0x15171A, 0x64748B, 0xCBD5E1, 0x22252A, 0x0E1012, 0x454A52, 0xFFFFFF, 0xE2E5EA, 0xA0A6B0, 0x7A808A, 0xFFFFFF },
    { "Forest", "\xd8\xba\xd8\xa7\xd8\xa8\xd8\xa9", 0x1E3A14, 0x0E1C09, 0x65A30D, 0xBEF264, 0x16290F, 0x0A1306, 0x355226, 0xFFFFFF, 0xE0EBD6, 0xA0B38B, 0x7A8C66, 0xFFFFFF },
    { "PlayStation", "\xd8\xa8\xd9\x84\xd8\xa7\xd9\x8a\xd8\xb3\xd8\xaa\xd9\x8a\xd8\xb4\xd9\x86", 0x00306E, 0x000A1F, 0x0070D1, 0x7FC4FF, 0x001A40, 0x00081A, 0x1A4C8A, 0xFFFFFF, 0xD8E6F5, 0x8FA6C4, 0x6A7FA0, 0xFFFFFF },
    { "Snow (light)", "\xd8\xab\xd9\x84\xd8\xac\xd9\x8a (\xd9\x81\xd8\xa7\xd8\xaa\xd8\xad)", 0xF1F4F9, 0xD9E0EA, 0x2563EB, 0x2563EB, 0xFFFFFF, 0xFFFFFF, 0xC5CFDD, 0x0F172A, 0x1E293B, 0x475569, 0x64748B, 0xFFFFFF },
};

/* ------------------------------------------------------------------ */
/* strings                                                             */
/* ------------------------------------------------------------------ */
#ifdef M7L_PS4
#define AR_PLATFORM "\xd8\xa8\xd9\x84\xd8\xa7\xd9\x8a\xd8\xb3\xd8\xaa\xd9\x8a\xd8\xb4\xd9\x86 4"
#define MENU_KEY_EN "Touch pad: game menu"
#define MENU_KEY_AR "\xd9\x84\xd9\x88\xd8\xad\xd8\xa9 \xd8\xa7\xd9\x84\xd9\x84\xd9\x85\xd8\xb3: \xd9\x82\xd8\xa7\xd8\xa6\xd9\x85\xd8\xa9 \xd8\xa7\xd9\x84\xd9\x84\xd8\xb9\xd8\xa8\xd8\xa9"
#else
#define AR_PLATFORM "\xd8\xa8\xd9\x84\xd8\xa7\xd9\x8a\xd8\xb3\xd8\xaa\xd9\x8a\xd8\xb4\xd9\x86 3"
#define MENU_KEY_EN "SELECT + START: game menu"
#define MENU_KEY_AR "SELECT + START: \xd9\x82\xd8\xa7\xd8\xa6\xd9\x85\xd8\xa9 \xd8\xa7\xd9\x84\xd9\x84\xd8\xb9\xd8\xa8\xd8\xa9"
#endif
#include "ui_strings.h"

const char *T(int id)
{
    if (id < 0 || id >= S_COUNT) return "";
    const char *s = g_ui.lang == 1 ? g_str_ar[id] : g_str_en[id];
    return s ? s : g_str_en[id];
}

/* ------------------------------------------------------------------ */
/* settings                                                            */
/* ------------------------------------------------------------------ */
void ui_settings_load(void)
{
    FILE *f = fopen(GJ_DIR "/m7l_settings.cfg", "rb");
    if (!f) return;
    char line[96];
    int v;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "lang=ar", 7)) g_ui.lang = 1;
        else if (!strncmp(line, "lang=en", 7)) g_ui.lang = 0;
        else if (sscanf(line, "theme=%d", &v) == 1 && v >= 0 && v < UI_NTHEMES) g_ui.theme = v;
        else if (sscanf(line, "sound=%d", &v) == 1 && v >= 0 && v < UI_NSOUNDS) g_ui.sound = v;
        else if (sscanf(line, "gamevol=%d", &v) == 1 && v >= 0 && v <= 100) g_ui.gamevol = v;
    }
    fclose(f);
}

void ui_settings_save(void)
{
    FILE *f = fopen(GJ_DIR "/m7l_settings.cfg", "wb");
    if (!f) return;
    fprintf(f, "lang=%s\ntheme=%d\nsound=%d\ngamevol=%d\n", g_ui.lang ? "ar" : "en", g_ui.theme, g_ui.sound, g_ui.gamevol);
    fclose(f);
}

/* ------------------------------------------------------------------ */
/* drawing                                                             */
/* ------------------------------------------------------------------ */
uint32_t ui_blend(uint32_t d, uint32_t s, int a)
{
    if (a >= 255) return s | 0xFF000000;
    if (a <= 0) return d;
    int ia = 255 - a;
    uint32_t rb = (((s & 0xFF00FF) * a + (d & 0xFF00FF) * ia) >> 8) & 0xFF00FF;
    uint32_t g = (((s & 0x00FF00) * a + (d & 0x00FF00) * ia) >> 8) & 0x00FF00;
    return 0xFF000000 | rb | g;
}

void ui_fill(int x, int y, int w, int h, uint32_t c, int a)
{
    int x1 = x + w, y1 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > CW) x1 = CW;
    if (y1 > CH) y1 = CH;
    if (a >= 255) {
        uint32_t v = c | 0xFF000000;
        for (int j = y; j < y1; j++) for (int i = x; i < x1; i++) g_cv[j * CW + i] = v;
        return;
    }
    for (int j = y; j < y1; j++) for (int i = x; i < x1; i++) g_cv[j * CW + i] = ui_blend(g_cv[j * CW + i], c, a);
}

void ui_rrect(int x, int y, int w, int h, int r, uint32_t c, int a)
{
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++) {
        int inset = 0;
        int dy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
        if (dy) {
            float fx = r - sqrtf((float)(r * r - dy * dy));
            inset = (int)(fx + 0.5f);
        }
        ui_fill(x + inset, y + j, w - 2 * inset, 1, c, a);
    }
}

static void plot(int x, int y, uint32_t col, int a)
{
    if (x >= 0 && y >= 0 && x < CW && y < CH) g_cv[y * CW + x] = ui_blend(g_cv[y * CW + x], col, a);
}

/* UTF-8 -> code point */
static unsigned u8next(const unsigned char **pp)
{
    const unsigned char *p = *pp;
    unsigned c = *p++;
    if (c >= 0xE0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
    else if (c >= 0xC0 && (p[0] & 0xC0) == 0x80) { c = ((c & 0x1F) << 6) | (p[0] & 0x3F); p++; }
    *pp = p;
    return c;
}

/* PlayStation button symbols and the bullet are drawn, not taken from the font */
static int sym_kind(unsigned c)
{
    switch (c) { case 0x2715: return 1; case 0x25B3: return 2; case 0x25CB: return 3; case 0x25A1: return 4; case 0x2022: return 5; }
    return 0;
}
static int sym_adv(int f, int k) { int h = g_uif[f].ascent; return k == 5 ? h * 2 / 3 : h + h / 3; }

static void draw_sym(int f, int k, int x, int y)
{
    const UIFont *F = &g_uif[f];
    int s = F->ascent, cx = x + sym_adv(f, k) / 2, cy = y + F->ascent - s / 2 - 1;
    float r = s * 0.48f, th = s / 9.0f + 1.0f;
    static const uint32_t cols[] = { 0, 0x7FA9FF, 0x40E0B0, 0xFF6F7F, 0xF29BD6, 0xFFFFFF };
    uint32_t col = cols[k];
    if (k == 5) {
        for (int j = -s; j <= s; j++) for (int i = -s; i <= s; i++) {
            float d = sqrtf((float)(i * i + j * j)) - s * 0.16f;
            if (d < 1) plot(cx + i, cy + j, TH->t3, d <= 0 ? 255 : (int)((1 - d) * 255));
        }
        return;
    }
    if (g_ui.theme == UI_NTHEMES - 1) {     /* light theme: darker symbols */
        static const uint32_t dark[] = { 0, 0x2F5FD0, 0x0E9F74, 0xD0304A, 0xB0409A };
        col = dark[k];
    }
    for (int j = -s; j <= s; j++) for (int i = -s; i <= s; i++) {
        float px = (float)i, py = (float)j, d = 99;
        if (k == 1) {           /* cross */
            float a = fabsf(px - py) / 1.4142f, b = fabsf(px + py) / 1.4142f;
            float m = fmaxf(fabsf(px), fabsf(py));
            if (m <= r * 0.75f) d = fminf(a, b) - th / 2;
        } else if (k == 3) {    /* circle */
            d = fabsf(sqrtf(px * px + py * py) - r * 0.78f) - th / 2;
        } else if (k == 4) {    /* square */
            float q = r * 0.7f;
            d = fabsf(fmaxf(fabsf(px), fabsf(py)) - q) - th / 2;
        } else if (k == 2) {    /* triangle */
            float h = r * 0.85f;
            float ax = 0, ay = -h, bx = -h * 1.05f, by = h * 0.7f, ccx = h * 1.05f, ccy = h * 0.7f;
            float e[3][4] = { { ax, ay, bx, by }, { bx, by, ccx, ccy }, { ccx, ccy, ax, ay } };
            for (int n = 0; n < 3; n++) {
                float vx = e[n][2] - e[n][0], vy = e[n][3] - e[n][1], wx = px - e[n][0], wy = py - e[n][1];
                float t = (wx * vx + wy * vy) / (vx * vx + vy * vy);
                if (t < 0) t = 0;
                if (t > 1) t = 1;
                float dx = wx - vx * t, dy = wy - vy * t;
                d = fminf(d, sqrtf(dx * dx + dy * dy) - th / 2);
            }
        }
        if (d < 1) plot(cx + i, cy + j, col, d <= 0 ? 255 : (int)((1 - d) * 255));
    }
}

/* ---- Arabic: letter forms (presentation forms B) and right-to-left order ---- */
static const uint16_t AR_FORM[42] = {
    0xFE80, 0xFE81, 0xFE83, 0xFE85, 0xFE87, 0xFE89, 0xFE8D, 0xFE8F, 0xFE93, 0xFE95,     /* 0621-062A */
    0xFE99, 0xFE9D, 0xFEA1, 0xFEA5, 0xFEA9, 0xFEAB, 0xFEAD, 0xFEAF, 0xFEB1, 0xFEB5,     /* 062B-0634 */
    0xFEB9, 0xFEBD, 0xFEC1, 0xFEC5, 0xFEC9, 0xFECD, 0, 0, 0, 0, 0,                      /* 0635-063F */
    0x0640, 0xFED1, 0xFED5, 0xFED9, 0xFEDD, 0xFEE1, 0xFEE5, 0xFEE9, 0xFEED, 0xFEEF, 0xFEF1  /* 0640-064A */
};
/* 0 = does not join, 1 = joins only to the letter before it, 2 = joins on both sides */
static int ar_join(unsigned c)
{
    if (c < 0x0621 || c > 0x064A || !AR_FORM[c - 0x0621]) return 0;
    switch (c) {
    case 0x0621: return 0;
    case 0x0622: case 0x0623: case 0x0624: case 0x0625: case 0x0627: case 0x0629:
    case 0x062F: case 0x0630: case 0x0631: case 0x0632: case 0x0648: case 0x0649: return 1;
    }
    return 2;
}
static int is_rtl(unsigned c) { return (c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFEFF); }
static int is_ltr(unsigned c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c <= 0x24F);
}
static unsigned mirror(unsigned c)
{
    switch (c) { case '(': return ')'; case ')': return '('; case '[': return ']'; case ']': return '[';
                 case '<': return '>'; case '>': return '<'; case '{': return '}'; case '}': return '{'; }
    return c;
}

/* UTF-8 text -> code points in the order they are drawn (left to right) */
static int layout(const char *s, unsigned *out, int max)
{
    unsigned cp[600];
    int n = 0, rtl = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && n < 600;) {
        unsigned c = u8next(&p);
        if (c >= 0x064B && c <= 0x0652) continue;           /* vowel marks: not drawn */
        if (is_rtl(c)) rtl = 1;
        cp[n++] = c;
    }
    if (!rtl) {
        if (n > max) n = max;
        memcpy(out, cp, n * sizeof(unsigned));
        return n;
    }
    /* letter forms */
    unsigned sh[600];
    int m = 0;
    for (int i = 0; i < n; i++) {
        unsigned c = cp[i];
        int prevj = i > 0 && ar_join(cp[i - 1]) == 2;
        if (c == 0x0644 && i + 1 < n && (cp[i + 1] == 0x0622 || cp[i + 1] == 0x0623 || cp[i + 1] == 0x0625 || cp[i + 1] == 0x0627)) {
            unsigned b = cp[i + 1] == 0x0622 ? 0xFEF5 : cp[i + 1] == 0x0623 ? 0xFEF7 : cp[i + 1] == 0x0625 ? 0xFEF9 : 0xFEFB;
            sh[m++] = b + (prevj ? 1 : 0);
            i++;
            continue;
        }
        int j = ar_join(c);
        if (c == 0x0621) { sh[m++] = 0xFE80; continue; }
        if (!j) { sh[m++] = c; continue; }
        if (c == 0x0640) { sh[m++] = c; continue; }
        unsigned b = AR_FORM[c - 0x0621];
        int nextj = j == 2 && i + 1 < n && ar_join(cp[i + 1]) >= 1;
        if (j == 1) sh[m++] = b + (prevj ? 1 : 0);
        else sh[m++] = b + (prevj && nextj ? 3 : prevj ? 1 : nextj ? 2 : 0);
    }
    /* direction of every character: 1 = right-to-left, 0 = left-to-right */
    unsigned char dir[600];
    for (int i = 0; i < m; i++) dir[i] = is_rtl(sh[i]) ? 1 : is_ltr(sh[i]) ? 0 : 2;
    /* brackets around left-to-right text stay with it: "(488 KB)" */
    for (int i = 0; i < m; i++) {
        if (sh[i] != '(' && sh[i] != '[') continue;
        unsigned close = sh[i] == '(' ? ')' : ']';
        int j = i + 1, hl = 0, hr = 0;
        while (j < m && sh[j] != close) { if (dir[j] == 0) hl = 1; if (dir[j] == 1) hr = 1; j++; }
        if (j < m && hl && !hr) dir[i] = dir[j] = 0;
    }
    for (int i = 0; i < m; i++) {
        if (dir[i] != 2) continue;
        if (sh[i] == '%' && i > 0 && sh[i - 1] >= '0' && sh[i - 1] <= '9') { dir[i] = 0; continue; }
        int k = i;
        while (k < m && dir[k] == 2) k++;
        int before = i > 0 ? dir[i - 1] : 1, after = k < m ? dir[k] : 1;
        int d = (before == 0 && after == 0) ? 0 : 1;
        for (int q = i; q < k; q++) dir[q] = d;
        i = k - 1;
    }
    /* reverse everything, then put the left-to-right runs back in order */
    if (m > max) m = max;
    unsigned char rd[600];
    for (int i = 0; i < m; i++) {
        unsigned c = sh[m - 1 - i];
        out[i] = dir[m - 1 - i] ? mirror(c) : c;
        rd[i] = dir[m - 1 - i];
    }
    for (int i = 0; i < m;) {
        if (rd[i]) { i++; continue; }
        int k = i;
        while (k < m && !rd[k]) k++;
        for (int a = i, b = k - 1; a < b; a++, b--) { unsigned t = out[a]; out[a] = out[b]; out[b] = t; }
        i = k;
    }
    return m;
}

static const int32_t *glyph(const UIFont *F, unsigned c)
{
    if (c >= 32 && c <= 255) return F->glyph[c - 32];
    int lo = 0, hi = UF_NEXTRA - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (uf_extra_cp[mid] == c) return F->glyph[224 + mid];
        if (uf_extra_cp[mid] < c) lo = mid + 1; else hi = mid - 1;
    }
    return F->glyph['?' - 32];
}

int ui_font_h(int f) { return g_uif[f].height; }

static int cps_w(int f, const unsigned *cp, int n)
{
    int w = 0;
    for (int i = 0; i < n; i++) {
        int k = sym_kind(cp[i]);
        w += k ? sym_adv(f, k) : glyph(&g_uif[f], cp[i])[0];
    }
    return w;
}

int ui_text_w(int f, const char *s)
{
    unsigned cp[600];
    int n = layout(s, cp, 600);
    return cps_w(f, cp, n);
}

int ui_text(int f, const char *s, int x, int y, uint32_t col, int align, int maxw)
{
    const UIFont *F = &g_uif[f];
    char buf[700];
    snprintf(buf, sizeof(buf), "%s", s);
    if (maxw > 0 && ui_text_w(f, buf) > maxw) {
        char base[700];
        snprintf(base, sizeof(base), "%s", buf);
        size_t n = strlen(base);
        do {
            if (!n) break;
            n--;
            while (n > 0 && ((unsigned char)base[n] & 0xC0) == 0x80) n--;
            base[n] = 0;
            snprintf(buf, sizeof(buf), "%.690s...", base);
        } while (ui_text_w(f, buf) > maxw);
    }
    unsigned cp[600];
    int n = layout(buf, cp, 600);
    int w = cps_w(f, cp, n);
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    for (int i = 0; i < n; i++) {
        unsigned c = cp[i];
        int k = sym_kind(c);
        if (k) { draw_sym(f, k, x, y); x += sym_adv(f, k); continue; }
        const int32_t *g = glyph(F, c);
        int adv = g[0], bx = g[2], bw = g[3];
        const uint8_t *al = F->data + g[1];
        for (int j = 0; j < F->height; j++) {
            int py = y + j;
            if (py < 0 || py >= CH) continue;
            for (int q = 0; q < bw; q++) {
                int px = x + bx + q;
                if (px < 0 || px >= CW || !al[j * bw + q]) continue;
                g_cv[py * CW + px] = ui_blend(g_cv[py * CW + px], col, al[j * bw + q]);
            }
        }
        x += adv;
    }
    return w;
}

/* scaled blit (bilinear), alpha from the image */
void ui_blit(const uint32_t *img, int iw, int ih, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if (py < 0 || py >= CH) continue;
        float sy = (j + 0.5f) * ih / h - 0.5f;
        int y0 = (int)sy;
        if (y0 < 0) y0 = 0;
        int y1 = y0 + 1 < ih ? y0 + 1 : ih - 1;
        float fy = sy - y0;
        if (fy < 0) fy = 0;
        for (int i = 0; i < w; i++) {
            int px = x + i;
            if (px < 0 || px >= CW) continue;
            float sx = (i + 0.5f) * iw / w - 0.5f;
            int x0 = (int)sx;
            if (x0 < 0) x0 = 0;
            int x1 = x0 + 1 < iw ? x0 + 1 : iw - 1;
            float fx = sx - x0;
            if (fx < 0) fx = 0;
            uint32_t p[4] = { img[y0 * iw + x0], img[y0 * iw + x1], img[y1 * iw + x0], img[y1 * iw + x1] };
            float wt[4] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy };
            float c[4] = { 0, 0, 0, 0 };
            for (int k = 0; k < 4; k++) {
                float a = (p[k] >> 24) / 255.0f * wt[k];
                c[0] += a;
                c[1] += ((p[k] >> 16) & 255) * a;
                c[2] += ((p[k] >> 8) & 255) * a;
                c[3] += (p[k] & 255) * a;
            }
            if (c[0] <= 0.001f) continue;
            uint32_t col = ((uint32_t)(c[1] / c[0]) << 16) | ((uint32_t)(c[2] / c[0]) << 8) | (uint32_t)(c[3] / c[0]);
            g_cv[py * CW + px] = ui_blend(g_cv[py * CW + px], col, (int)(c[0] * 255));
        }
    }
}

/* opaque picture (game screen) into a box of the canvas */
void ui_blit_nearest(const uint32_t *img, int iw, int ih, int stride, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if (py < 0 || py >= CH) continue;
        const uint32_t *r = img + (size_t)(j * ih / h) * stride;
        for (int i = 0; i < w; i++) {
            int px = x + i;
            if (px < 0 || px >= CW) continue;
            g_cv[py * CW + px] = r[i * iw / w] | 0xFF000000;
        }
    }
}

uint32_t *ui_decode(const uint8_t *d, int len, int *w, int *h)
{
    int n;
    uint8_t *px = stbi_load_from_memory(d, len, w, h, &n, 4);
    if (!px) return NULL;
    uint32_t *o = malloc((size_t)*w * *h * 4);
    for (int i = 0; i < *w * *h; i++)
        o[i] = ((uint32_t)px[i * 4 + 3] << 24) | (px[i * 4] << 16) | (px[i * 4 + 1] << 8) | px[i * 4 + 2];
    stbi_image_free(px);
    return o;
}

uint32_t *ui_load_img(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 8 * 1024 * 1024) { fclose(f); return NULL; }
    uint8_t *d = malloc(n);
    uint32_t *r = NULL;
    if (fread(d, 1, n, f) == (size_t)n) r = ui_decode(d, (int)n, w, h);
    fclose(f);
    free(d);
    return r;
}

/* background: theme gradient with a soft glow (kept, it is the same every time) */
static uint32_t *g_bg;
static int g_bg_theme = -1;
void ui_background(void)
{
    if (!g_bg) g_bg = malloc(CW * CH * 4);
    if (g_bg_theme != g_ui.theme) {
        const UiTheme *t = TH;
        int r0 = (t->bg0 >> 16) & 255, g0 = (t->bg0 >> 8) & 255, b0 = t->bg0 & 255;
        int r1 = (t->bg1 >> 16) & 255, g1 = (t->bg1 >> 8) & 255, b1 = t->bg1 & 255;
        for (int y = 0; y < CH; y++) {
            int r = r0 + (r1 - r0) * y / CH, gg = g0 + (g1 - g0) * y / CH, b = b0 + (b1 - b0) * y / CH;
            uint32_t c = 0xFF000000 | (r << 16) | (gg << 8) | b;
            for (int x = 0; x < CW; x++) g_bg[y * CW + x] = c;
        }
        int glow = g_ui.theme == UI_NTHEMES - 1 ? 28 : 40;
        for (int y = 0; y < 300; y++)
            for (int x = 0; x < CW; x++) {
                float dx = (x - 980) / 600.0f, dy = (y - 40) / 260.0f, d = dx * dx + dy * dy;
                if (d < 1) g_bg[y * CW + x] = ui_blend(g_bg[y * CW + x], t->accent, (int)((1 - d) * glow));
            }
        g_bg_theme = g_ui.theme;
    }
    memcpy(g_cv, g_bg, CW * CH * 4);
}

void ui_header(const char *right)
{
    ui_fill(0, 0, CW, 92, TH->header, 150);
    ui_fill(0, 92, CW, 2, TH->accent, 200);
    if (g_icon) ui_blit(g_icon, g_icon_w, g_icon_h, 46, 14, 64, 64);
    int w = ui_text(2, "Game", 124, 18, TH->t1, 0, 0);
    ui_text(2, " Java", 124 + w, 18, TH->accent2, 0, 0);
    if (right) ui_text(0, right, CW - 50, 24, TH->t2, 2, 0);
#ifdef M7L_BUILD
    ui_text(3, "build " M7L_BUILD, CW - 50, 58, TH->t4, 2, 0);
#endif
}

void ui_footer(const char *hints)
{
    ui_fill(0, CH - 62, CW, 62, TH->header, 170);
    ui_fill(0, CH - 62, CW, 1, TH->line, 255);
    if (UI_AR) {
        ui_text(3, hints, CW - 50, CH - 44, TH->t2, 2, 0);
        ui_text(3, "M7L team  \xE2\x80\xA2  Instagram m7l.misoz  \xE2\x80\xA2  Telegram / Twitter m7lmisoz", 50, CH - 44, TH->t3, 0, 0);
    } else {
        ui_text(3, hints, 50, CH - 44, TH->t2, 0, 0);
        ui_text(3, "M7L team  \xE2\x80\xA2  Instagram m7l.misoz  \xE2\x80\xA2  Telegram / Twitter m7lmisoz", CW - 50, CH - 44, TH->t3, 2, 0);
    }
}

/* ------------------------------------------------------------------ */
/* resize                                                              */
/* ------------------------------------------------------------------ */
static inline uint32_t swaprb(uint32_t c) { return 0xFF000000u | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }

void ui_resample_tab(int sw, int dw, int smooth, int *xs, int *xf)
{
    for (int x = 0; x < dw; x++) {
        if (!smooth) { xs[x] = (int)((int64_t)x * sw / dw); xf[x] = 0; continue; }
        int64_t fx = ((int64_t)(2 * x + 1) * sw * 128) / dw - 128;      /* 8.8 fixed, pixel centres */
        if (fx < 0) fx = 0;
        int ix = (int)(fx >> 8);
        if (ix >= sw - 1) { ix = sw - 1; fx = (int64_t)ix << 8; }
        xs[x] = ix;
        xf[x] = (int)(fx & 255);
    }
}

void ui_resample_band(const uint32_t *src, int sw, int sh, int sstride, uint32_t *dst, int dw, int dh, int dstride,
                      int smooth, int swap_rb, const int *xs, const int *xf, int y0, int y1)
{
    if (!smooth) {
        for (int y = y0; y < y1; y++) {
            const uint32_t *r = src + (size_t)((int64_t)y * sh / dh) * sstride;
            uint32_t *o = dst + (size_t)y * dstride;
            if (swap_rb) for (int x = 0; x < dw; x++) o[x] = swaprb(r[xs[x]]);
            else for (int x = 0; x < dw; x++) o[x] = r[xs[x]] | 0xFF000000u;
        }
        return;
    }
    for (int y = y0; y < y1; y++) {
        int64_t fy = ((int64_t)(2 * y + 1) * sh * 128) / dh - 128;
        if (fy < 0) fy = 0;
        int iy = (int)(fy >> 8), wy = (int)(fy & 255);
        if (iy >= sh - 1) { iy = sh - 1; wy = 0; }
        const uint32_t *r0 = src + (size_t)iy * sstride, *r1 = iy + 1 < sh ? r0 + sstride : r0;
        uint32_t *o = dst + (size_t)y * dstride;
        for (int x = 0; x < dw; x++) {
            int ix = xs[x], wx = xf[x];
            int ix1 = ix + 1 < sw ? ix + 1 : ix;
            uint32_t a = r0[ix], b = r0[ix1], c = r1[ix], d = r1[ix1], v;
            if (a == b && c == d && a == c) v = a;
            else {
                uint32_t trb = (((a & 0xFF00FF) * (256 - wx) + (b & 0xFF00FF) * wx) >> 8) & 0xFF00FF;
                uint32_t tg = (((a & 0xFF00) * (256 - wx) + (b & 0xFF00) * wx) >> 8) & 0xFF00;
                uint32_t brb = (((c & 0xFF00FF) * (256 - wx) + (d & 0xFF00FF) * wx) >> 8) & 0xFF00FF;
                uint32_t bg = (((c & 0xFF00) * (256 - wx) + (d & 0xFF00) * wx) >> 8) & 0xFF00;
                v = ((((trb * (256 - wy) + brb * wy) >> 8) & 0xFF00FF) | (((tg * (256 - wy) + bg * wy) >> 8) & 0xFF00));
            }
            o[x] = swap_rb ? swaprb(v) : (v | 0xFF000000u);
        }
    }
}

void ui_resample(const uint32_t *src, int sw, int sh, int sstride, uint32_t *dst, int dw, int dh, int dstride, int smooth, int swap_rb)
{
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    static int *xs, *xf, cap;
    if (dw > cap) { free(xs); free(xf); cap = dw; xs = malloc(cap * sizeof(int)); xf = malloc(cap * sizeof(int)); }
    ui_resample_tab(sw, dw, smooth, xs, xf);
    ui_resample_band(src, sw, sh, sstride, dst, dw, dh, dstride, smooth, swap_rb, xs, xf, 0, dh);
}

/* ------------------------------------------------------------------ */
/* present                                                             */
/* ------------------------------------------------------------------ */
static SDL_Texture *g_ptex;
static int g_ptw, g_pth;
static uint32_t *g_pconv;
void ui_present_free(void)
{
    if (g_ptex) SDL_DestroyTexture(g_ptex);
    g_ptex = NULL;
    g_ptw = g_pth = 0;
}

void ui_present(SDL_Renderer *ren)
{
    int ow, oh;
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    SDL_Rect dst = { ow * 3 / 100, oh * 3 / 100, ow * 94 / 100, oh * 94 / 100 };
#ifdef M7L_PS4
    /* SDL 2.0.9's software renderer only scales with nearest pixels: make the
       picture at its final size here (smooth), then it is a plain copy */
    if (!g_ptex || g_ptw != dst.w || g_pth != dst.h) {
        ui_present_free();
        g_ptex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_BGR888, SDL_TEXTUREACCESS_STREAMING, dst.w, dst.h);
        free(g_pconv);
        g_pconv = malloc((size_t)dst.w * dst.h * 4);
        g_ptw = dst.w;
        g_pth = dst.h;
    }
    if (!g_ptex || !g_pconv) return;
    ui_resample(g_cv, CW, CH, CW, g_pconv, dst.w, dst.h, dst.w, 1, 1);
    SDL_UpdateTexture(g_ptex, NULL, g_pconv, dst.w * 4);
#else
    if (!g_ptex) {
        g_ptex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CW, CH);
#if SDL_VERSION_ATLEAST(2, 0, 12)
        if (g_ptex) SDL_SetTextureScaleMode(g_ptex, SDL_ScaleModeLinear);
#endif
        g_ptw = CW;
        g_pth = CH;
    }
    if (!g_ptex) return;
    SDL_UpdateTexture(g_ptex, NULL, g_cv, CW * 4);
#endif
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, g_ptex, NULL, &dst);
    SDL_RenderPresent(ren);
}

/* ------------------------------------------------------------------ */
/* pad                                                                 */
/* ------------------------------------------------------------------ */
int ui_quit;
#ifdef M7L_PS3
#include <io/pad.h>
#include <sysutil/sysutil.h>
extern volatile int vm_exit_requested;     /* 2 = XMB "Quit Game" (platform.c) */
/* the PS3 pad is read in one place (also for the game, see platform.c): a
   read only reports changes, so two readers would lose button releases */
static padData g_ps3pd;
const padData *ui_ps3_pad(void)
{
    padInfo info;
    padData pd;
    sysUtilCheckCallback();
    if (vm_exit_requested == 2) ui_quit = 1;
    if (ioPadGetInfo(&info) != 0) return &g_ps3pd;
    for (int i = 0; i < MAX_PADS && i < 7; i++) {
        if (!info.status[i]) continue;
        if (ioPadGetData(i, &pd) == 0 && pd.len > 0) g_ps3pd = pd;   /* len 0 = nothing changed */
        return &g_ps3pd;
    }
    memset(&g_ps3pd, 0, sizeof(g_ps3pd));
    return &g_ps3pd;
}
unsigned ui_pad(void)
{
    const padData *d = ui_ps3_pad();
    unsigned b = 0;
    if (d->BTN_UP) b |= BU; if (d->BTN_DOWN) b |= BD; if (d->BTN_LEFT) b |= BL; if (d->BTN_RIGHT) b |= BR;
    if (d->BTN_CROSS) b |= BX; if (d->BTN_CIRCLE) b |= BO; if (d->BTN_TRIANGLE) b |= BT; if (d->BTN_SQUARE) b |= BSQ;
    if (d->BTN_L1) b |= BL1; if (d->BTN_R1) b |= BR1; if (d->BTN_L2) b |= BL2; if (d->BTN_R2) b |= BR2;
    if (d->BTN_START) b |= BS; if (d->BTN_SELECT) b |= BSEL; if (d->BTN_L3) b |= BL3; if (d->BTN_R3) b |= BR3;
    /* left stick as the d-pad */
    if (d->ANA_L_V < 48) b |= BU; if (d->ANA_L_V > 208) b |= BD;
    if (d->ANA_L_H < 48) b |= BL; if (d->ANA_L_H > 208) b |= BR;
    return b;
}
#elif defined(M7L_PS4)
#include <orbis/Pad.h>
unsigned m7l_ps4_buttons(void);     /* platform.c */
unsigned ui_pad(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {}
    unsigned d = m7l_ps4_buttons(), b = 0;
    if (d & ORBIS_PAD_BUTTON_UP) b |= BU; if (d & ORBIS_PAD_BUTTON_DOWN) b |= BD;
    if (d & ORBIS_PAD_BUTTON_LEFT) b |= BL; if (d & ORBIS_PAD_BUTTON_RIGHT) b |= BR;
    if (d & ORBIS_PAD_BUTTON_CROSS) b |= BX; if (d & ORBIS_PAD_BUTTON_CIRCLE) b |= BO;
    if (d & ORBIS_PAD_BUTTON_TRIANGLE) b |= BT; if (d & ORBIS_PAD_BUTTON_SQUARE) b |= BSQ;
    if (d & ORBIS_PAD_BUTTON_L1) b |= BL1; if (d & ORBIS_PAD_BUTTON_R1) b |= BR1;
    if (d & ORBIS_PAD_BUTTON_L2) b |= BL2; if (d & ORBIS_PAD_BUTTON_R2) b |= BR2;
    if (d & ORBIS_PAD_BUTTON_L3) b |= BL3; if (d & ORBIS_PAD_BUTTON_R3) b |= BR3;
    if (d & ORBIS_PAD_BUTTON_OPTIONS) b |= BS; if (d & ORBIS_PAD_BUTTON_TOUCH_PAD) b |= BTP;
    return b;
}
#else
/* desktop: keyboard */
unsigned ui_pad(void)
{
    static unsigned b;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) ui_quit = 1;
        if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
        unsigned m = 0;
        switch (e.key.keysym.sym) {
        case SDLK_UP: m = BU; break; case SDLK_DOWN: m = BD; break; case SDLK_LEFT: m = BL; break; case SDLK_RIGHT: m = BR; break;
        case SDLK_RETURN: m = BX; break; case SDLK_ESCAPE: m = BO; break; case SDLK_a: m = BT; break; case SDLK_s: m = BSQ; break;
        case SDLK_q: m = BL1; break; case SDLK_w: m = BR1; break; case SDLK_TAB: m = BTP; break; case SDLK_F1: m = BS; break;
        }
        if (e.type == SDL_KEYDOWN) b |= m; else b &= ~m;
    }
    return b;
}
#endif

/* ------------------------------------------------------------------ */
/* navigation sounds (made here, played by the mixer in audio.c)      */
/* ------------------------------------------------------------------ */
void snd_init(void);
void snd_ui_play(const int16_t *pcm, int frames);
#define URATE 22050
typedef struct { const char *en, *ar; int wave; float f0, f1, ms, decay, harm; } SndDef;
/* wave: 0 sine 1 square 2 triangle 3 noise 4 saw */
static const SndDef g_snds[UI_NSOUNDS] = {
    { "Off", "\xd8\xa5\xd9\x8a\xd9\x82\xd8\xa7\xd9\x81", 0, 0, 0, 0, 0, 0 },
    { "Click", "\xd9\x86\xd9\x82\xd8\xb1\xd8\xa9", 3, 0, 0, 14, 0.25f, 0 },
    { "Soft pop", "\xd9\x81\xd8\xb1\xd9\x82\xd8\xb9\xd8\xa9 \xd9\x86\xd8\xa7\xd8\xb9\xd9\x85\xd8\xa9", 0, 620, 300, 45, 0.5f, 0 },
    { "Bubble", "\xd9\x81\xd9\x82\xd8\xa7\xd8\xb9\xd8\xa9", 0, 320, 900, 60, 0.6f, 0 },
    { "Retro 8-bit", "\xd8\xb1\xd9\x8a\xd8\xaa\xd8\xb1\xd9\x88 8-\xd8\xa8\xd8\xaa", 1, 880, 880, 45, 0.9f, 0 },
    { "Chime", "\xd8\xac\xd8\xb1\xd8\xb3", 0, 1320, 1320, 160, 0.3f, 0.35f },
    { "Wood block", "\xd8\xae\xd8\xb4\xd8\xa8", 2, 820, 760, 32, 0.35f, 0 },
    { "Glass", "\xd8\xb2\xd8\xac\xd8\xa7\xd8\xac", 0, 2100, 2100, 120, 0.3f, 0.5f },
    { "Laser", "\xd9\x84\xd9\x8a\xd8\xb2\xd8\xb1", 1, 1600, 300, 80, 0.8f, 0 },
    { "Coin", "\xd8\xb9\xd9\x85\xd9\x84\xd8\xa9", 1, 988, 1319, 90, 0.7f, 0 },
    { "Water drop", "\xd9\x82\xd8\xb7\xd8\xb1\xd8\xa9 \xd9\x85\xd8\xa7\xd8\xa1", 0, 1100, 2600, 55, 0.45f, 0 },
    { "Tick", "\xd8\xaa\xd9\x83\xd8\xa9", 1, 3000, 3000, 7, 0.5f, 0 },
    { "Synth", "\xd8\xb3\xd9\x8a\xd9\x86\xd8\xab", 4, 440, 440, 110, 0.55f, 0.3f },
};
const char *ui_sound_name(int i)
{
    if (i < 0 || i >= UI_NSOUNDS) i = 0;
    return UI_AR ? g_snds[i].ar : g_snds[i].en;
}

static int16_t *g_sbuf[UI_NSOUNDS][4];
static int g_slen[UI_NSOUNDS][4];

static void make_sound(int s, int kind)
{
    const SndDef *d = &g_snds[s];
    float pitch = kind == UI_SND_OK ? 1.5f : kind == UI_SND_BACK ? 0.72f : kind == UI_SND_CHANGE ? 1.18f : 1.0f;
    float ms = d->ms * (kind == UI_SND_OK ? 1.25f : 1.0f);
    int n = (int)(ms * URATE / 1000) + 1;
    int16_t *b = malloc(n * sizeof(int16_t));
    if (!b) return;
    double ph = 0, ph2 = 0;
    uint32_t noise = 0x12345 + s * 77 + kind;
    for (int i = 0; i < n; i++) {
        float t = (float)i / n;
        float f0 = d->f0 * pitch, f1 = d->f1 * pitch;
        if (kind == UI_SND_BACK) { float x = f0; f0 = f1 > f0 ? f1 : f0; f1 = x < f1 ? x : f1 * 0.8f; }
        float f = s == 9 ? (t < 0.35f ? f0 : f1) : f0 + (f1 - f0) * t;     /* coin: two steps */
        if (kind == UI_SND_OK && s != 9 && t > 0.45f) f *= 1.335f;         /* select: second, higher note */
        ph += f / URATE;
        ph2 += f * 2.0 / URATE;
        float x;
        switch (d->wave) {
        case 1: x = fmod(ph, 1.0) < 0.5 ? 0.6f : -0.6f; break;
        case 2: { float p = (float)fmod(ph, 1.0); x = p < 0.5f ? 4 * p - 1 : 3 - 4 * p; break; }
        case 3: noise = noise * 1103515245u + 12345u; x = ((int)(noise >> 16 & 0x7FFF) - 16384) / 16384.0f; break;
        case 4: x = (float)(fmod(ph, 1.0) * 2 - 1) * 0.6f; break;
        default: x = (float)sin(ph * 2 * M_PI); break;
        }
        if (d->harm > 0) x = (x + d->harm * (float)sin(ph2 * 2 * M_PI)) / (1 + d->harm);
        float env = expf(-t * 5.0f / (d->decay > 0.05f ? d->decay : 0.05f) * 0.6f);
        if (i < 40) env *= i / 40.0f;               /* no click at the start */
        if (i > n - 60 && n > 60) env *= (n - i) / 60.0f;
        b[i] = (int16_t)(x * env * 9000);
    }
    g_sbuf[s][kind] = b;
    g_slen[s][kind] = n;
}

void ui_sound(int kind)
{
    int s = g_ui.sound;
    if (s <= 0 || s >= UI_NSOUNDS || kind < 0 || kind > 3) return;
    if (!g_sbuf[s][kind]) make_sound(s, kind);
    if (g_sbuf[s][kind]) snd_ui_play(g_sbuf[s][kind], g_slen[s][kind]);
}

/* ------------------------------------------------------------------ */
void ui_init(void)
{
    static int done;
    if (done) return;
    done = 1;
    g_cv = malloc(CW * CH * 4);
    g_logo = ui_decode(team_logo, sizeof(team_logo), &g_logo_w, &g_logo_h);
    g_icon = ui_decode(app_icon, sizeof(app_icon), &g_icon_w, &g_icon_h);
    g_credits = ui_decode(credits_png, sizeof(credits_png), &g_cred_w, &g_cred_h);
    ui_settings_load();
    snd_init();
}
