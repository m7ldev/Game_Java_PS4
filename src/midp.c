/*
 * M7L JAVA - MIDP natives: Graphics, Image, Font, Display events, sound
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "vm.h"
#include "jfont.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_GIF
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#include "stb_image.h"

#define N(name) static int name(JThread *t, Slot *a, Slot *r)

/* platform.c */
void plat_present(const int32_t *px, int w, int h);
int plat_screen_w(void);
int plat_screen_h(void);
int snd_load(const uint8_t *d, int len, const char *type);
void snd_play(int h, int loops);
void snd_stop(int h);
void snd_free(int h);
int snd_playing(int h);
void snd_volume(int h, int v);

/* ------------------------------------------------------------------ */
/* field slots                                                         */
/* ------------------------------------------------------------------ */
static int G_img = -1, G_tx, G_ty, G_cx, G_cy, G_cw, G_ch, G_color, G_font;
static int I_w = -1, I_h, I_px, I_mut, I_alpha;
static int F_id = -1;

static void slots_g(Object *g)
{
    if (G_img >= 0) return;
    Class *c = g->cls;
    while (c && strcmp(c->name, "javax/microedition/lcdui/Graphics")) c = c->super;
    G_img = vm_field_slot(c, "img"); G_tx = vm_field_slot(c, "tx"); G_ty = vm_field_slot(c, "ty");
    G_cx = vm_field_slot(c, "cx"); G_cy = vm_field_slot(c, "cy"); G_cw = vm_field_slot(c, "cw"); G_ch = vm_field_slot(c, "ch");
    G_color = vm_field_slot(c, "color"); G_font = vm_field_slot(c, "font");
}
static void slots_i(void)
{
    if (I_w >= 0) return;
    Class *c = vm_find_class("javax/microedition/lcdui/Image");
    I_w = vm_field_slot(c, "width"); I_h = vm_field_slot(c, "height"); I_px = vm_field_slot(c, "pixels");
    I_mut = vm_field_slot(c, "mutable"); I_alpha = vm_field_slot(c, "alpha");
}

typedef struct {
    uint32_t *px;
    int w, h;
    int tx, ty;
    int cx0, cy0, cx1, cy1;     /* clip (exclusive end) */
    uint32_t color;
    int font;
} Ctx;

static int ctx_of(Object *g, Ctx *c)
{
    slots_g(g);
    slots_i();
    Object *img = g->fields[G_img].a;
    if (!img) return 0;
    Array *px = img->fields[I_px].a;
    if (!px) return 0;
    c->px = (uint32_t *)px->u.i;
    c->w = img->fields[I_w].i;
    c->h = img->fields[I_h].i;
    c->tx = g->fields[G_tx].i;
    c->ty = g->fields[G_ty].i;
    c->cx0 = g->fields[G_cx].i;
    c->cy0 = g->fields[G_cy].i;
    c->cx1 = c->cx0 + g->fields[G_cw].i;
    c->cy1 = c->cy0 + g->fields[G_ch].i;
    if (c->cx0 < 0) c->cx0 = 0;
    if (c->cy0 < 0) c->cy0 = 0;
    if (c->cx1 > c->w) c->cx1 = c->w;
    if (c->cy1 > c->h) c->cy1 = c->h;
    c->color = (uint32_t)g->fields[G_color].i;
    Object *f = g->fields[G_font].a;
    if (f) {
        if (F_id < 0) F_id = vm_field_slot(f->cls, "id");
        c->font = f->fields[F_id].i;
        if (c->font < 0 || c->font > 5) c->font = 2;
    } else c->font = 2;
    return 1;
}

static inline uint32_t blend(uint32_t d, uint32_t s)
{
    uint32_t a = s >> 24;
    if (a == 255) return s;
    if (a == 0) return d;
    uint32_t ia = 255 - a;
    uint32_t rb = (((s & 0xFF00FF) * a + (d & 0xFF00FF) * ia) >> 8) & 0xFF00FF;
    uint32_t g = (((s & 0x00FF00) * a + (d & 0x00FF00) * ia) >> 8) & 0x00FF00;
    return 0xFF000000 | rb | g;
}

static inline void put(Ctx *c, int x, int y, uint32_t col)
{
    if (x < c->cx0 || y < c->cy0 || x >= c->cx1 || y >= c->cy1) return;
    uint32_t *p = &c->px[y * c->w + x];
    *p = blend(*p, col);
}

static void hline(Ctx *c, int x0, int x1, int y, uint32_t col)
{
    if (y < c->cy0 || y >= c->cy1) return;
    if (x0 < c->cx0) x0 = c->cx0;
    if (x1 > c->cx1) x1 = c->cx1;
    uint32_t *p = &c->px[y * c->w];
    if ((col >> 24) == 255) for (int x = x0; x < x1; x++) p[x] = col;
    else for (int x = x0; x < x1; x++) p[x] = blend(p[x], col);
}

/* ------------------------------------------------------------------ */
/* Graphics                                                            */
/* ------------------------------------------------------------------ */
N(g_fillRect)
{
    (void)t; (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    int x = a[1].i + c.tx, y = a[2].i + c.ty, w = a[3].i, h = a[4].i;
    if (w <= 0 || h <= 0) return NAT_OK;
    int y1 = y + h;
    if (y < c.cy0) y = c.cy0;
    if (y1 > c.cy1) y1 = c.cy1;
    for (int yy = y; yy < y1; yy++) hline(&c, x, x + w, yy, c.color);
    return NAT_OK;
}

N(g_drawLine)
{
    (void)t; (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    int x0 = a[1].i + c.tx, y0 = a[2].i + c.ty, x1 = a[3].i + c.tx, y1 = a[4].i + c.ty;
    if (y0 == y1) { if (x0 > x1) { int k = x0; x0 = x1; x1 = k; } hline(&c, x0, x1 + 1, y0, c.color); return NAT_OK; }
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int n = 0; n < 100000; n++) {
        put(&c, x0, y0, c.color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    return NAT_OK;
}

static int in_arc(double ang, int sa, int aa)
{
    if (aa >= 360 || aa <= -360) return 1;
    double s = sa, e = sa + aa;
    if (aa < 0) { double k = s; s = e; e = k; }
    while (ang < s) ang += 360;
    while (ang >= s + 360) ang -= 360;
    return ang <= e;
}

static void arc(Ctx *c, int x, int y, int w, int h, int sa, int aa, int fill)
{
    if (w <= 0 || h <= 0) return;
    double rx = w / 2.0, ry = h / 2.0, cxp = x + rx, cyp = y + ry;
    if (fill) {
        for (int yy = y; yy <= y + h; yy++) {
            if (yy < c->cy0 || yy >= c->cy1) continue;
            for (int xx = x; xx <= x + w; xx++) {
                double dx = (xx + 0.5 - cxp) / rx, dy = (yy + 0.5 - cyp) / ry;
                if (dx * dx + dy * dy > 1.0) continue;
                double ang = atan2(-dy, dx) * 180.0 / M_PI;
                if (ang < 0) ang += 360;
                if (in_arc(ang, sa, aa)) put(c, xx, yy, c->color);
            }
        }
    } else {
        int steps = (int)((w + h) * 2) + 8;
        for (int i = 0; i <= steps; i++) {
            double ang = sa + (double)aa * i / steps;
            double rad = ang * M_PI / 180.0;
            put(c, (int)floor(cxp + cos(rad) * rx), (int)floor(cyp - sin(rad) * ry), c->color);
        }
    }
}
N(g_fillArc) { (void)t; (void)r; Ctx c; if (!ctx_of(a[0].a, &c)) return NAT_OK; arc(&c, a[1].i + c.tx, a[2].i + c.ty, a[3].i, a[4].i, a[5].i, a[6].i, 1); return NAT_OK; }
N(g_drawArc) { (void)t; (void)r; Ctx c; if (!ctx_of(a[0].a, &c)) return NAT_OK; arc(&c, a[1].i + c.tx, a[2].i + c.ty, a[3].i, a[4].i, a[5].i, a[6].i, 0); return NAT_OK; }

static void fill_poly(Ctx *c, const int *xs, const int *ys, int n)
{
    if (n < 3) return;
    int ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < n; i++) { if (ys[i] < ymin) ymin = ys[i]; if (ys[i] > ymax) ymax = ys[i]; }
    if (ymin < c->cy0) ymin = c->cy0;
    if (ymax >= c->cy1) ymax = c->cy1 - 1;
    int nx[64];
    for (int y = ymin; y <= ymax; y++) {
        int k = 0;
        double sy = y + 0.5;
        for (int i = 0, j = n - 1; i < n && k < 64; j = i++) {
            if ((ys[i] <= sy && ys[j] > sy) || (ys[j] <= sy && ys[i] > sy))
                nx[k++] = (int)floor(xs[i] + (sy - ys[i]) * (xs[j] - xs[i]) / (double)(ys[j] - ys[i]) + 0.5);
        }
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && nx[j - 1] > nx[j]; j--) { int q = nx[j]; nx[j] = nx[j - 1]; nx[j - 1] = q; }
        for (int i = 0; i + 1 < k; i += 2) hline(c, nx[i], nx[i + 1], y, c->color);
    }
}
N(g_fillTriangle)
{
    (void)t; (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    int xs[3] = { a[1].i + c.tx, a[3].i + c.tx, a[5].i + c.tx };
    int ys[3] = { a[2].i + c.ty, a[4].i + c.ty, a[6].i + c.ty };
    fill_poly(&c, xs, ys, 3);
    return NAT_OK;
}
N(g_fillPolygon)
{
    (void)t; (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    Array *ax = a[1].a, *ay = a[3].a;
    int xo = a[2].i, yo = a[4].i, n = a[5].i;
    if (n > 64) n = 64;
    int xs[64], ys[64];
    for (int i = 0; i < n; i++) { xs[i] = ax->u.i[xo + i] + c.tx; ys[i] = ay->u.i[yo + i] + c.ty; }
    fill_poly(&c, xs, ys, n);
    return NAT_OK;
}

/* image blit with MIDP transform */
static void blit(Ctx *c, const uint32_t *src, int sw, int sx, int sy, int w, int h, int tr, int dx, int dy, int anchor, int alpha)
{
    int dw = (tr & 4) ? h : w, dh = (tr & 4) ? w : h;
    if (anchor & 1) dx -= dw / 2; else if (anchor & 8) dx -= dw;
    if (anchor & 2) dy -= dh / 2; else if (anchor & 32) dy -= dh;
    dx += c->tx;
    dy += c->ty;
    int x0 = dx < c->cx0 ? c->cx0 : dx, y0 = dy < c->cy0 ? c->cy0 : dy;
    int x1 = dx + dw > c->cx1 ? c->cx1 : dx + dw, y1 = dy + dh > c->cy1 ? c->cy1 : dy + dh;
    if (x0 >= x1 || y0 >= y1) return;
    if (tr == 0) {
        for (int y = y0; y < y1; y++) {
            const uint32_t *s = src + (sy + y - dy) * sw + sx + (x0 - dx);
            uint32_t *d = c->px + y * c->w + x0;
            int n = x1 - x0;
            if (!alpha) { memcpy(d, s, n * 4); continue; }
            for (int i = 0; i < n; i++) {
                uint32_t p = s[i], al = p >> 24;
                if (al == 255) d[i] = p;
                else if (al) d[i] = blend(d[i], p);
            }
        }
        return;
    }
    for (int y = y0; y < y1; y++) {
        int v = y - dy;
        uint32_t *d = c->px + y * c->w;
        for (int x = x0; x < x1; x++) {
            int u = x - dx, ix, iy;
            /* destination (u,v) -> source (ix,iy) inside the w*h region */
            switch (tr) {
            case 1: ix = u; iy = h - 1 - v; break;              /* MIRROR_ROT180 */
            case 2: ix = w - 1 - u; iy = v; break;              /* MIRROR */
            case 3: ix = w - 1 - u; iy = h - 1 - v; break;      /* ROT180 */
            case 4: ix = v; iy = u; break;                      /* MIRROR_ROT270 */
            case 5: ix = v; iy = h - 1 - u; break;              /* ROT90 */
            case 6: ix = w - 1 - v; iy = u; break;              /* ROT270 */
            case 7: ix = w - 1 - v; iy = h - 1 - u; break;      /* MIRROR_ROT90 */
            default: ix = u; iy = v;
            }
            uint32_t p = src[(sy + iy) * sw + sx + ix];
            if (!alpha) d[x] = p;
            else {
                uint32_t al = p >> 24;
                if (al == 255) d[x] = p;
                else if (al) d[x] = blend(d[x], p);
            }
        }
    }
}

N(g_drawRegion)
{
    (void)r;
    Ctx c;
    Object *img = a[1].a;
    if (!img) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    int sx = a[2].i, sy = a[3].i, w = a[4].i, h = a[5].i, tr = a[6].i;
    int iw = img->fields[I_w].i, ih = img->fields[I_h].i;
    if (sx < 0 || sy < 0 || w <= 0 || h <= 0 || sx + w > iw || sy + h > ih) {
        if (w <= 0 || h <= 0) return NAT_OK;
        vm_throw(t, "java/lang/IllegalArgumentException", "drawRegion");
        return NAT_EXC;
    }
    Array *px = img->fields[I_px].a;
    blit(&c, (uint32_t *)px->u.i, iw, sx, sy, w, h, tr & 7, a[7].i, a[8].i, a[9].i, img->fields[I_alpha].i);
    return NAT_OK;
}

N(g_drawRGB)
{
    (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    Array *rgb = a[1].a;
    if (!rgb) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    int off = a[2].i, scan = a[3].i, x = a[4].i + c.tx, y = a[5].i + c.ty, w = a[6].i, h = a[7].i, al = a[8].i;
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < c.cy0 || yy >= c.cy1) continue;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            if (xx < c.cx0 || xx >= c.cx1) continue;
            int idx = off + j * scan + i;
            if (idx < 0 || idx >= rgb->length) continue;
            uint32_t p = (uint32_t)rgb->u.i[idx];
            uint32_t *d = &c.px[yy * c.w + xx];
            if (!al) *d = p | 0xFF000000;
            else *d = blend(*d, p);
        }
    }
    return NAT_OK;
}

N(g_copyArea)
{
    (void)t; (void)r;
    Ctx c;
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    int xs = a[1].i + c.tx, ys = a[2].i + c.ty, w = a[3].i, h = a[4].i;
    if (xs < 0 || ys < 0 || xs + w > c.w || ys + h > c.h || w <= 0 || h <= 0) return NAT_OK;
    uint32_t *tmp = malloc((size_t)w * h * 4);
    for (int j = 0; j < h; j++) memcpy(tmp + j * w, c.px + (ys + j) * c.w + xs, w * 4);
    blit(&c, tmp, w, 0, 0, w, h, 0, a[5].i, a[6].i, a[7].i, 0);
    free(tmp);
    return NAT_OK;
}

/* text */
static const uint32_t *glyph(const JFont *f, unsigned ch)
{
    if (ch >= 32 && ch < 256) return f->glyph[ch - 32];
    if (ch >= 0x400 && ch < 0x460) return f->glyph[224 + ch - 0x400];
    if (ch == 0x2019 || ch == 0x2018) return f->glyph['\'' - 32];
    if (ch == 0x201C || ch == 0x201D) return f->glyph['"' - 32];
    if (ch == 0x2013 || ch == 0x2014) return f->glyph['-' - 32];
    return f->glyph['?' - 32];
}

static int text_width(int fid, const uint16_t *s, int n)
{
    const JFont *f = &g_jfonts[fid];
    int w = 0;
    for (int i = 0; i < n; i++) w += glyph(f, s[i])[1];
    return w;
}

static void get_str(Object *s, const uint16_t **p, int *n)
{
    Array *v = s->fields[vm_string_field_value].a;
    *p = v->u.c + s->fields[vm_string_field_offset].i;
    *n = s->fields[vm_string_field_count].i;
}

N(g_drawString)
{
    (void)r;
    Ctx c;
    Object *s = a[1].a;
    if (!s) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    if (!ctx_of(a[0].a, &c)) return NAT_OK;
    const uint16_t *p;
    int n;
    get_str(s, &p, &n);
    const JFont *f = &g_jfonts[c.font];
    int x = a[2].i + c.tx, y = a[3].i + c.ty, anchor = a[4].i;
    int w = text_width(c.font, p, n);
    if (anchor & 1) x -= w / 2; else if (anchor & 8) x -= w;
    if (anchor & 64) y -= f->ascent; else if (anchor & 32) y -= f->height; else if (anchor & 2) y -= f->height / 2;
    uint32_t col = c.color & 0xFFFFFF, ca = c.color >> 24;
    for (int i = 0; i < n; i++) {
        const uint32_t *g = glyph(f, p[i]);
        int gw = g[2];
        const uint8_t *al = f->data + g[3];
        for (int yy = 0; yy < f->height; yy++) {
            int py = y + yy;
            if (py < c.cy0 || py >= c.cy1) continue;
            for (int xx = 0; xx < gw; xx++) {
                int px = x + xx;
                if (px < c.cx0 || px >= c.cx1) continue;
                uint32_t v = al[yy * gw + xx];
                if (!v) continue;
                v = v * ca / 255;
                uint32_t *d = &c.px[py * c.w + px];
                *d = blend(*d, (v << 24) | col);
            }
        }
        x += g[1];
    }
    return NAT_OK;
}

/* M7L: a short message over the phone screen (e.g. "X = JUMP") */
void midp_draw_toast(uint32_t *px, int stride, int w, int h, const char *msg)
{
    const JFont *f = &g_jfonts[2];
    int n = (int)strlen(msg), tw = 0;
    for (int i = 0; i < n; i++) tw += glyph(f, (unsigned char)msg[i])[1];
    int bw = tw + 20, bh = f->height + 12;
    if (bw > w) bw = w;
    int bx = (w - bw) / 2, by = h - bh - 10;
    if (by < 0) by = 0;
    for (int y = by; y < by + bh && y < h; y++)
        for (int x = bx; x < bx + bw; x++) {
            uint32_t *d = &px[y * stride + x];
            int edge = y == by || y == by + bh - 1 || x == bx || x == bx + bw - 1;
            *d = edge ? 0xFFFFFFFFu : 0xFF000000u | ((*d >> 2) & 0x3F3F3F);
        }
    int x = bx + (bw - tw) / 2, y0 = by + 6;
    for (int i = 0; i < n; i++) {
        const uint32_t *g = glyph(f, (unsigned char)msg[i]);
        int gw = g[2];
        const uint8_t *al = f->data + g[3];
        for (int yy = 0; yy < f->height && y0 + yy < h; yy++)
            for (int xx = 0; xx < gw; xx++) {
                int px_ = x + xx;
                if (px_ < 0 || px_ >= w || !al[yy * gw + xx]) continue;
                uint32_t *d = &px[(y0 + yy) * stride + px_];
                *d = blend(*d, ((uint32_t)al[yy * gw + xx] << 24) | 0xFFFFFF);
            }
        x += g[1];
    }
}

/* ------------------------------------------------------------------ */
/* Font                                                                */
/* ------------------------------------------------------------------ */
static int fid(int i) { return i < 0 || i > 5 ? 2 : i; }
N(f_height) { (void)t; r->i = g_jfonts[fid(a[0].i)].height; return NAT_OK; }
N(f_baseline) { (void)t; r->i = g_jfonts[fid(a[0].i)].ascent; return NAT_OK; }
N(f_width)
{
    if (!a[1].a) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    const uint16_t *p;
    int n;
    get_str(a[1].a, &p, &n);
    r->i = text_width(fid(a[0].i), p, n);
    return NAT_OK;
}
N(f_charW) { (void)t; uint16_t ch = (uint16_t)a[1].i; r->i = text_width(fid(a[0].i), &ch, 1); return NAT_OK; }

/* ------------------------------------------------------------------ */
/* Image                                                               */
/* ------------------------------------------------------------------ */
N(img_decode)
{
    (void)t;
    slots_i();
    Object *img = a[0].a;
    Array *d = a[1].a;
    int off = a[2].i, len = a[3].i;
    if (!d || off < 0 || len <= 0 || off + len > d->length) { r->i = 0; return NAT_OK; }
    int w, h, n;
    uint8_t *pix = stbi_load_from_memory((const uint8_t *)d->u.b + off, len, &w, &h, &n, 4);
    if (!pix) { r->i = 0; return NAT_OK; }
    Array *px = vm_new_prim_array('I', w * h);
    int alpha = 0;
    for (int i = 0; i < w * h; i++) {
        uint8_t *q = pix + i * 4;
        uint32_t al = q[3];
        if (al != 255) alpha = 1;
        px->u.i[i] = (int32_t)((al << 24) | (q[0] << 16) | (q[1] << 8) | q[2]);
    }
    stbi_image_free(pix);
    img->fields[I_w].i = w;
    img->fields[I_h].i = h;
    img->fields[I_px].a = px;
    img->fields[I_alpha].i = alpha;
    r->i = 1;
    return NAT_OK;
}

N(img_region)
{
    (void)t; (void)r;
    slots_i();
    Object *dst = a[0].a, *src = a[1].a;
    int x = a[2].i, y = a[3].i, w = a[4].i, h = a[5].i, tr = a[6].i & 7;
    int dw = (tr & 4) ? h : w, dh = (tr & 4) ? w : h;
    Array *px = vm_new_prim_array('I', dw * dh);
    dst->fields[I_w].i = dw;
    dst->fields[I_h].i = dh;
    dst->fields[I_px].a = px;
    Ctx c = { (uint32_t *)px->u.i, dw, dh, 0, 0, 0, 0, dw, dh, 0, 0 };
    Array *sp = src->fields[I_px].a;
    blit(&c, (uint32_t *)sp->u.i, src->fields[I_w].i, x, y, w, h, tr, 0, 0, 0, 0);
    return NAT_OK;
}

/* ------------------------------------------------------------------ */
/* Display events                                                      */
/* ------------------------------------------------------------------ */
#define EVQ 256
static int g_evq[EVQ];
static int g_evh, g_evt;
static volatile int g_wake;

void midp_push_event(int type, int code)
{
    int n = (g_evt + 1) % EVQ;
    if (n == g_evh) return;
    /* keys: 16-bit key code; touch (types 6-8): x << 12 | y */
    g_evq[g_evt] = (type << 24) | (type >= 6 ? (code & 0xFFFFFF) : (code & 0xFFFF));
    if (type >= 6 && getenv("M7L_TOUCHLOG")) vm_log("touch %d at %d,%d\n", type, (code >> 12) & 0xFFF, code & 0xFFF);
    g_evt = n;
}

static int ev_take(int *out)
{
    if (g_evh != g_evt) { *out = g_evq[g_evh]; g_evh = (g_evh + 1) % EVQ; return 1; }
    if (g_wake) { g_wake = 0; *out = 0; return 1; }
    return 0;
}

static int event_fill(JThread *t)
{
    int v;
    if (!ev_take(&v)) return 0;
    if (t->block_ret) t->block_ret->i = v;
    return 1;
}
extern int (*vm_event_fill)(JThread *t);

N(d_waitEvent)
{
    (void)a;
    vm_event_fill = event_fill;
    int v;
    if (ev_take(&v)) { r->i = v; return NAT_OK; }
    t->state = TS_EVENT;
    return NAT_BLOCK;
}
N(d_wake) { (void)t; (void)a; (void)r; g_wake = 1; return NAT_OK; }
/* save state loaded: the event thread gets a wake-up, the screen is drawn again */
void midp_after_restore(void)
{
    g_evh = g_evt = 0;
    g_wake = 1;
    vm_event_fill = event_fill;
    Class *c = vm_find_class("javax/microedition/lcdui/Display");
    if (c) { int s = vm_field_slot(c, "repaintPending"); if (s >= 0) c->statics[s].i = 1; }
    vm_wake_event_threads();
}
N(d_flush)
{
    (void)t; (void)r;
    Array *px = a[0].a;
    if (px) plat_present(px->u.i, a[1].i, a[2].i);
    return NAT_OK;
}
N(d_w) { (void)t; (void)a; r->i = plat_screen_w(); return NAT_OK; }
N(d_h) { (void)t; (void)a; r->i = plat_screen_h(); return NAT_OK; }
int plat_touch(void);
N(d_touch) { (void)t; (void)a; r->i = plat_touch(); return NAT_OK; }

/* ------------------------------------------------------------------ */
/* sound                                                               */
/* ------------------------------------------------------------------ */
N(au_load)
{
    (void)t;
    Array *d = a[0].a;
    char type[64] = "";
    if (a[1].a) vm_string_utf8(a[1].a, type, sizeof(type));
    r->i = d ? snd_load((const uint8_t *)d->u.b, d->length, type) : -1;
    return NAT_OK;
}
N(au_play) { (void)t; (void)r; snd_play(a[0].i, a[1].i); return NAT_OK; }
N(au_stop) { (void)t; (void)r; snd_stop(a[0].i); return NAT_OK; }
N(au_free) { (void)t; (void)r; snd_free(a[0].i); return NAT_OK; }
N(au_playing) { (void)t; r->i = snd_playing(a[0].i); return NAT_OK; }
N(au_volume) { (void)t; (void)r; snd_volume(a[0].i, a[1].i); return NAT_OK; }
N(au_tone) { (void)t; (void)a; (void)r; return NAT_OK; }

typedef struct { const char *cls, *name, *desc; NativeFn fn; } NatEntry;
#define LG "javax/microedition/lcdui/Graphics"
const NatEntry g_midp_natives[] = {
    { LG, "fillRect", "(IIII)V", g_fillRect },
    { LG, "drawLine", "(IIII)V", g_drawLine },
    { LG, "fillArc", "(IIIIII)V", g_fillArc },
    { LG, "drawArc", "(IIIIII)V", g_drawArc },
    { LG, "drawString", "(Ljava/lang/String;III)V", g_drawString },
    { LG, "drawRegion", "(Ljavax/microedition/lcdui/Image;IIIIIIII)V", g_drawRegion },
    { LG, "copyArea", "(IIIIIII)V", g_copyArea },
    { LG, "fillTriangle", "(IIIIII)V", g_fillTriangle },
    { LG, "drawRGB", "([IIIIIIIZ)V", g_drawRGB },
    { LG, "fillPolygon", "([II[III)V", g_fillPolygon },
    { "javax/microedition/lcdui/Font", "height0", "(I)I", f_height },
    { "javax/microedition/lcdui/Font", "baseline0", "(I)I", f_baseline },
    { "javax/microedition/lcdui/Font", "width0", "(ILjava/lang/String;)I", f_width },
    { "javax/microedition/lcdui/Font", "charW0", "(IC)I", f_charW },
    { "javax/microedition/lcdui/Image", "decode0", "(Ljavax/microedition/lcdui/Image;[BII)Z", img_decode },
    { "javax/microedition/lcdui/Image", "region0", "(Ljavax/microedition/lcdui/Image;Ljavax/microedition/lcdui/Image;IIIII)V", img_region },
    { "javax/microedition/lcdui/Display", "waitEvent", "()I", d_waitEvent },
    { "javax/microedition/lcdui/Display", "wake", "()V", d_wake },
    { "javax/microedition/lcdui/Display", "flush", "([III)V", d_flush },
    { "javax/microedition/lcdui/Display", "screenW", "()I", d_w },
    { "javax/microedition/lcdui/Display", "screenH", "()I", d_h },
    { "javax/microedition/lcdui/Display", "touchOn", "()Z", d_touch },
    { "m7l/AudioPlayer", "load0", "([BLjava/lang/String;)I", au_load },
    { "m7l/AudioPlayer", "play0", "(II)V", au_play },
    { "m7l/AudioPlayer", "stop0", "(I)V", au_stop },
    { "m7l/AudioPlayer", "free0", "(I)V", au_free },
    { "m7l/AudioPlayer", "playing0", "(I)Z", au_playing },
    { "m7l/AudioPlayer", "volume0", "(II)V", au_volume },
    { "m7l/AudioPlayer", "tone0", "(III)V", au_tone },
    { 0, 0, 0, 0 }
};
