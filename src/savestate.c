/*
 * Game Java - save states: the whole running game (objects, classes, threads,
 * sounds, the game's own save records) written to one file and continued
 * later in a fresh start of the app.
 *
 * Saving happens between bytecodes (from the game menu, called by the
 * scheduler's poll), so every thread is at a clean point. Loading happens at
 * the start, after vm_init and before the game's main thread would be made:
 * the classes are loaded again by name, the objects are made again and the
 * pointers between them are put back. The file is checked completely before
 * anything in the VM is changed, so a bad file just means "new game".
 *
 * Developed by Mishal Al-Wahaibi - M7L team.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include "vm.h"

#define SS_MAGIC "M7LSAVE1"
#define SS_VERSION 1
#define SS_FILE "m7l_state.sav"

extern char g_rms_dir[512];
extern char vm_game_path[1024];
int snd_ss_write(FILE *f);
size_t snd_ss_read(const uint8_t *p, size_t len);
void midp_after_restore(void);
void m7l_dbg(const char *msg);

static void ss_log(const char *fmt, const char *a, long b)
{
    char m[300];
    snprintf(m, sizeof(m), fmt, a, b);
    vm_log("%s\n", m);
#if defined(M7L_PS3) || defined(M7L_PS4)
    m7l_dbg(m);
#endif
}

static long file_size(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 ? (long)st.st_size : -1;
}

/* <folder of the game>/rms/<game name>/m7l_state.sav */
static void state_path(const char *game_path, char *out, int n)
{
    char dir[512], name[256];
    snprintf(dir, sizeof(dir), "%s", game_path);
    char *sl = strrchr(dir, '/');
    snprintf(name, sizeof(name), "%s", sl ? sl + 1 : dir);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    if (sl) *sl = 0; else strcpy(dir, ".");
    snprintf(out, n, "%s/rms/%.200s/" SS_FILE, dir, name);
}

int ss_exists(const char *game_path, char *when, int n)
{
    char p[800];
    state_path(game_path, p, sizeof(p));
    struct stat st;
    if (stat(p, &st) != 0 || st.st_size < 64) { if (n > 0) when[0] = 0; return 0; }
    if (n > 0) {
        time_t t = st.st_mtime;
        struct tm *tm = localtime(&t);
        if (tm) strftime(when, n, "%Y-%m-%d  %H:%M", tm); else when[0] = 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* pointer -> id                                                       */
/* ------------------------------------------------------------------ */
static void **g_keys;
static int32_t *g_vals;
static size_t g_mcap;
static size_t hp(const void *p) { uintptr_t x = (uintptr_t)p; x ^= x >> 17; x *= 0x9E3779B1u; return (size_t)x; }
static int map_init(size_t n)
{
    g_mcap = 1024;
    while (g_mcap < n * 2 + 16) g_mcap *= 2;
    g_keys = calloc(g_mcap, sizeof(void *));
    g_vals = calloc(g_mcap, sizeof(int32_t));
    return g_keys && g_vals;
}
static void map_put(void *p, int32_t id)
{
    size_t h = hp(p) & (g_mcap - 1);
    while (g_keys[h]) h = (h + 1) & (g_mcap - 1);
    g_keys[h] = p;
    g_vals[h] = id;
}
static int32_t map_get(const void *p)
{
    if (!p) return 0;
    size_t h = hp(p) & (g_mcap - 1);
    while (g_keys[h]) {
        if (g_keys[h] == p) return g_vals[h];
        h = (h + 1) & (g_mcap - 1);
    }
    return 0;
}
static void map_free(void) { free(g_keys); free(g_vals); g_keys = NULL; g_vals = NULL; g_mcap = 0; }

/* ------------------------------------------------------------------ */
/* save                                                                */
/* ------------------------------------------------------------------ */
static FILE *g_f;
static int g_werr;
static void w32(int32_t v) { if (fwrite(&v, 4, 1, g_f) != 1) g_werr = 1; }
static void w64(int64_t v) { if (fwrite(&v, 8, 1, g_f) != 1) g_werr = 1; }
static void wbytes(const void *p, size_t n) { if (n && fwrite(p, 1, n, g_f) != n) g_werr = 1; }
static void wstr(const char *s) { int32_t l = (int32_t)strlen(s); w32(l); wbytes(s, l); }

static int thread_index(JThread *t)
{
    int i = 0;
    for (JThread *x = vm_threads; x; x = x->next, i++) if (x == t) return i;
    return -1;
}

int ss_save(int jw, int jh, int64_t now_ms)
{
    char path[700], tmp[720];
    snprintf(path, sizeof(path), "%s/" SS_FILE, g_rms_dir);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    vm_gc();
    /* classes, oldest first */
    int nc = 0;
    for (Class *c = vm_class_list(); c; c = c->next) nc++;
    Class **cls = malloc((nc + 1) * sizeof(Class *));
    if (!cls) return 0;
    {
        int i = nc;
        for (Class *c = vm_class_list(); c; c = c->next) cls[--i] = c;
        for (i = 0; i < nc; i++) cls[i]->ssidx = i;
    }
    /* objects */
    size_t cap;
    void **tab = vm_obj_table(&cap);
    size_t no = 0;
    for (size_t i = 0; i < cap; i++) if (tab[i]) no++;
    Object **objs = malloc((no + 1) * sizeof(Object *));
    if (!objs || !map_init(no)) { free(cls); free(objs); map_free(); return 0; }
    no = 0;
    for (size_t i = 0; i < cap; i++) if (tab[i]) { objs[no] = tab[i]; map_put(tab[i], (int32_t)(no + 1)); no++; }
    Class *jlc = vm_find_class("java/lang/Class");
    int vmref = jlc ? vm_field_slot(jlc, "vmref") : -1;
    int nth = 0;
    for (JThread *t = vm_threads; t; t = t->next) nth++;
    int nint;
    Object **interned = vm_interned_list(&nint);

    g_f = fopen(tmp, "wb");
    if (!g_f) { free(cls); free(objs); map_free(); return 0; }
    g_werr = 0;
    wbytes(SS_MAGIC, 8);
    w32(SS_VERSION);
    w32(jw);
    w32(jh);
    w64(now_ms);
    w64((int64_t)file_size(vm_game_path));
    w32(nc);
    w32((int32_t)no);
    w32(nth);
    w32(nint);
    w32(vm_get_next_tid());
    /* classes */
    for (int i = 0; i < nc; i++) {
        Class *c = cls[i];
        wstr(c->name);
        w32(c->state);
        w32(c->init_thread ? thread_index(c->init_thread) : -1);
        w32(map_get(c->jclass));
        w32(c->is_array ? -1 : c->inst_slots);
        w32(c->nstatics);
        for (int k = 0; k < c->nstatics; k++) {
            if (c->static_refmap[k]) w64(map_get(c->statics[k].a));
            else w64(c->statics[k].j);
        }
    }
    /* objects */
    for (size_t i = 0; i < no; i++) {
        Object *o = objs[i];
        Class *c = o->cls;
        w32(c->ssidx);
        w32((int32_t)o->hash);
        if (o->mon && (o->mon->owner || o->mon->count)) { w32(thread_index(o->mon->owner)); w32(o->mon->count); }
        else { w32(-2); w32(0); }
        if (c->is_array) {
            Array *a = (Array *)o;
            w32(a->length);
            if (c->etype == 'L' || c->etype == '[') for (int k = 0; k < a->length; k++) w32(map_get(a->u.a[k]));
            else wbytes(&a->u, (size_t)c->esize * a->length);
        } else {
            for (int k = 0; k < c->inst_slots; k++) {
                if (c->refmap[k]) w64(map_get(o->fields[k].a));
                else if (c == jlc && k == vmref) w64(o->fields[k].a ? ((Class *)o->fields[k].a)->ssidx : -1);
                else w64(o->fields[k].j);
            }
        }
    }
    /* threads */
    for (JThread *t = vm_threads; t; t = t->next) {
        w32(t->id);
        w32(map_get(t->jthread));
        w32(t->state);
        w64(t->wake_at);
        w32(map_get(t->wait_obj));
        w32(t->wait_count);
        w32(t->daemon);
        w32(map_get(t->exc));
        w32(t->block_ret ? (int32_t)(t->block_ret - t->stack) : -1);
        w32(t->fp);
        int nslots = 0;
        for (int f = 0; f < t->fp; f++) {
            Frame *fr = &t->frames[f];
            w32(fr->m->owner->ssidx);
            w32((int32_t)(fr->m - fr->m->owner->methods));
            w32(fr->m->code ? (int32_t)(fr->pc - fr->m->code) : 0);
            w32((int32_t)(fr->locals - t->stack));
            w32((int32_t)(fr->sp - t->stack));
            w32(map_get(fr->ret_override));
            w32(fr->clinit ? fr->clinit->ssidx : -1);
            w32(map_get(fr->sync));
        }
        if (t->fp > 0 && t->state != TS_DEAD) {
            Frame *top = &t->frames[t->fp - 1];
            Slot *e = top->sp, *lim = top->locals + top->m->max_locals + top->m->max_stack;
            if (e < lim) e = lim;
            if (e > t->stack + STACK_SLOTS) e = t->stack + STACK_SLOTS;
            nslots = (int)(e - t->stack);
        }
        w32(nslots);
        for (int k = 0; k < nslots; k++) {
            /* the stack has no types: a value that is a live object is a reference */
            void *p = t->stack[k].a;
            if (p && vm_is_object(p)) { w32(1); w32(map_get(p)); }
            else { w32(0); w64(t->stack[k].j); }
        }
    }
    /* interned strings */
    for (int i = 0; i < nint; i++) w32(map_get(interned[i]));
    /* the game's own save records (RecordStore files) */
    {
        DIR *d = opendir(g_rms_dir);
        char names[64][256];
        int nr = 0;
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) && nr < 64) {
                size_t l = strlen(e->d_name);
                if (l > 4 && !strcmp(e->d_name + l - 4, ".rms")) snprintf(names[nr++], 256, "%s", e->d_name);
            }
            closedir(d);
        }
        w32(nr);
        for (int i = 0; i < nr; i++) {
            char p[800];
            snprintf(p, sizeof(p), "%s/%s", g_rms_dir, names[i]);
            FILE *rf = fopen(p, "rb");
            long n = 0;
            uint8_t *buf = NULL;
            if (rf) {
                fseek(rf, 0, SEEK_END);
                n = ftell(rf);
                fseek(rf, 0, SEEK_SET);
                buf = malloc(n > 0 ? n : 1);
                if (!buf || (n > 0 && fread(buf, 1, n, rf) != (size_t)n)) n = 0;
                fclose(rf);
            }
            wstr(names[i]);
            w32((int32_t)n);
            wbytes(buf, n);
            free(buf);
        }
    }
    /* sounds */
    if (!snd_ss_write(g_f)) g_werr = 1;
    wbytes("END!", 4);
    if (fclose(g_f) != 0) g_werr = 1;
    g_f = NULL;
    free(cls);
    free(objs);
    map_free();
    if (g_werr) { remove(tmp); ss_log("save: write failed %s", path, 0); return 0; }
    remove(path);
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    ss_log("save: %s (%ld bytes)", path, file_size(path));
    return 1;
}

/* ------------------------------------------------------------------ */
/* load                                                                */
/* ------------------------------------------------------------------ */
static const uint8_t *g_p, *g_end;
static int g_bad;
static int32_t r32(void) { int32_t v = 0; if (g_p + 4 > g_end) { g_bad = 1; return 0; } memcpy(&v, g_p, 4); g_p += 4; return v; }
static int64_t r64(void) { int64_t v = 0; if (g_p + 8 > g_end) { g_bad = 1; return 0; } memcpy(&v, g_p, 8); g_p += 8; return v; }
static const uint8_t *rbytes(size_t n) { if (n > (size_t)(g_end - g_p)) { g_bad = 1; return NULL; } const uint8_t *q = g_p; g_p += n; return q; }

typedef struct { int32_t cls, hash, mon_owner, mon_count, len; const uint8_t *data; } ORec;
static Object *obj_of(Object **objs, int no, int32_t id) { return id > 0 && id <= no ? objs[id] : NULL; }

/* 1 = the game continues from the save; 0 = start a new game (nothing was changed) */
int ss_load(const char *game_path, int jw, int jh, int64_t *now_ms)
{
    char path[800];
    state_path(game_path, path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long fl = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = fl > 64 ? malloc(fl) : NULL;
    if (!buf || fread(buf, 1, fl, f) != (size_t)fl) { fclose(f); free(buf); return 0; }
    fclose(f);
    g_p = buf;
    g_end = buf + fl;
    g_bad = 0;
    Class **cls = NULL;
    ORec *rec = NULL;
    Object **objs = NULL;
    const char *why = "bad file";
    const uint8_t *m = rbytes(8);
    if (!m || memcmp(m, SS_MAGIC, 8) || r32() != SS_VERSION) goto fail;
    if (r32() != jw || r32() != jh) { why = "other phone screen size"; goto fail; }
    int64_t now = r64();
    if (r64() != (int64_t)file_size(vm_game_path)) { why = "the game file changed"; goto fail; }
    int nc = r32(), no = r32(), nth = r32(), nint = r32(), next_tid = r32();
    if (g_bad || nc <= 0 || nc > 100000 || no < 0 || no > 20000000 || nth < 0 || nth > 1000 || nint < 0) goto fail;
    /* 1. classes, by name (loaded now if needed; nothing is initialised) */
    cls = calloc(nc, sizeof(Class *));
    const uint8_t **cl_statics = calloc(nc, sizeof(uint8_t *));
    int32_t *cl_state = calloc(nc, sizeof(int32_t)), *cl_init = calloc(nc, sizeof(int32_t)), *cl_jc = calloc(nc, sizeof(int32_t));
    if (!cls || !cl_statics || !cl_state || !cl_init || !cl_jc) goto fail;
    for (int i = 0; i < nc && !g_bad; i++) {
        int32_t l = r32();
        const uint8_t *nm = rbytes(l > 0 ? l : 0);
        if (g_bad || l <= 0 || l > 1000) goto fail;
        char name[1024];
        memcpy(name, nm, l);
        name[l] = 0;
        cl_state[i] = r32();
        cl_init[i] = r32();
        cl_jc[i] = r32();
        int32_t slots = r32(), ns = r32();
        Class *c = vm_find_class(name);
        if (!c) {
            if (cl_state[i] == CS_ERROR) { cls[i] = NULL; }
            else { why = "a class is missing"; ss_log("load: missing class %s", name, 0); goto fail; }
        } else {
            if ((!c->is_array && slots != c->inst_slots) || ns != c->nstatics) { why = "class layout changed"; goto fail; }
            c->ssidx = i;
        }
        cls[i] = c;
        cl_statics[i] = rbytes((size_t)ns * 8);
    }
    if (g_bad) goto fail;
    /* 2. objects: read the records, then make every object */
    rec = calloc(no + 1, sizeof(ORec));
    objs = calloc(no + 1, sizeof(Object *));
    if (!rec || !objs) goto fail;
    for (int i = 1; i <= no && !g_bad; i++) {
        ORec *r = &rec[i];
        r->cls = r32();
        r->hash = r32();
        r->mon_owner = r32();
        r->mon_count = r32();
        if (r->cls < 0 || r->cls >= nc || !cls[r->cls]) goto fail;
        Class *c = cls[r->cls];
        if (c->is_array) {
            r->len = r32();
            if (r->len < 0) goto fail;
            size_t es = (c->etype == 'L' || c->etype == '[') ? 4 : (size_t)c->esize;
            r->data = rbytes(es * r->len);
        } else {
            r->len = c->inst_slots;
            r->data = rbytes((size_t)8 * r->len);
        }
    }
    if (g_bad) goto fail;
    /* thread records: checked here, used after the objects exist */
    const uint8_t *threads_at = g_p;
    for (int i = 0; i < nth && !g_bad; i++) {
        r32(); r32(); r32(); r64(); r32(); r32(); r32(); r32(); r32();
        int fp = r32();
        if (fp < 0 || fp > MAX_FRAMES) goto fail;
        for (int k = 0; k < fp; k++) {
            int ci = r32(), mi = r32(), pc = r32(), lo = r32(), so = r32();
            r32(); r32(); r32();
            if (ci < 0 || ci >= nc || !cls[ci] || mi < 0 || mi >= cls[ci]->nmethods) goto fail;
            Method *mm = &cls[ci]->methods[mi];
            if (pc < 0 || (mm->code && pc > mm->code_len) || lo < 0 || so < lo || so > STACK_SLOTS) goto fail;
        }
        int ns = r32();
        if (ns < 0 || ns > STACK_SLOTS) goto fail;
        for (int k = 0; k < ns && !g_bad; k++) { if (r32()) r32(); else r64(); }
    }
    const uint8_t *interned_at = g_p;
    rbytes((size_t)4 * nint);
    if (g_bad) goto fail;
    /* everything read: from here the VM is changed */
    for (int i = 1; i <= no; i++) {
        Class *c = cls[rec[i].cls];
        size_t sz = c->is_array ? offsetof(Array, u) + (size_t)c->esize * (rec[i].len ? rec[i].len : 1)
                                : sizeof(Object) + sizeof(Slot) * c->inst_slots;
        Object *o = vm_alloc_obj(sz);
        if (!o) { why = "out of memory"; goto fail; }
        o->cls = c;
        o->hash = (uint32_t)rec[i].hash;
        if (c->is_array) ((Array *)o)->length = rec[i].len;
        objs[i] = o;
    }
#define OBJ(id) obj_of(objs, no, (id))
    Class *jlc = vm_find_class("java/lang/Class");
    int vmref = jlc ? vm_field_slot(jlc, "vmref") : -1;
    for (int i = 1; i <= no; i++) {
        Object *o = objs[i];
        Class *c = o->cls;
        const uint8_t *d = rec[i].data;
        if (c->is_array) {
            Array *a = (Array *)o;
            if (c->etype == 'L' || c->etype == '[') {
                for (int k = 0; k < a->length; k++) { int32_t id; memcpy(&id, d + 4 * k, 4); a->u.a[k] = OBJ(id); }
            } else memcpy(&a->u, d, (size_t)c->esize * a->length);
        } else {
            for (int k = 0; k < c->inst_slots; k++) {
                int64_t v;
                memcpy(&v, d + 8 * k, 8);
                if (c->refmap[k]) o->fields[k].a = OBJ((int32_t)v);
                else if (c == jlc && k == vmref) o->fields[k].a = (v >= 0 && v < nc) ? cls[v] : NULL;
                else o->fields[k].j = v;
            }
        }
    }
    /* 3. threads (the list is empty before the game starts) */
    vm_threads = NULL;
    JThread **tl = calloc(nth + 1, sizeof(JThread *));
    g_p = threads_at;
    for (int i = 0; i < nth; i++) {
        JThread *t = vm_new_thread(NULL);
        tl[i] = t;
        t->id = r32();
        t->jthread = OBJ(r32());
        t->state = r32();
        t->wake_at = r64();
        t->wait_obj = OBJ(r32());
        t->wait_count = r32();
        t->daemon = r32();
        t->exc = OBJ(r32());
        int br = r32();
        t->block_ret = br >= 0 && br < STACK_SLOTS ? t->stack + br : NULL;
        t->fp = r32();
        for (int k = 0; k < t->fp; k++) {
            Frame *fr = &t->frames[k];
            int ci = r32(), mi = r32(), pc = r32(), lo = r32(), so = r32();
            fr->m = &cls[ci]->methods[mi];
            fr->pc = fr->m->code ? fr->m->code + pc : NULL;
            fr->locals = t->stack + lo;
            fr->sp = t->stack + so;
            fr->ret_override = OBJ(r32());
            int cc = r32();
            fr->clinit = cc >= 0 && cc < nc ? cls[cc] : NULL;
            fr->sync = OBJ(r32());
        }
        int ns = r32();
        for (int k = 0; k < ns; k++) {
            if (r32()) t->stack[k].a = OBJ(r32());
            else t->stack[k].j = r64();
        }
    }
    vm_set_next_tid(next_tid);
    /* 4. classes: state, statics, mirrors */
    for (int i = 0; i < nc; i++) {
        Class *c = cls[i];
        if (!c) continue;
        c->state = cl_state[i];
        c->init_thread = cl_init[i] >= 0 && cl_init[i] < nth ? tl[cl_init[i]] : NULL;
        c->jclass = OBJ(cl_jc[i]);
        for (int k = 0; k < c->nstatics; k++) {
            int64_t v;
            memcpy(&v, cl_statics[i] + 8 * k, 8);
            if (c->static_refmap[k]) c->statics[k].a = OBJ((int32_t)v);
            else c->statics[k].j = v;
        }
    }
    /* classes loaded now but not in the save start fresh: forget their strings */
    for (Class *c = vm_class_list(); c; c = c->next)
        for (int k = 1; k < c->cp_count; k++) if (c->cp && c->cp[k].tag == CP_STRING) c->cp[k].resolved = 0;
    /* 5. monitors */
    for (int i = 1; i <= no; i++) {
        if (rec[i].mon_owner == -2) continue;
        Object *o = objs[i];
        o->mon = calloc(1, sizeof(Monitor));
        if (!o->mon) continue;
        o->mon->owner = rec[i].mon_owner >= 0 && rec[i].mon_owner < nth ? tl[rec[i].mon_owner] : NULL;
        o->mon->count = rec[i].mon_count;
    }
    /* 6. interned strings */
    {
        Object **il = calloc(nint + 1, sizeof(Object *));
        int k = 0;
        g_p = interned_at;
        for (int i = 0; i < nint; i++) { Object *o = OBJ(r32()); if (o) il[k++] = o; }
        vm_set_interned(il, k);
        free(il);
    }
    /* 7. the game's save records, then the sounds */
    {
        int nr = r32();
        for (int i = 0; i < nr && !g_bad; i++) {
            int l = r32();
            const uint8_t *nm = rbytes(l > 0 && l < 256 ? l : 0);
            int n = r32();
            const uint8_t *d = rbytes(n > 0 ? n : 0);
            if (g_bad || !nm || l <= 0 || l >= 256) break;
            char name[256], p[800];
            memcpy(name, nm, l);
            name[l] = 0;
            if (strchr(name, '/')) continue;
            snprintf(p, sizeof(p), "%s/%s", g_rms_dir, name);
            FILE *rf = fopen(p, "wb");
            if (rf) { if (n > 0) fwrite(d, 1, n, rf); fclose(rf); }
        }
        if (!g_bad) {
            size_t used = snd_ss_read(g_p, (size_t)(g_end - g_p));
            g_p += used;
        }
    }
#undef OBJ
    free(tl);
    free(cls);
    free(cl_statics);
    free(cl_state);
    free(cl_init);
    free(cl_jc);
    free(rec);
    free(objs);
    free(buf);
    /* the screen is drawn again and the event thread waits for events */
    midp_after_restore();
    *now_ms = now;
    ss_log("load: %s, %ld objects", path, no);
    return 1;
fail:
    ss_log("load: not used (%s) %ld", why, 0);
    free(cls);
    free(rec);
    free(objs);
    free(buf);
    return 0;
}
