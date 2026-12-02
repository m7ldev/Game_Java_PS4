/*
 * Game Java - picture filters for the phone screen.
 * Scale2x/3x/4x (AdvMAME), Eagle, 2xSaI, Super 2xSaI, Super Eagle (Kreed),
 * xBR (Hyllian, as in FFmpeg's vf_xbr), CRT scanlines and LCD grid.
 * Pixels are 0xAARRGGBB; the result is always opaque.
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "filters.h"

static const struct { const char *name; int f; } g_flt[FLT_COUNT] = {
    { "Off", 1 }, { "Scale2x", 2 }, { "Scale3x", 3 }, { "Scale4x", 4 }, { "Eagle", 2 }, { "2xSaI", 2 },
    { "Super 2xSaI", 2 }, { "Super Eagle", 2 }, { "xBR", 2 }, { "CRT", 2 }, { "LCD", 3 },
};
const char *flt_name(int id) { return id >= 0 && id < FLT_COUNT ? g_flt[id].name : "?"; }
int flt_factor(int id) { return id >= 0 && id < FLT_COUNT ? g_flt[id].f : 1; }

/* a copy with a 2-pixel border repeated from the edge: no bounds checks below */
static uint32_t *g_pad;
static size_t g_padcap;
static int g_pw;
static const uint32_t *padded(const uint32_t *src, int w, int h, int stride)
{
    int pw = w + 4, ph = h + 4;
    size_t n = (size_t)pw * ph;
    if (n > g_padcap) { free(g_pad); g_pad = malloc(n * 4); g_padcap = g_pad ? n : 0; }
    if (!g_pad) return NULL;
    g_pw = pw;
    for (int y = 0; y < ph; y++) {
        int sy = y - 2;
        if (sy < 0) sy = 0;
        if (sy >= h) sy = h - 1;
        const uint32_t *r = src + (size_t)sy * stride;
        uint32_t *o = g_pad + (size_t)y * pw;
        o[0] = o[1] = r[0] | 0xFF000000u;
        for (int x = 0; x < w; x++) o[x + 2] = r[x] | 0xFF000000u;
        o[w + 2] = o[w + 3] = r[w - 1] | 0xFF000000u;
    }
    return g_pad + 2 * pw + 2;      /* (0,0) of the picture */
}
#define P(dx, dy) s[(x) + (dx) + ((y) + (dy)) * pw]

static inline uint32_t avg2(uint32_t a, uint32_t b)
{
    return (((a & 0xFEFEFE) >> 1) + ((b & 0xFEFEFE) >> 1) + (a & b & 0x010101)) | 0xFF000000u;
}
static inline uint32_t avg4(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t x = ((a & 0xFCFCFC) >> 2) + ((b & 0xFCFCFC) >> 2) + ((c & 0xFCFCFC) >> 2) + ((d & 0xFCFCFC) >> 2);
    uint32_t y = (((a & 0x030303) + (b & 0x030303) + (c & 0x030303) + (d & 0x030303)) >> 2) & 0x030303;
    return (x + y) | 0xFF000000u;
}
/* dst + (src - dst) * a / 256, per channel */
static inline uint32_t mixa(uint32_t d, uint32_t s, int a)
{
    uint32_t rb = ((((s & 0xFF00FF) * a) + ((d & 0xFF00FF) * (256 - a))) >> 8) & 0xFF00FF;
    uint32_t g = ((((s & 0xFF00) * a) + ((d & 0xFF00) * (256 - a))) >> 8) & 0xFF00;
    return rb | g | 0xFF000000u;
}
static inline uint32_t dark(uint32_t c, int a) { return mixa(0xFF000000u, c, a); }

/* ---- AdvMAME Scale2x / Scale3x ---- */
static void scale2x(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t E = P(0, 0), B = P(0, -1), H = P(0, 1), D = P(-1, 0), F = P(1, 0);
            if (B != H && D != F) {
                o0[x * 2] = D == B ? D : E;
                o0[x * 2 + 1] = B == F ? F : E;
                o1[x * 2] = D == H ? D : E;
                o1[x * 2 + 1] = H == F ? F : E;
            } else o0[x * 2] = o0[x * 2 + 1] = o1[x * 2] = o1[x * 2 + 1] = E;
        }
    }
}

static void scale3x(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W3 = w * 3;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 3) * W3, *o1 = o0 + W3, *o2 = o1 + W3;
        for (int x = 0; x < w; x++) {
            uint32_t A = P(-1, -1), B = P(0, -1), C = P(1, -1), D = P(-1, 0), E = P(0, 0), F = P(1, 0), G = P(-1, 1), H = P(0, 1), I = P(1, 1);
            uint32_t *a = o0 + x * 3, *b = o1 + x * 3, *c = o2 + x * 3;
            if (B != H && D != F) {
                a[0] = D == B ? D : E;
                a[1] = (D == B && E != C) || (B == F && E != A) ? B : E;
                a[2] = B == F ? F : E;
                b[0] = (D == B && E != G) || (D == H && E != A) ? D : E;
                b[1] = E;
                b[2] = (B == F && E != I) || (H == F && E != C) ? F : E;
                c[0] = D == H ? D : E;
                c[1] = (D == H && E != I) || (H == F && E != G) ? H : E;
                c[2] = H == F ? F : E;
            } else a[0] = a[1] = a[2] = b[0] = b[1] = b[2] = c[0] = c[1] = c[2] = E;
        }
    }
}

/* ---- Eagle ---- */
static void eagle(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t C = P(0, 0), TL = P(-1, -1), T = P(0, -1), TR = P(1, -1), L = P(-1, 0), R = P(1, 0), BL = P(-1, 1), B = P(0, 1), BR = P(1, 1);
            o0[x * 2] = (TL == T && T == L) ? TL : C;
            o0[x * 2 + 1] = (T == TR && TR == R) ? TR : C;
            o1[x * 2] = (L == BL && BL == B) ? BL : C;
            o1[x * 2 + 1] = (R == BR && BR == B) ? BR : C;
        }
    }
}

/* ---- Kreed's 2xSaI family ---- */
static inline int res1(uint32_t A, uint32_t B, uint32_t C, uint32_t D)
{
    int x = 0, y = 0, r = 0;
    if (A == C) x++; else if (B == C) y++;
    if (A == D) x++; else if (B == D) y++;
    if (x <= 1) r++;
    if (y <= 1) r--;
    return r;
}
static inline int res2(uint32_t A, uint32_t B, uint32_t C, uint32_t D)
{
    int x = 0, y = 0, r = 0;
    if (A == C) x++; else if (B == C) y++;
    if (A == D) x++; else if (B == D) y++;
    if (x <= 1) r--;
    if (y <= 1) r++;
    return r;
}

static void sai2x(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t I = P(-1, -1), E = P(0, -1), F = P(1, -1), J = P(2, -1);
            uint32_t G = P(-1, 0), A = P(0, 0), B = P(1, 0), K = P(2, 0);
            uint32_t H = P(-1, 1), C = P(0, 1), D = P(1, 1), L = P(2, 1);
            uint32_t M = P(-1, 2), N = P(0, 2), O = P(1, 2), Pp = P(2, 2);
            uint32_t p0, p1, p2;
            if (A == D && B != C) {
                p0 = ((A == E && B == L) || (A == C && A == F && B != E && B == J)) ? A : avg2(A, B);
                p1 = ((A == G && C == O) || (A == B && A == H && G != C && C == M)) ? A : avg2(A, C);
                p2 = A;
            } else if (B == C && A != D) {
                p0 = ((B == F && A == H) || (B == E && B == D && A != F && A == I)) ? B : avg2(A, B);
                p1 = ((C == H && A == F) || (C == G && C == D && A != H && A == I)) ? C : avg2(A, C);
                p2 = B;
            } else if (A == D && B == C) {
                if (A == B) p0 = p1 = p2 = A;
                else {
                    int r = 0;
                    p1 = avg2(A, C);
                    p0 = avg2(A, B);
                    r += res1(A, B, G, E);
                    r += res2(B, A, K, F);
                    r += res2(B, A, H, N);
                    r += res1(A, B, L, O);
                    p2 = r > 0 ? A : r < 0 ? B : avg4(A, B, C, D);
                }
            } else {
                p2 = avg4(A, B, C, D);
                if (A == C && A == F && B != E && B == J) p0 = A;
                else if (B == E && B == D && A != F && A == I) p0 = B;
                else p0 = avg2(A, B);
                if (A == B && A == H && G != C && C == M) p1 = A;
                else if (C == G && C == D && A != H && A == I) p1 = C;
                else p1 = avg2(A, C);
            }
            (void)Pp;
            o0[x * 2] = A;
            o0[x * 2 + 1] = p0;
            o1[x * 2] = p1;
            o1[x * 2 + 1] = p2;
        }
    }
}

static void super2xsai(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t B0 = P(-1, -1), B1 = P(0, -1), B2 = P(1, -1), B3 = P(2, -1);
            uint32_t c4 = P(-1, 0), c5 = P(0, 0), c6 = P(1, 0), S2 = P(2, 0);
            uint32_t c1 = P(-1, 1), c2 = P(0, 1), c3 = P(1, 1), S1 = P(2, 1);
            uint32_t A0 = P(-1, 2), A1 = P(0, 2), A2 = P(1, 2), A3 = P(2, 2);
            uint32_t p1a, p1b, p2a, p2b;
            if (c2 == c6 && c5 != c3) p2b = p1b = c2;
            else if (c5 == c3 && c2 != c6) p2b = p1b = c5;
            else if (c5 == c3 && c2 == c6) {
                int r = 0;
                r += res1(c6, c5, c1, A1);
                r += res1(c6, c5, c4, B1);
                r += res1(c6, c5, A2, S1);
                r += res1(c6, c5, B2, S2);
                p2b = p1b = r > 0 ? c6 : r < 0 ? c5 : avg2(c5, c6);
            } else {
                if (c6 == c3 && c3 == A1 && c2 != A2 && c3 != A0) p2b = avg4(c3, c3, c3, c2);
                else if (c5 == c2 && c2 == A2 && A1 != c3 && c2 != A3) p2b = avg4(c2, c2, c2, c3);
                else p2b = avg2(c2, c3);
                if (c6 == c3 && c6 == B1 && c5 != B2 && c6 != B0) p1b = avg4(c6, c6, c6, c5);
                else if (c5 == c2 && c5 == B2 && B1 != c6 && c5 != B3) p1b = avg4(c6, c5, c5, c5);
                else p1b = avg2(c5, c6);
            }
            if (c5 == c3 && c2 != c6 && c4 == c5 && c5 != A2) p2a = avg2(c2, c5);
            else if (c5 == c1 && c6 == c5 && c4 != c2 && c5 != A0) p2a = avg2(c2, c5);
            else p2a = c2;
            if (c2 == c6 && c5 != c3 && c1 == c2 && c2 != B2) p1a = avg2(c2, c5);
            else if (c4 == c2 && c3 == c2 && c1 != c5 && c2 != B0) p1a = avg2(c2, c5);
            else p1a = c5;
            o0[x * 2] = p1a;
            o0[x * 2 + 1] = p1b;
            o1[x * 2] = p2a;
            o1[x * 2 + 1] = p2b;
        }
    }
}

static void supereagle(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t B1 = P(0, -1), B2 = P(1, -1);
            uint32_t c4 = P(-1, 0), c5 = P(0, 0), c6 = P(1, 0), S2 = P(2, 0);
            uint32_t c1 = P(-1, 1), c2 = P(0, 1), c3 = P(1, 1), S1 = P(2, 1);
            uint32_t A1 = P(0, 2), A2 = P(1, 2);
            uint32_t p1a, p1b, p2a, p2b;
            if (c2 == c6 && c5 != c3) {
                p1b = p2a = c2;
                p1a = (c1 == c2 || c6 == B2) ? avg4(c2, c2, c2, c5) : avg2(c5, c6);
                p2b = (c6 == S2 || c2 == A1) ? avg4(c2, c2, c2, c3) : avg2(c2, c3);
            } else if (c5 == c3 && c2 != c6) {
                p2b = p1a = c5;
                p1b = (B1 == c5 || c3 == S1) ? avg4(c5, c5, c5, c6) : avg2(c5, c6);
                p2a = (c3 == A2 || c4 == c5) ? avg4(c5, c5, c5, c2) : avg2(c2, c3);
            } else if (c5 == c3 && c2 == c6) {
                int r = 0;
                r += res1(c6, c5, c1, A1);
                r += res1(c6, c5, c4, B1);
                r += res1(c6, c5, A2, S1);
                r += res1(c6, c5, B2, S2);
                if (r > 0) { p1b = p2a = c2; p1a = p2b = avg2(c5, c6); }
                else if (r < 0) { p2b = p1a = c5; p1b = p2a = avg2(c5, c6); }
                else { p2b = p1a = c5; p1b = p2a = c2; }
            } else {
                p2b = p1a = avg2(c2, c6);
                p2b = avg4(c3, c3, c3, p2b);
                p1a = avg4(c5, c5, c5, p1a);
                p2a = p1b = avg2(c5, c3);
                p2a = avg4(c2, c2, c2, p2a);
                p1b = avg4(c6, c6, c6, p1b);
            }
            o0[x * 2] = p1a;
            o0[x * 2 + 1] = p1b;
            o1[x * 2] = p2a;
            o1[x * 2 + 1] = p2b;
        }
    }
}

/* ---- xBR 2x (Hyllian), edge rules as in FFmpeg's vf_xbr ---- */
static inline int32_t to_yuv(uint32_t c)
{
    int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    int y = (299 * r + 587 * g + 114 * b) / 1000;
    int u = (-169 * r - 331 * g + 500 * b) / 1000 + 128;
    int v = (500 * r - 419 * g - 81 * b) / 1000 + 128;
    return (y << 16) | (u << 8) | v;
}
static int32_t *g_yuv;
static size_t g_yuvcap;
static int g_yuv_ok;
static void make_yuv(const uint32_t *s, int pw, int h)
{
    size_t n = (size_t)pw * (h + 4);
    if (n > g_yuvcap) { free(g_yuv); g_yuv = malloc(n * 4); g_yuvcap = g_yuv ? n : 0; }
    g_yuv_ok = g_yuv != NULL;
    if (!g_yuv_ok) return;
    const uint32_t *base = s - 2 * pw - 2;
    for (size_t k = 0; k < n; k++) g_yuv[k] = to_yuv(base[k]);
}
static inline int dfy(int32_t a, int32_t b)
{
    int dy = ((a >> 16) & 255) - ((b >> 16) & 255), du = ((a >> 8) & 255) - ((b >> 8) & 255), dv = (a & 255) - (b & 255);
    return (dy < 0 ? -dy : dy) * 48 + (du < 0 ? -du : du) * 7 + (dv < 0 ? -dv : dv) * 6;
}

#define FILT2(PE, PI, PH, PF, PG, PC, PD, PB, PA, G5, C4, G0, D0, C1, B1, F4, I4, H5, I5, A0, A1, N0, N1, N2, N3) do { \
    if (c_##PE != c_##PH && c_##PE != c_##PF) { \
        const int e = DF(PE, PC) + DF(PE, PG) + DF(PI, H5) + DF(PI, F4) + (DF(PH, PF) << 2); \
        const int i = DF(PH, PD) + DF(PH, I5) + DF(PF, I4) + DF(PF, PB) + (DF(PE, PI) << 2); \
        if (e <= i) { \
            const uint32_t px = DF(PE, PF) <= DF(PE, PH) ? c_##PF : c_##PH; \
            if (e < i && ((!EQ(PF, PB) && !EQ(PH, PD)) || (EQ(PE, PI) && (!EQ(PF, I4) && !EQ(PH, I5))) || EQ(PE, PG) || EQ(PE, PC))) { \
                const int ke = DF(PF, PG), ki = DF(PH, PC); \
                const int left = (ke << 1) <= ki && c_##PE != c_##PG && c_##PD != c_##PG; \
                const int up = ke >= (ki << 1) && c_##PE != c_##PC && c_##PB != c_##PC; \
                if (left && up) { o[N3] = mixa(o[N3], px, 224); o[N2] = mixa(o[N2], px, 64); o[N1] = o[N2]; } \
                else if (left) { o[N3] = mixa(o[N3], px, 192); o[N2] = mixa(o[N2], px, 64); } \
                else if (up) { o[N3] = mixa(o[N3], px, 192); o[N1] = mixa(o[N1], px, 64); } \
                else o[N3] = mixa(o[N3], px, 128); \
            } else o[N3] = mixa(o[N3], px, 128); \
        } \
    } \
} while (0)
#define DF(a, b) dfy(y_##a, y_##b)
#define EQ(a, b) (DF(a, b) < 155)

static void xbr2x(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    if (!g_yuv_ok) { scale2x(s, pw, w, h, d, y0, y1); return; }
    const int32_t *ys = g_yuv + 2 * pw + 2;
    int W2 = w * 2;
#define LD(name, dx, dy) const uint32_t c_##name = s[x + (dx) + (y + (dy)) * pw]; const int32_t y_##name = ys[x + (dx) + (y + (dy)) * pw]
    for (int y = y0; y < y1; y++) {
        uint32_t *r0 = d + (size_t)(y * 2) * W2, *r1 = r0 + W2;
        for (int x = 0; x < w; x++) {
            LD(PE, 0, 0); LD(PB, 0, -1); LD(PH, 0, 1); LD(PD, -1, 0); LD(PF, 1, 0);
            uint32_t o[4] = { c_PE, c_PE, c_PE, c_PE };
            if (!(c_PE == c_PB && c_PE == c_PH && c_PE == c_PD && c_PE == c_PF)) {
                LD(PA, -1, -1); LD(PC, 1, -1); LD(PG, -1, 1); LD(PI, 1, 1);
                LD(A1, -1, -2); LD(B1, 0, -2); LD(C1, 1, -2);
                LD(A0, -2, -1); LD(D0, -2, 0); LD(G0, -2, 1);
                LD(C4, 2, -1); LD(F4, 2, 0); LD(I4, 2, 1);
                LD(G5, -1, 2); LD(H5, 0, 2); LD(I5, 1, 2);
                FILT2(PE, PI, PH, PF, PG, PC, PD, PB, PA, G5, C4, G0, D0, C1, B1, F4, I4, H5, I5, A0, A1, 0, 1, 2, 3);
                FILT2(PE, PC, PF, PB, PI, PA, PH, PD, PG, I4, A1, I5, H5, A0, D0, B1, C1, F4, C4, G5, G0, 2, 0, 3, 1);
                FILT2(PE, PA, PB, PD, PC, PG, PF, PH, PI, C1, G0, C4, F4, G5, H5, D0, A0, B1, A1, I4, I5, 3, 2, 1, 0);
                FILT2(PE, PG, PD, PH, PA, PI, PB, PF, PC, A0, I5, A1, B1, I4, F4, H5, G5, D0, G0, C1, C4, 1, 3, 0, 2);
            }
            r0[x * 2] = o[0];
            r0[x * 2 + 1] = o[1];
            r1[x * 2] = o[2];
            r1[x * 2 + 1] = o[3];
        }
    }
#undef LD
}

/* ---- CRT (scanlines) and LCD (pixel grid) ---- */
static void crt(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W2 = w * 2;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 2) * W2, *o1 = o0 + W2;
        for (int x = 0; x < w; x++) {
            uint32_t c = P(0, 0), r = P(1, 0);
            o0[x * 2] = c;
            o0[x * 2 + 1] = mixa(c, r, 96);
            o1[x * 2] = dark(c, 120);
            o1[x * 2 + 1] = dark(o0[x * 2 + 1], 120);
        }
    }
}

static void lcd(const uint32_t *s, int pw, int w, int h, uint32_t *d, int y0, int y1)
{
    int W3 = w * 3;
    for (int y = y0; y < y1; y++) {
        uint32_t *o0 = d + (size_t)(y * 3) * W3, *o1 = o0 + W3, *o2 = o1 + W3;
        for (int x = 0; x < w; x++) {
            uint32_t c = P(0, 0), e = dark(c, 190), f = dark(c, 150);
            o0[x * 3] = o0[x * 3 + 1] = o1[x * 3] = o1[x * 3 + 1] = c;
            o0[x * 3 + 2] = o1[x * 3 + 2] = e;
            o2[x * 3] = o2[x * 3 + 1] = e;
            o2[x * 3 + 2] = f;
        }
    }
}

/* two steps, so that the rows can be shared between threads:
   flt_prepare (one thread), then flt_rows for parts of the source rows */
static const uint32_t *g_src;
static int g_sw, g_sh;
int flt_prepare(int id, const uint32_t *src, int w, int h, int stride)
{
    g_src = padded(src, w, h, stride);
    g_sw = w;
    g_sh = h;
    if (!g_src) return 0;
    if (id == FLT_XBR) make_yuv(g_src, g_pw, h);
    return 1;
}
void flt_rows(int id, uint32_t *dst, int y0, int y1)
{
    const uint32_t *s = g_src;
    int w = g_sw, h = g_sh, pw = g_pw;
    if (!s) return;
    switch (id) {
    case FLT_SCALE2X: case FLT_SCALE4X: scale2x(s, pw, w, h, dst, y0, y1); break;
    case FLT_SCALE3X: scale3x(s, pw, w, h, dst, y0, y1); break;
    case FLT_EAGLE: eagle(s, pw, w, h, dst, y0, y1); break;
    case FLT_2XSAI: sai2x(s, pw, w, h, dst, y0, y1); break;
    case FLT_SUPER2XSAI: super2xsai(s, pw, w, h, dst, y0, y1); break;
    case FLT_SUPEREAGLE: supereagle(s, pw, w, h, dst, y0, y1); break;
    case FLT_XBR: xbr2x(s, pw, w, h, dst, y0, y1); break;
    case FLT_CRT: crt(s, pw, w, h, dst, y0, y1); break;
    case FLT_LCD: lcd(s, pw, w, h, dst, y0, y1); break;
    default:
        for (int y = y0; y < y1; y++) memcpy(dst + (size_t)y * w, s + (size_t)y * pw, (size_t)w * 4);
        break;
    }
}

void flt_apply(int id, const uint32_t *src, int w, int h, int stride, uint32_t *dst)
{
    if (w <= 0 || h <= 0) return;
    if (id == FLT_SCALE4X) {
        /* Scale2x twice: the first result goes to the end of dst */
        uint32_t *mid = dst + (size_t)w * h * 12;
        if (!flt_prepare(FLT_SCALE2X, src, w, h, stride)) return;
        flt_rows(FLT_SCALE2X, mid, 0, h);
        if (!flt_prepare(FLT_SCALE2X, mid, w * 2, h * 2, w * 2)) return;
        flt_rows(FLT_SCALE2X, dst, 0, h * 2);
        return;
    }
    if (!flt_prepare(id, src, w, h, stride)) return;
    flt_rows(id, dst, 0, h);
}

void flt_xbr(const uint32_t *src, int w, int h, uint32_t *dst)
{
    if (flt_prepare(FLT_XBR, src, w, h, w)) flt_rows(FLT_XBR, dst, 0, h);
}

/* rotate a w x h picture by r * 90 degrees clockwise into dst */
void flt_rotate(const uint32_t *src, int w, int h, int stride, int r, uint32_t *dst)
{
    r &= 3;
    if (r == 0) {
        for (int y = 0; y < h; y++) memcpy(dst + (size_t)y * w, src + (size_t)y * stride, (size_t)w * 4);
    } else if (r == 2) {
        for (int y = 0; y < h; y++) {
            const uint32_t *s = src + (size_t)y * stride;
            uint32_t *o = dst + (size_t)(h - 1 - y) * w + (w - 1);
            for (int x = 0; x < w; x++) *o-- = s[x];
        }
    } else if (r == 1) {
        /* new picture h x w: source (x, y) -> (h - 1 - y, x) */
        for (int y = 0; y < h; y++) {
            const uint32_t *s = src + (size_t)y * stride;
            for (int x = 0; x < w; x++) dst[(size_t)x * h + (h - 1 - y)] = s[x];
        }
    } else {
        /* 270: source (x, y) -> (y, w - 1 - x) */
        for (int y = 0; y < h; y++) {
            const uint32_t *s = src + (size_t)y * stride;
            for (int x = 0; x < w; x++) dst[(size_t)(w - 1 - x) * h + y] = s[x];
        }
    }
}
