/*
 * M7L JAVA - sound: PCM WAV playback and a small General MIDI synthesizer
 * (waveform + envelope voices, noise drums). Output 22050 Hz stereo s16.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <SDL.h>
#include "vm.h"

#define RATE 22050
#define MAXP 48
#define MAXV 28

enum { S_NONE, S_WAV, S_MIDI };

typedef struct { uint32_t t; uint8_t st, d1, d2; } MEv;

typedef struct {
    int type;
    /* wav */
    int16_t *pcm;
    int frames, channels, rate;
    uint64_t pos;           /* 32.32 fixed position in frames */
    uint64_t step;
    /* midi */
    MEv *ev;
    int nev, evi;
    uint32_t len;           /* in samples */
    uint32_t mpos;
    struct { int prog, vol, expr, bend, pan, sustain; } ch[16];
    /* common */
    int playing, loops, volume;
    /* the bytes it was made from, for save states */
    uint8_t *orig;
    int orig_len;
    char otype[32];
} Snd;

typedef struct {
    int on, owner, chan, note, rel;
    uint32_t phase, inc;
    int wave;               /* 0 sine 1 square 2 saw 3 tri 4 noise 5 kick 6 snare 7 hat */
    int env, attack, decay, sustain, release;   /* env in 0..65535 */
    int stage;              /* 0 attack 1 decay 2 sustain 3 release */
    int amp;                /* velocity * channel volume, 0..32767 */
    uint32_t noise;
    int age;
    int sweep;
} Voice;

static Snd g_snd[MAXP];
static Voice g_v[MAXV];
static int16_t g_sine[1024];
static int g_audio_ok;

/* ------------------------------------------------------------------ */
/* locking                                                             */
/* ------------------------------------------------------------------ */
#ifdef M7L_PS2
#include <kernel.h>
#include <audsrv.h>
#include <ps2_audio_driver.h>
#include <unistd.h>
static int g_sema = -1;
#define LOCK() do { if (g_sema >= 0) WaitSema(g_sema); } while (0)
#define UNLOCK() do { if (g_sema >= 0) SignalSema(g_sema); } while (0)
#else
static SDL_AudioDeviceID g_dev;
extern volatile const char *m7l_where;
#define LOCK() do { m7l_where = "audio lock"; if (g_dev) SDL_LockAudioDevice(g_dev); m7l_where = "audio"; } while (0)
#define UNLOCK() do { if (g_dev) SDL_UnlockAudioDevice(g_dev); m7l_where = "vm"; } while (0)
#endif

/* ------------------------------------------------------------------ */
/* loaders                                                             */
/* ------------------------------------------------------------------ */
static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint16_t be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

static int load_wav(Snd *s, const uint8_t *d, int len)
{
    if (len < 44 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return 0;
    int p = 12, fmt = 0, ch = 1, rate = 8000, bits = 16;
    while (p + 8 <= len) {
        uint32_t sz = le32(d + p + 4);
        if (!memcmp(d + p, "fmt ", 4) && p + 24 <= len) {
            fmt = le16(d + p + 8); ch = le16(d + p + 10); rate = le32(d + p + 12); bits = le16(d + p + 22);
        } else if (!memcmp(d + p, "data", 4)) {
            if (sz > (uint32_t)(len - p - 8)) sz = len - p - 8;
            const uint8_t *pcm = d + p + 8;
            if (fmt == 1 && (bits == 16 || bits == 8) && ch >= 1 && ch <= 2) {
                int bps = bits / 8 * ch;
                s->frames = sz / bps;
                s->channels = ch;
                s->rate = rate;
                s->pcm = malloc((size_t)s->frames * ch * 2 + 4);
                for (int i = 0; i < s->frames * ch; i++)
                    s->pcm[i] = bits == 16 ? (int16_t)le16(pcm + i * 2) : (int16_t)((pcm[i] - 128) << 8);
                s->type = S_WAV;
                return 1;
            }
            if (fmt == 0x11 && ch >= 1 && ch <= 2) {
                /* IMA ADPCM */
                static const int idx_tab[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
                static const int steps[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
                int block = 0;
                int q = 12;
                while (q + 8 <= len) { if (!memcmp(d + q, "fmt ", 4)) { block = le16(d + q + 20); break; } q += 8 + le32(d + q + 4); }
                if (block <= 4 * ch) return 0;
                int spb = (block - 4 * ch) * 2 / ch + 1;
                int nb = (sz + block - 1) / block;
                s->pcm = malloc((size_t)nb * spb * ch * 2 + 4);
                int n = 0;
                for (int b = 0; b < nb; b++) {
                    const uint8_t *bp = pcm + b * block;
                    int bl = (int)sz - b * block;
                    if (bl > block) bl = block;
                    if (bl < 4 * ch) break;
                    int pred[2], idx[2];
                    for (int c = 0; c < ch; c++) {
                        pred[c] = (int16_t)le16(bp + c * 4);
                        idx[c] = bp[c * 4 + 2];
                        if (idx[c] > 88) idx[c] = 88;
                        s->pcm[(n) * ch + c] = pred[c];
                    }
                    n++;
                    const uint8_t *dp = bp + 4 * ch;
                    int bytes = bl - 4 * ch;
                    if (ch == 1) {
                        for (int i = 0; i < bytes; i++) {
                            for (int nib = 0; nib < 2; nib++) {
                                int v = nib ? dp[i] >> 4 : dp[i] & 15, st = steps[idx[0]], diff = st >> 3;
                                if (v & 1) diff += st >> 2;
                                if (v & 2) diff += st >> 1;
                                if (v & 4) diff += st;
                                pred[0] += (v & 8) ? -diff : diff;
                                if (pred[0] > 32767) pred[0] = 32767; if (pred[0] < -32768) pred[0] = -32768;
                                idx[0] += idx_tab[v]; if (idx[0] < 0) idx[0] = 0; if (idx[0] > 88) idx[0] = 88;
                                s->pcm[n++] = pred[0];
                            }
                        }
                    } else {
                        for (int i = 0; i + 8 <= bytes; i += 8) {
                            int16_t tmp[2][8];
                            for (int c = 0; c < 2; c++)
                                for (int k = 0; k < 4; k++) {
                                    uint8_t byte = dp[i + c * 4 + k];
                                    for (int nib = 0; nib < 2; nib++) {
                                        int v = nib ? byte >> 4 : byte & 15, st = steps[idx[c]], diff = st >> 3;
                                        if (v & 1) diff += st >> 2;
                                        if (v & 2) diff += st >> 1;
                                        if (v & 4) diff += st;
                                        pred[c] += (v & 8) ? -diff : diff;
                                        if (pred[c] > 32767) pred[c] = 32767; if (pred[c] < -32768) pred[c] = -32768;
                                        idx[c] += idx_tab[v]; if (idx[c] < 0) idx[c] = 0; if (idx[c] > 88) idx[c] = 88;
                                        tmp[c][k * 2 + nib] = pred[c];
                                    }
                                }
                            for (int k = 0; k < 8; k++) { s->pcm[n * 2] = tmp[0][k]; s->pcm[n * 2 + 1] = tmp[1][k]; n++; }
                        }
                    }
                }
                s->frames = n;
                s->channels = ch;
                s->rate = rate;
                s->type = S_WAV;
                return 1;
            }
            return 0;
        }
        p += 8 + sz + (sz & 1);
    }
    return 0;
}

static uint32_t vlq(const uint8_t *d, int *p, int end)
{
    uint32_t v = 0;
    while (*p < end) {
        uint8_t b = d[(*p)++];
        v = (v << 7) | (b & 0x7F);
        if (!(b & 0x80)) break;
    }
    return v;
}

typedef struct { uint32_t tick; int ord; uint8_t st, d1, d2; uint32_t tempo; } RawEv;
static int cmp_raw(const void *a, const void *b)
{
    const RawEv *x = a, *y = b;
    if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
    return x->ord - y->ord;
}

static int load_midi(Snd *s, const uint8_t *d, int len)
{
    if (len < 14 || memcmp(d, "MThd", 4)) return 0;
    int ntrk = be16(d + 10), div = be16(d + 12);
    if (div & 0x8000) div = 480;
    int cap = 4096, n = 0;
    RawEv *ev = malloc(cap * sizeof(RawEv));
    int p = 8 + be32(d + 4);
    for (int tr = 0; tr < ntrk && p + 8 <= len; tr++) {
        if (memcmp(d + p, "MTrk", 4)) break;
        int tl = be32(d + p + 4), q = p + 8, end = p + 8 + tl;
        if (end > len) end = len;
        uint32_t tick = 0;
        uint8_t run = 0;
        while (q < end) {
            tick += vlq(d, &q, end);
            if (q >= end) break;
            uint8_t st = d[q];
            if (st & 0x80) q++; else st = run;
            if (st == 0xFF) {
                uint8_t type = d[q++];
                uint32_t l = vlq(d, &q, end);
                if (type == 0x51 && l == 3) {
                    if (n == cap) { cap *= 2; ev = realloc(ev, cap * sizeof(RawEv)); }
                    ev[n].tick = tick; ev[n].ord = n; ev[n].st = 0xFF; ev[n].d1 = ev[n].d2 = 0;
                    ev[n].tempo = (d[q] << 16) | (d[q + 1] << 8) | d[q + 2];
                    n++;
                }
                q += l;
                continue;
            }
            if (st == 0xF0 || st == 0xF7) { uint32_t l = vlq(d, &q, end); q += l; continue; }
            run = st;
            int hi = st & 0xF0;
            uint8_t d1 = d[q++], d2 = 0;
            if (hi != 0xC0 && hi != 0xD0) d2 = d[q++];
            if (n == cap) { cap *= 2; ev = realloc(ev, cap * sizeof(RawEv)); }
            ev[n].tick = tick; ev[n].ord = n; ev[n].st = st; ev[n].d1 = d1; ev[n].d2 = d2; ev[n].tempo = 0;
            n++;
        }
        p = end;
    }
    qsort(ev, n, sizeof(RawEv), cmp_raw);
    s->ev = malloc((n + 1) * sizeof(MEv));
    double tempo = 500000.0, t = 0;
    uint32_t last = 0;
    int k = 0;
    for (int i = 0; i < n; i++) {
        t += (ev[i].tick - last) * tempo / div / 1000000.0 * RATE;
        last = ev[i].tick;
        if (ev[i].st == 0xFF) { tempo = ev[i].tempo; continue; }
        s->ev[k].t = (uint32_t)t;
        s->ev[k].st = ev[i].st;
        s->ev[k].d1 = ev[i].d1;
        s->ev[k].d2 = ev[i].d2;
        k++;
    }
    free(ev);
    s->nev = k;
    s->len = (uint32_t)t + RATE / 4;
    s->type = S_MIDI;
    return 1;
}

/* ------------------------------------------------------------------ */
/* synth                                                               */
/* ------------------------------------------------------------------ */
typedef struct { int wave, attack, decay, sustain, release, level; } Instr;

/* per GM family (program / 8) */
static const Instr g_fam[16] = {
    { 3, 30, 300, 25, 120, 100 },   /* piano */
    { 0, 5, 200, 0, 150, 90 },      /* chromatic percussion */
    { 1, 10, 50, 85, 60, 60 },      /* organ */
    { 2, 5, 400, 20, 100, 70 },     /* guitar */
    { 3, 5, 300, 60, 80, 120 },     /* bass */
    { 2, 120, 200, 80, 200, 60 },   /* strings */
    { 2, 150, 200, 80, 250, 60 },   /* ensemble */
    { 2, 40, 150, 75, 100, 65 },    /* brass */
    { 1, 30, 100, 80, 80, 55 },     /* reed */
    { 0, 40, 100, 85, 100, 90 },    /* pipe */
    { 1, 5, 100, 70, 80, 55 },      /* synth lead */
    { 2, 300, 300, 80, 400, 50 },   /* synth pad */
    { 2, 50, 300, 60, 300, 55 },    /* synth fx */
    { 3, 5, 300, 30, 150, 80 },     /* ethnic */
    { 0, 2, 150, 0, 100, 90 },      /* percussive */
    { 4, 20, 300, 30, 200, 40 },    /* sound fx */
};

static uint32_t note_inc(int note, int bend)
{
    double f = 440.0 * pow(2.0, (note - 69 + bend / 4096.0) / 12.0);
    return (uint32_t)(f * 4294967296.0 / RATE);
}

static int ms_rate(int ms) { if (ms < 1) ms = 1; return 65535 * 1000 / (ms * RATE) + 1; }

static Voice *alloc_voice(void)
{
    Voice *best = NULL;
    for (int i = 0; i < MAXV; i++) if (!g_v[i].on) return &g_v[i];
    for (int i = 0; i < MAXV; i++) {
        Voice *v = &g_v[i];
        if (!best || (v->rel && !best->rel) || (v->rel == best->rel && v->age > best->age)) best = v;
    }
    return best;
}

static void note_on(int owner, Snd *s, int ch, int note, int vel)
{
    Voice *v = alloc_voice();
    memset(v, 0, sizeof(*v));
    v->on = 1;
    v->owner = owner;
    v->chan = ch;
    v->note = note;
    int amp;
    if (ch == 9) {
        /* drums */
        v->noise = 0x12345 + note * 977;
        if (note == 35 || note == 36) { v->wave = 5; v->inc = note_inc(45, 0); v->attack = 65535; v->decay = ms_rate(180); v->sustain = 0; v->sweep = 1; amp = 140; }
        else if (note == 38 || note == 40 || note == 37 || note == 39) { v->wave = 6; v->inc = note_inc(60, 0); v->attack = 65535; v->decay = ms_rate(170); amp = 90; }
        else if (note == 42 || note == 44 || note == 46) { v->wave = 7; v->attack = 65535; v->decay = ms_rate(note == 46 ? 250 : 60); amp = 45; }
        else if (note == 49 || note == 51 || note == 52 || note == 55 || note == 57 || note == 59) { v->wave = 7; v->attack = 65535; v->decay = ms_rate(700); amp = 40; }
        else if (note >= 41 && note <= 50) { v->wave = 5; v->inc = note_inc(note + 5, 0); v->attack = 65535; v->decay = ms_rate(220); v->sweep = 1; amp = 110; }
        else { v->wave = 6; v->inc = note_inc(note, 0); v->attack = 65535; v->decay = ms_rate(120); amp = 60; }
        v->release = ms_rate(60);
        v->sustain = 0;
    } else {
        const Instr *in = &g_fam[(s->ch[ch].prog >> 3) & 15];
        v->wave = in->wave;
        v->inc = note_inc(note, s->ch[ch].bend);
        v->attack = ms_rate(in->attack);
        v->decay = ms_rate(in->decay);
        v->sustain = in->sustain * 65535 / 100;
        v->release = ms_rate(in->release);
        amp = in->level;
    }
    v->amp = amp * vel / 127 * s->ch[ch].vol / 127 * s->ch[ch].expr / 127;
}

static void note_off(int owner, int ch, int note)
{
    for (int i = 0; i < MAXV; i++) {
        Voice *v = &g_v[i];
        if (v->on && v->owner == owner && v->chan == ch && v->note == note && !v->rel) { v->rel = 1; v->stage = 3; }
    }
}

static void midi_event(int owner, Snd *s, MEv *e)
{
    int ch = e->st & 15;
    switch (e->st & 0xF0) {
    case 0x90: if (e->d2) { note_on(owner, s, ch, e->d1, e->d2); break; } /* fall through */
    case 0x80: note_off(owner, ch, e->d1); break;
    case 0xB0:
        if (e->d1 == 7) s->ch[ch].vol = e->d2;
        else if (e->d1 == 11) s->ch[ch].expr = e->d2;
        else if (e->d1 == 10) s->ch[ch].pan = e->d2;
        else if (e->d1 == 120 || e->d1 == 123)
            for (int i = 0; i < MAXV; i++) if (g_v[i].on && g_v[i].owner == owner && g_v[i].chan == ch) g_v[i].stage = 3, g_v[i].rel = 1;
        break;
    case 0xC0: s->ch[ch].prog = e->d1; break;
    case 0xE0: {
        int b = ((e->d2 << 7) | e->d1) - 8192;
        s->ch[ch].bend = b * 2 * 4096 / 8192;    /* +-2 semitones in 1/4096 */
        for (int i = 0; i < MAXV; i++) {
            Voice *v = &g_v[i];
            if (v->on && v->owner == owner && v->chan == ch && ch != 9) v->inc = note_inc(v->note, s->ch[ch].bend);
        }
        break;
    }
    }
}

static void midi_reset(Snd *s)
{
    for (int c = 0; c < 16; c++) { s->ch[c].prog = 0; s->ch[c].vol = 100; s->ch[c].expr = 127; s->ch[c].bend = 0; s->ch[c].pan = 64; }
    s->mpos = 0;
    s->evi = 0;
}

static inline int voice_sample(Voice *v)
{
    uint32_t ph = v->phase;
    int x;
    switch (v->wave) {
    case 0: x = g_sine[ph >> 22]; break;
    case 1: x = (ph & 0x80000000u) ? 9000 : -9000; break;
    case 2: x = (int)(ph >> 16) - 32768; x = x * 9 / 32; break;
    case 3: { int k = (int)(ph >> 16); x = k < 32768 ? k * 2 - 32768 : (65535 - k) * 2 - 32768; x = x / 2; break; }
    case 5: x = g_sine[ph >> 22]; break;
    case 6: v->noise = v->noise * 1103515245u + 12345u; x = ((int)(v->noise >> 16) - 32768) / 3 + g_sine[ph >> 22] / 3; break;
    default: v->noise = v->noise * 1103515245u + 12345u; x = ((int)(v->noise >> 16) - 32768) / 2; break;
    }
    v->phase += v->inc;
    if (v->sweep && v->inc > 2000000) v->inc -= v->inc >> 11;
    /* envelope */
    switch (v->stage) {
    case 0: v->env += v->attack; if (v->env >= 65535) { v->env = 65535; v->stage = 1; } break;
    case 1: v->env -= v->decay; if (v->env <= v->sustain) { v->env = v->sustain; v->stage = 2; } if (v->env <= 0 && !v->sustain) { v->env = 0; v->on = 0; } break;
    case 2: break;
    default: v->env -= v->release; if (v->env <= 0) { v->env = 0; v->on = 0; } break;
    }
    v->age++;
    return (x * (v->env >> 4) >> 12) * v->amp / 160;
}

/* menu sounds (ui.c) and pause: while the game menu is open the game's
   sounds and music stop where they are; menu sounds still play */
static const int16_t *g_ui_pcm;
static int g_ui_len, g_ui_pos;
volatile int snd_game_paused;
int snd_game_volume = 100;

static void mix(int16_t *out, int frames)
{
    static int32_t acc[2048 * 2];
    if (frames > 2048) frames = 2048;
    memset(acc, 0, frames * 2 * sizeof(int32_t));
    if (!snd_game_paused) {
    for (int p = 0; p < MAXP; p++) {
        Snd *s = &g_snd[p];
        if (!s->playing) continue;
        int vol = s->volume * 256 / 100;
        if (s->type == S_WAV) {
            for (int i = 0; i < frames; i++) {
                uint32_t f = (uint32_t)(s->pos >> 32);
                if ((int)f >= s->frames) {
                    if (s->loops < 0 || --s->loops > 0) { s->pos = 0; f = 0; }
                    else { s->playing = 0; break; }
                }
                int l, r;
                if (s->channels == 2) { l = s->pcm[f * 2]; r = s->pcm[f * 2 + 1]; }
                else l = r = s->pcm[f];
                acc[i * 2] += l * vol >> 8;
                acc[i * 2 + 1] += r * vol >> 8;
                s->pos += s->step;
            }
        } else if (s->type == S_MIDI) {
            for (int i = 0; i < frames; i++) {
                while (s->evi < s->nev && s->ev[s->evi].t <= s->mpos) midi_event(p, s, &s->ev[s->evi++]);
                s->mpos++;
                if (s->mpos >= s->len) {
                    for (int k = 0; k < MAXV; k++) if (g_v[k].owner == p) g_v[k].on = 0;
                    if (s->loops < 0 || --s->loops > 0) midi_reset(s);
                    else { s->playing = 0; break; }
                }
            }
        }
    }
    /* synth voices: render into the accumulator */
    for (int k = 0; k < MAXV; k++) {
        Voice *v = &g_v[k];
        if (!v->on) continue;
        Snd *s = &g_snd[v->owner];
        int vol = s->volume * 256 / 100;
        int pan = s->ch[v->chan].pan;
        int lv = vol * (127 - pan / 2) / 127, rv = vol * (64 + pan / 2) / 127;
        for (int i = 0; i < frames && v->on; i++) {
            int x = voice_sample(v);
            acc[i * 2] += x * lv >> 8;
            acc[i * 2 + 1] += x * rv >> 8;
        }
    }
    if (snd_game_volume < 100) {
        int gv = snd_game_volume < 0 ? 0 : snd_game_volume * 256 / 100;
        for (int i = 0; i < frames * 2; i++) acc[i] = acc[i] * gv >> 8;
    }
    }
    if (g_ui_pcm) {
        for (int i = 0; i < frames && g_ui_pos < g_ui_len; i++, g_ui_pos++) {
            acc[i * 2] += g_ui_pcm[g_ui_pos];
            acc[i * 2 + 1] += g_ui_pcm[g_ui_pos];
        }
        if (g_ui_pos >= g_ui_len) g_ui_pcm = NULL;
    }
    for (int i = 0; i < frames * 2; i++) {
        int x = acc[i];
        out[i] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
    }
}

/* ------------------------------------------------------------------ */
/* output                                                              */
/* ------------------------------------------------------------------ */
#ifdef M7L_PS2
static int16_t g_buf[512 * 2];
static void audio_thread(void *arg)
{
    (void)arg;
    for (;;) {
        int bytes = sizeof(g_buf);
        if (audsrv_available() < bytes) { usleep(4000); continue; }
        WaitSema(g_sema);
        mix(g_buf, 512);
        SignalSema(g_sema);
        audsrv_play_audio((char *)g_buf, bytes);
    }
}
#else
volatile unsigned g_audio_cbs;    /* callbacks so far (PS3 log heartbeat) */
static void SDLCALL audio_cb(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    g_audio_cbs++;
    mix((int16_t *)stream, len / 4);
}
#endif

void snd_ui_play(const int16_t *pcm, int frames)
{
    if (!g_audio_ok) return;
    LOCK();
    g_ui_pcm = pcm;
    g_ui_len = frames;
    g_ui_pos = 0;
    UNLOCK();
}

void snd_pause_game(int on)
{
    LOCK();
    snd_game_paused = on;
    UNLOCK();
}

void snd_init(void)
{
    static int started;
#ifdef M7L_NO_SOUND
    return;     /* build without sound (PS3 testing) */
#endif
    if (started) return;    /* the game list may have opened it already */
    started = 1;
    for (int i = 0; i < 1024; i++) g_sine[i] = (int16_t)(sin(i * 2 * M_PI / 1024) * 12000);
#ifdef M7L_PS2
    if (init_audio_driver() < 0) return;
    struct audsrv_fmt_t fmt = { RATE, 16, 2 };
    if (audsrv_set_format(&fmt) != 0) return;
    audsrv_set_volume(MAX_VOLUME);
    ee_sema_t sm = { 0 };
    sm.init_count = 1; sm.max_count = 1;
    g_sema = CreateSema(&sm);
    static unsigned char stack[0x8000] __attribute__((aligned(16)));
    extern void *_gp;
    ee_thread_t th = { 0 };
    th.func = (void *)audio_thread;
    th.stack = stack;
    th.stack_size = sizeof(stack);
    th.gp_reg = &_gp;
    th.initial_priority = 40;
    int id = CreateThread(&th);
    if (id < 0) return;
    StartThread(id, NULL);
    g_audio_ok = 1;
#else
#ifdef M7L_PS3
    void m7l_dbg(const char *msg);
    m7l_dbg("audio: init");
#endif
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
#ifdef M7L_PS3
        m7l_dbg("audio: SDL audio init failed");
#endif
        return;
    }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audio_cb;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
#ifdef M7L_PS3
    {
        char b[160];
        snprintf(b, sizeof(b), "audio: open %s (%d Hz, %d ch, format 0x%x, %d samples)", g_dev ? "ok" : SDL_GetError(),
                 have.freq, have.channels, have.format, have.samples);
        m7l_dbg(b);
    }
#endif
    if (!g_dev) return;
    SDL_PauseAudioDevice(g_dev, 0);
    g_audio_ok = 1;
#endif
}

int snd_load(const uint8_t *d, int len, const char *type)
{
    (void)type;
    LOCK();
    int h = -1;
    for (int i = 0; i < MAXP; i++) if (g_snd[i].type == S_NONE) { h = i; break; }
    if (h >= 0) {
        Snd *s = &g_snd[h];
        memset(s, 0, sizeof(*s));
        s->volume = 100;
        if (!load_wav(s, d, len) && !load_midi(s, d, len)) h = -1;
        else {
            if (s->type == S_WAV) s->step = ((uint64_t)s->rate << 32) / RATE;
            s->orig = malloc(len);
            if (s->orig) { memcpy(s->orig, d, len); s->orig_len = len; }
            snprintf(s->otype, sizeof(s->otype), "%s", type ? type : "");
        }
    }
    UNLOCK();
    return h;
}

void snd_play(int h, int loops)
{
    if (h < 0 || h >= MAXP) return;
    LOCK();
    Snd *s = &g_snd[h];
    if (s->type != S_NONE) {
        for (int k = 0; k < MAXV; k++) if (g_v[k].owner == h) g_v[k].on = 0;
        s->pos = 0;
        if (s->type == S_MIDI) midi_reset(s);
        s->loops = loops == 0 ? 1 : loops;
        s->playing = 1;
    }
    UNLOCK();
}

void snd_stop(int h)
{
    if (h < 0 || h >= MAXP) return;
    LOCK();
    g_snd[h].playing = 0;
    for (int k = 0; k < MAXV; k++) if (g_v[k].owner == h) g_v[k].on = 0;
    UNLOCK();
}

void snd_free(int h)
{
    if (h < 0 || h >= MAXP) return;
    LOCK();
    Snd *s = &g_snd[h];
    s->playing = 0;
    for (int k = 0; k < MAXV; k++) if (g_v[k].owner == h) g_v[k].on = 0;
    free(s->pcm);
    free(s->ev);
    free(s->orig);
    memset(s, 0, sizeof(*s));
    UNLOCK();
}

/* save states: the sounds the game has made, by handle (the game keeps the
   handles), with volume and whether looping music was playing */
int snd_ss_write(FILE *f)
{
    int32_t n = 0;
    for (int i = 0; i < MAXP; i++) if (g_snd[i].type != S_NONE && g_snd[i].orig) n++;
    if (fwrite(&n, 4, 1, f) != 1) return 0;
    for (int i = 0; i < MAXP; i++) {
        Snd *s = &g_snd[i];
        if (s->type == S_NONE || !s->orig) continue;
        int32_t v[5] = { i, s->orig_len, s->volume, s->playing && s->loops < 0, 0 };
        fwrite(v, 4, 5, f);
        fwrite(s->otype, 1, sizeof(s->otype), f);
        if (fwrite(s->orig, 1, s->orig_len, f) != (size_t)s->orig_len) return 0;
    }
    return 1;
}
/* returns the bytes used, 0 on a bad record */
size_t snd_ss_read(const uint8_t *p, size_t len)
{
    size_t pos = 0;
#define TAKE(dst, n) do { if (pos + (n) > len) return 0; memcpy((dst), p + pos, (n)); pos += (n); } while (0)
    int32_t n;
    TAKE(&n, 4);
    if (n < 0 || n > MAXP) return 0;
    for (int k = 0; k < n; k++) {
        int32_t v[5];
        char type[32];
        TAKE(v, 20);
        TAKE(type, 32);
        type[31] = 0;
        if (v[0] < 0 || v[0] >= MAXP || v[1] < 0 || (size_t)v[1] > len - pos) return 0;
        uint8_t *d = malloc(v[1] + 1);
        if (!d) return 0;
        memcpy(d, p + pos, v[1]);
        pos += v[1];
        LOCK();
        Snd *s = &g_snd[v[0]];
        if (s->type != S_NONE) { free(s->pcm); free(s->ev); free(s->orig); memset(s, 0, sizeof(*s)); }
        s->volume = v[2];
        if (load_wav(s, d, v[1]) || load_midi(s, d, v[1])) {
            if (s->type == S_WAV) s->step = ((uint64_t)s->rate << 32) / RATE;
            s->orig = d;
            s->orig_len = v[1];
            snprintf(s->otype, sizeof(s->otype), "%s", type);
            s->volume = v[2];
            d = NULL;
        } else memset(s, 0, sizeof(*s));
        UNLOCK();
        free(d);
        if (v[3]) snd_play(v[0], -1);       /* looping music: on again */
    }
#undef TAKE
    return pos;
}

int snd_playing(int h) { return h >= 0 && h < MAXP && g_snd[h].playing; }
void snd_volume(int h, int v) { if (h >= 0 && h < MAXP) g_snd[h].volume = v < 0 ? 0 : v > 100 ? 100 : v; }

/* offline render for tests: M7L_WAVOUT */
void snd_debug_render(const char *path, int seconds)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int n = RATE * seconds;
    int16_t buf[1024];
    uint8_t hdr[44] = "RIFF....WAVEfmt ";
    uint32_t v;
    v = 36 + n * 4; memcpy(hdr + 4, &v, 4);
    v = 16; memcpy(hdr + 16, &v, 4);
    uint16_t s16 = 1; memcpy(hdr + 20, &s16, 2);
    s16 = 2; memcpy(hdr + 22, &s16, 2);
    v = RATE; memcpy(hdr + 24, &v, 4);
    v = RATE * 4; memcpy(hdr + 28, &v, 4);
    s16 = 4; memcpy(hdr + 32, &s16, 2);
    s16 = 16; memcpy(hdr + 34, &s16, 2);
    memcpy(hdr + 36, "data", 4);
    v = n * 4; memcpy(hdr + 40, &v, 4);
    fwrite(hdr, 1, 44, f);
    for (int i = 0; i < n; i += 512) { mix(buf, 512); fwrite(buf, 4, 512, f); }
    fclose(f);
}
