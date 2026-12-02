/*
 * M7L JAVA - class loading, objects, strings, garbage collection
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <zlib.h>
#include "vm.h"

size_t vm_alloc_bytes, vm_heap_bytes;
int vm_string_field_value = -1, vm_string_field_offset = -1, vm_string_field_count = -1;

static FILE *g_logf;
void vm_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    if (g_logf) {
        va_start(ap, fmt);
        vfprintf(g_logf, fmt, ap);
        va_end(ap);
        fflush(g_logf);
    }
}
void vm_set_log(FILE *f) { g_logf = f; }

/* ------------------------------------------------------------------ */
/* jar files                                                           */
/* ------------------------------------------------------------------ */
typedef struct { char *name; uint32_t off, csize, usize; int method; } ZEnt;
typedef struct { uint8_t *data; int len; ZEnt *ent; int n; } Jar;
static Jar g_rt, g_game;

static uint16_t rd16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static int jar_open(Jar *j, uint8_t *data, int len)
{
    j->data = data; j->len = len; j->n = 0; j->ent = NULL;
    int eocd = -1;
    for (int i = len - 22; i >= 0 && i >= len - 65557; i--)
        if (rd32(data + i) == 0x06054b50) { eocd = i; break; }
    if (eocd < 0) return -1;
    int count = rd16(data + eocd + 10);
    uint32_t cdoff = rd32(data + eocd + 16);
    j->ent = calloc(count, sizeof(ZEnt));
    uint32_t p = cdoff;
    for (int i = 0; i < count && p + 46 <= (uint32_t)len; i++) {
        if (rd32(data + p) != 0x02014b50) break;
        int method = rd16(data + p + 10);
        uint32_t csize = rd32(data + p + 20), usize = rd32(data + p + 24);
        int nl = rd16(data + p + 28), xl = rd16(data + p + 30), cl = rd16(data + p + 32);
        uint32_t loff = rd32(data + p + 42);
        ZEnt *e = &j->ent[j->n++];
        e->name = malloc(nl + 1);
        memcpy(e->name, data + p + 46, nl);
        e->name[nl] = 0;
        e->method = method; e->csize = csize; e->usize = usize;
        /* local header -> data offset */
        if (loff + 30 <= (uint32_t)len)
            e->off = loff + 30 + rd16(data + loff + 26) + rd16(data + loff + 28);
        p += 46 + nl + xl + cl;
    }
    return 0;
}

static uint8_t *jar_read(Jar *j, const char *name, int *outlen)
{
    if (name[0] == '/') name++;
    for (int i = 0; i < j->n; i++) {
        ZEnt *e = &j->ent[i];
        if (strcmp(e->name, name)) continue;
        if (e->off + e->csize > (uint32_t)j->len) return NULL;
        uint8_t *out = malloc(e->usize + 1);
        if (e->method == 0) memcpy(out, j->data + e->off, e->usize);
        else if (e->method == 8) {
            z_stream zs;
            memset(&zs, 0, sizeof(zs));
            inflateInit2(&zs, -15);
            zs.next_in = j->data + e->off; zs.avail_in = e->csize;
            zs.next_out = out; zs.avail_out = e->usize;
            int r = inflate(&zs, Z_FINISH);
            inflateEnd(&zs);
            if (r != Z_STREAM_END && zs.total_out != e->usize) { free(out); return NULL; }
        } else { free(out); return NULL; }
        out[e->usize] = 0;
        if (outlen) *outlen = (int)e->usize;
        return out;
    }
    return NULL;
}

uint8_t *vm_jar_resource(const char *name, int *len)
{
    uint8_t *r = jar_read(&g_game, name, len);
    return r;
}

/* manifest / JAD attributes */
static char *g_mf_keys[64], *g_mf_vals[64];
static int g_mf_n;
static void manifest_parse(const char *txt)
{
    const char *p = txt;
    while (*p && g_mf_n < 64) {
        const char *e = strpbrk(p, "\r\n");
        int l = e ? (int)(e - p) : (int)strlen(p);
        const char *c = memchr(p, ':', l);
        if (c) {
            int kl = (int)(c - p);
            const char *v = c + 1;
            while (v < p + l && *v == ' ') v++;
            g_mf_keys[g_mf_n] = strndup(p, kl);
            g_mf_vals[g_mf_n] = strndup(v, (p + l) - v);
            g_mf_n++;
        }
        p += l;
        while (*p == '\r' || *p == '\n') p++;
    }
}
const char *vm_manifest(const char *key)
{
    for (int i = 0; i < g_mf_n; i++) if (!strcmp(g_mf_keys[i], key)) return g_mf_vals[i];
    return NULL;
}

/* ------------------------------------------------------------------ */
/* object registry + GC                                                */
/* ------------------------------------------------------------------ */
static void **g_objs;
static size_t g_objs_cap, g_objs_n;
static uint32_t g_epoch = 1;

static size_t hptr(void *p) { uintptr_t x = (uintptr_t)p; x ^= x >> 17; x *= 0x9E3779B1u; return (size_t)x; }

static void reg_insert(void *p)
{
    if ((g_objs_n + 1) * 2 > g_objs_cap) {
        size_t nc = g_objs_cap ? g_objs_cap * 2 : 65536;
        void **no = calloc(nc, sizeof(void *));
        for (size_t i = 0; i < g_objs_cap; i++) if (g_objs[i]) {
            size_t h = hptr(g_objs[i]) & (nc - 1);
            while (no[h]) h = (h + 1) & (nc - 1);
            no[h] = g_objs[i];
        }
        free(g_objs);
        g_objs = no; g_objs_cap = nc;
    }
    size_t h = hptr(p) & (g_objs_cap - 1);
    while (g_objs[h]) h = (h + 1) & (g_objs_cap - 1);
    g_objs[h] = p;
    g_objs_n++;
}

static int reg_has(void *p)
{
    if (!p || !g_objs_cap || ((uintptr_t)p & 3)) return 0;
    size_t h = hptr(p) & (g_objs_cap - 1);
    while (g_objs[h]) {
        if (g_objs[h] == p) return 1;
        h = (h + 1) & (g_objs_cap - 1);
    }
    return 0;
}

static uint32_t g_hash_seed = 0x2545F491u;
static void *vm_alloc(size_t sz)
{
    void *p = calloc(1, sz);
    if (!p) {
        vm_gc();
        p = calloc(1, sz);
        if (!p) { vm_log("out of memory (%u bytes)\n", (unsigned)sz); return NULL; }
    }
    vm_alloc_bytes += sz;
    vm_heap_bytes += sz;
    reg_insert(p);
    /* identity hash: from a counter, not the address (a save state moves objects) */
    g_hash_seed ^= g_hash_seed << 13;
    g_hash_seed ^= g_hash_seed >> 17;
    g_hash_seed ^= g_hash_seed << 5;
    ((Object *)p)->hash = g_hash_seed & 0x7FFFFFFF;
    return p;
}
void *vm_alloc_obj(size_t sz) { return vm_alloc(sz); }
void **vm_obj_table(size_t *cap) { *cap = g_objs_cap; return g_objs; }
int vm_is_object(void *p) { return reg_has(p); }

Object *vm_new_object(Class *c)
{
    Object *o = vm_alloc(sizeof(Object) + sizeof(Slot) * c->inst_slots);
    if (o) o->cls = c;
    return o;
}

static int esize_of(char t)
{
    switch (t) {
    case 'Z': case 'B': return 1;
    case 'C': case 'S': return 2;
    case 'I': case 'F': return 4;
    case 'J': case 'D': return 8;
    default: return sizeof(void *);
    }
}

Array *vm_new_array(Class *ac, int len)
{
    if (len < 0) return NULL;
    Array *a = vm_alloc(offsetof(Array, u) + (size_t)ac->esize * (len ? len : 1));
    if (a) { a->cls = ac; a->length = len; }
    return a;
}

Array *vm_new_prim_array(char t, int len)
{
    char d[3] = { '[', t, 0 };
    return vm_new_array(vm_array_class(d), len);
}

/* roots */
static Object **g_roots[256];
static int g_nroots;
void vm_add_root(Object **p) { if (g_nroots < 256) g_roots[g_nroots++] = p; }

static Class *g_classes;
static Object **g_interned;
static int g_ninterned, g_interned_cap;
Class *vm_class_list(void) { return g_classes; }
Object **vm_interned_list(int *n) { *n = g_ninterned; return g_interned; }
void vm_set_interned(Object **list, int n)
{
    free(g_interned);
    g_interned_cap = n + 1024;
    g_interned = malloc(g_interned_cap * sizeof(Object *));
    memcpy(g_interned, list, n * sizeof(Object *));
    g_ninterned = n;
}
size_t vm_obj_size(Object *o)
{
    Class *c = o->cls;
    return c->is_array ? offsetof(Array, u) + (size_t)c->esize * (((Array *)o)->length ? ((Array *)o)->length : 1)
                       : sizeof(Object) + sizeof(Slot) * c->inst_slots;
}

static void **g_mstack;
static size_t g_mstack_n, g_mstack_cap;
static void mpush(void *p)
{
    if (!p) return;
    Object *o = p;
    if (o->mark == g_epoch) return;
    o->mark = g_epoch;
    if (g_mstack_n == g_mstack_cap) {
        g_mstack_cap = g_mstack_cap ? g_mstack_cap * 2 : 4096;
        g_mstack = realloc(g_mstack, g_mstack_cap * sizeof(void *));
    }
    g_mstack[g_mstack_n++] = p;
}
static void mpush_maybe(void *p) { if (reg_has(p)) mpush(p); }

static void mark_all(void)
{
    while (g_mstack_n) {
        Object *o = g_mstack[--g_mstack_n];
        Class *c = o->cls;
        if (c->is_array) {
            if (c->etype == 'L' || c->etype == '[') {
                Array *a = (Array *)o;
                for (int i = 0; i < a->length; i++) if (a->u.a[i]) mpush(a->u.a[i]);
            }
        } else {
            for (int i = 0; i < c->inst_slots; i++)
                if (c->refmap[i] && o->fields[i].a) mpush(o->fields[i].a);
        }
    }
}

void vm_gc(void)
{
    g_epoch++;
    if (g_epoch == 0) g_epoch = 1;
    /* roots: classes */
    for (Class *c = g_classes; c; c = c->next) {
        if (c->jclass) mpush(c->jclass);
        for (int i = 0; i < c->nstatics; i++) if (c->static_refmap[i] && c->statics[i].a) mpush(c->statics[i].a);
    }
    for (int i = 0; i < g_ninterned; i++) mpush(g_interned[i]);
    for (int i = 0; i < g_nroots; i++) if (*g_roots[i]) mpush(*g_roots[i]);
    /* threads: conservative scan of the used stack */
    for (JThread *t = vm_threads; t; t = t->next) {
        if (t->jthread) mpush(t->jthread);
        if (t->exc) mpush(t->exc);
        if (t->wait_obj) mpush(t->wait_obj);
        if (t->state == TS_DEAD || t->fp == 0) continue;
        Slot *top = t->frames[t->fp - 1].sp;
        Slot *lim = t->frames[t->fp - 1].locals + t->frames[t->fp - 1].m->max_locals + t->frames[t->fp - 1].m->max_stack;
        if (top < lim) top = lim;
        for (Slot *s = t->stack; s < top && s < t->stack + STACK_SLOTS; s++) mpush_maybe(s->a);
        for (int f = 0; f < t->fp; f++) if (t->frames[f].ret_override) mpush(t->frames[f].ret_override);
    }
    mark_all();
    /* sweep */
    size_t freed = 0, kept = 0;
    void **old = g_objs;
    size_t oc = g_objs_cap;
    g_objs = NULL; g_objs_cap = 0; g_objs_n = 0;
    size_t live = 0;
    for (size_t i = 0; i < oc; i++) if (old[i] && ((Object *)old[i])->mark == g_epoch) live++;
    g_objs_cap = 65536;
    while (g_objs_cap < live * 2 + 1024) g_objs_cap *= 2;
    g_objs = calloc(g_objs_cap, sizeof(void *));
    vm_heap_bytes = 0;
    for (size_t i = 0; i < oc; i++) {
        Object *o = old[i];
        if (!o) continue;
        if (o->mark == g_epoch) {
            size_t h = hptr(o) & (g_objs_cap - 1);
            while (g_objs[h]) h = (h + 1) & (g_objs_cap - 1);
            g_objs[h] = o;
            g_objs_n++;
            kept++;
            Class *c = o->cls;
            vm_heap_bytes += c->is_array ? offsetof(Array, u) + (size_t)c->esize * ((Array *)o)->length
                                         : sizeof(Object) + sizeof(Slot) * c->inst_slots;
        } else {
            if (o->mon) free(o->mon);
            free(o);
            freed++;
        }
    }
    free(old);
    vm_alloc_bytes = 0;
    (void)kept; (void)freed;
}

static size_t g_gc_threshold = 3 * 1024 * 1024;
void vm_maybe_gc(void)
{
    static int init;
    if (!init) { init = 1; if (getenv("M7L_GCTEST")) g_gc_threshold = 32 * 1024; }
    if (vm_alloc_bytes > g_gc_threshold) vm_gc();
}

/* ------------------------------------------------------------------ */
/* class loading                                                       */
/* ------------------------------------------------------------------ */
static Class *find_loaded(const char *name)
{
    for (Class *c = g_classes; c; c = c->next) if (!strcmp(c->name, name)) return c;
    return NULL;
}

static int desc_slots(const char *d, char *ret)
{
    int n = 0;
    const char *p = d + 1;
    while (*p && *p != ')') {
        if (*p == 'J' || *p == 'D') { n += 2; p++; }
        else if (*p == 'L') { n++; p = strchr(p, ';') + 1; }
        else if (*p == '[') {
            while (*p == '[') p++;
            if (*p == 'L') p = strchr(p, ';') + 1; else p++;
            n++;
        } else { n++; p++; }
    }
    if (ret) *ret = p[1];
    return n;
}

static Class *link_class(Class *c);

static Class *parse_class(uint8_t *d, int len)
{
    int p = 8;
#define U1() (d[p++])
#define U2() (p += 2, (d[p - 2] << 8) | d[p - 1])
#define U4() (p += 4, ((uint32_t)d[p - 4] << 24) | (d[p - 3] << 16) | (d[p - 2] << 8) | d[p - 1])
    if (len < 10 || rd32(d) != 0xBEBAFECA) return NULL;
    Class *c = calloc(1, sizeof(Class));
    c->data = d;
    c->cp_count = U2();
    c->cp = calloc(c->cp_count, sizeof(CPEntry));
    for (int i = 1; i < c->cp_count; i++) {
        CPEntry *e = &c->cp[i];
        e->tag = U1();
        switch (e->tag) {
        case CP_UTF8: {
            int l = U2();
            e->v.utf8 = malloc(l + 1);
            memcpy(e->v.utf8, d + p, l);
            e->v.utf8[l] = 0;
            p += l;
            break;
        }
        case CP_INT: e->v.i = (int32_t)U4(); break;
        case CP_FLOAT: { uint32_t x = U4(); memcpy(&e->v.f, &x, 4); break; }
        case CP_LONG: { uint64_t hi = U4(); uint64_t lo = U4(); e->v.j = (int64_t)((hi << 32) | lo); i++; break; }
        case CP_DOUBLE: { uint64_t hi = U4(); uint64_t lo = U4(); uint64_t x = (hi << 32) | lo; memcpy(&e->v.d, &x, 8); i++; break; }
        case CP_CLASS: case CP_STRING: e->a = U2(); break;
        case CP_FIELD: case CP_METHOD: case CP_IMETHOD: case CP_NAT: e->a = U2(); e->b = U2(); break;
        case 15: p += 3; break;              /* MethodHandle */
        case 16: p += 2; break;              /* MethodType */
        case 18: p += 4; break;              /* InvokeDynamic */
        default: vm_log("bad constant tag %d\n", e->tag); return NULL;
        }
    }
    c->access = U2();
    int this_i = U2(), super_i = U2();
    c->name = strdup(c->cp[c->cp[this_i].a].v.utf8);
    char *supername = super_i ? c->cp[c->cp[super_i].a].v.utf8 : NULL;
    c->nifaces = U2();
    char **ifn = calloc(c->nifaces + 1, sizeof(char *));
    for (int i = 0; i < c->nifaces; i++) ifn[i] = c->cp[c->cp[U2()].a].v.utf8;
    c->nfields = U2();
    c->fields = calloc(c->nfields + 1, sizeof(Field));
    for (int i = 0; i < c->nfields; i++) {
        Field *f = &c->fields[i];
        f->access = U2();
        f->name = c->cp[U2()].v.utf8;
        f->desc = c->cp[U2()].v.utf8;
        f->owner = c;
        int na = U2();
        for (int k = 0; k < na; k++) {
            char *an = c->cp[U2()].v.utf8;
            uint32_t al = U4();
            if (!strcmp(an, "ConstantValue")) f->cv = (d[p] << 8) | d[p + 1];
            p += al;
        }
    }
    c->nmethods = U2();
    c->methods = calloc(c->nmethods + 1, sizeof(Method));
    for (int i = 0; i < c->nmethods; i++) {
        Method *m = &c->methods[i];
        m->access = U2();
        m->name = c->cp[U2()].v.utf8;
        m->desc = c->cp[U2()].v.utf8;
        m->owner = c;
        m->vindex = -1;
        m->nargs = desc_slots(m->desc, &m->ret) + ((m->access & ACC_STATIC) ? 0 : 1);
        int na = U2();
        for (int k = 0; k < na; k++) {
            char *an = c->cp[U2()].v.utf8;
            uint32_t al = U4();
            int end = p + al;
            if (!strcmp(an, "Code")) {
                m->max_stack = U2();
                m->max_locals = U2();
                m->code_len = U4();
                m->code = d + p;
                p += m->code_len;
                m->nex = U2();
                m->ex = calloc(m->nex + 1, sizeof(ExEntry));
                for (int x = 0; x < m->nex; x++) {
                    m->ex[x].start = U2(); m->ex[x].end = U2();
                    m->ex[x].handler = U2(); m->ex[x].type = U2();
                }
            }
            p = end;
        }
        if (m->max_locals < m->nargs) m->max_locals = m->nargs;
    }
    c->super = (Class *)supername;    /* resolved in link */
    c->ifaces = (Class **)ifn;
    return c;
#undef U1
#undef U2
#undef U4
}

static Class *load_class(const char *name)
{
    char fn[512];
    snprintf(fn, sizeof(fn), "%s.class", name);
    int len = 0;
    uint8_t *d = jar_read(&g_rt, fn, &len);
    if (!d) d = jar_read(&g_game, fn, &len);
    if (!d) return NULL;
    Class *c = parse_class(d, len);
    if (!c) { vm_log("cannot parse %s\n", name); return NULL; }
    c->next = g_classes;
    g_classes = c;
    return link_class(c);
}

Class *vm_find_class(const char *name)
{
    Class *c = find_loaded(name);
    if (c) return c->state == CS_ERROR ? NULL : c;
    if (name[0] == '[') return vm_array_class(name);
    return load_class(name);
}

static Class *link_class(Class *c)
{
    char *supername = (char *)c->super;
    char **ifn = (char **)c->ifaces;
    c->super = NULL;
    if (supername) {
        c->super = vm_find_class(supername);
        if (!c->super) { vm_log("missing superclass %s of %s\n", supername, c->name); c->state = CS_ERROR; return NULL; }
    }
    c->ifaces = calloc(c->nifaces + 1, sizeof(Class *));
    int ni = 0;
    for (int i = 0; i < c->nifaces; i++) {
        Class *ic = vm_find_class(ifn[i]);
        if (ic) c->ifaces[ni++] = ic;
        else vm_log("missing interface %s\n", ifn[i]);
    }
    c->nifaces = ni;
    free(ifn);
    /* instance layout */
    int base = c->super ? c->super->inst_slots : 0;
    int n = base, ns = 0;
    for (int i = 0; i < c->nfields; i++) {
        Field *f = &c->fields[i];
        if (f->access & ACC_STATIC) f->slot = ns++;
        else f->slot = n++;
    }
    c->inst_slots = n;
    c->refmap = calloc(n + 1, 1);
    if (c->super) memcpy(c->refmap, c->super->refmap, base);
    c->nstatics = ns;
    c->statics = calloc(ns + 1, sizeof(Slot));
    c->static_refmap = calloc(ns + 1, 1);
    for (int i = 0; i < c->nfields; i++) {
        Field *f = &c->fields[i];
        int ref = f->desc[0] == 'L' || f->desc[0] == '[';
        if (f->access & ACC_STATIC) c->static_refmap[f->slot] = ref;
        else c->refmap[f->slot] = ref;
    }
    /* vtable */
    int cap = (c->super ? c->super->vtable_len : 0) + c->nmethods + 1;
    c->vtable = calloc(cap, sizeof(Method *));
    if (c->super) { memcpy(c->vtable, c->super->vtable, c->super->vtable_len * sizeof(Method *)); c->vtable_len = c->super->vtable_len; }
    for (int i = 0; i < c->nmethods; i++) {
        Method *m = &c->methods[i];
        if (m->access & ACC_NATIVE) {
            m->native = vm_lookup_native(c->name, m->name, m->desc);
            if (!m->native) vm_log("note: native %s.%s%s not implemented\n", c->name, m->name, m->desc);
        }
        if ((m->access & (ACC_STATIC | ACC_PRIVATE)) || m->name[0] == '<') continue;
        int idx = -1;
        for (int k = 0; k < c->vtable_len; k++)
            if (!strcmp(c->vtable[k]->name, m->name) && !strcmp(c->vtable[k]->desc, m->desc)) { idx = k; break; }
        if (idx < 0) idx = c->vtable_len++;
        c->vtable[idx] = m;
        m->vindex = idx;
    }
    c->state = CS_LINKED;
    if (!strcmp(c->name, "java/lang/String")) {
        vm_string_field_value = vm_field_slot(c, "value");
        vm_string_field_offset = vm_field_slot(c, "offset");
        vm_string_field_count = vm_field_slot(c, "count");
    }
    return c;
}

Class *vm_array_class(const char *desc)
{
    Class *c = find_loaded(desc);
    if (c) return c;
    c = calloc(1, sizeof(Class));
    c->name = strdup(desc);
    c->is_array = 1;
    c->etype = desc[1];
    c->esize = esize_of(desc[1]);
    c->super = vm_find_class("java/lang/Object");
    if (desc[1] == 'L') {
        char en[512];
        snprintf(en, sizeof(en), "%s", desc + 2);
        en[strlen(en) - 1] = 0;
        c->ecls = vm_find_class(en);
    } else if (desc[1] == '[') c->ecls = vm_array_class(desc + 1);
    c->vtable = c->super->vtable;
    c->vtable_len = c->super->vtable_len;
    c->refmap = calloc(1, 1);
    c->static_refmap = calloc(1, 1);
    c->statics = calloc(1, sizeof(Slot));
    c->state = CS_INITED;
    c->next = g_classes;
    g_classes = c;
    return c;
}

Method *vm_find_method(Class *c, const char *name, const char *desc)
{
    for (; c; c = c->super)
        for (int i = 0; i < c->nmethods; i++)
            if (!strcmp(c->methods[i].name, name) && !strcmp(c->methods[i].desc, desc)) return &c->methods[i];
    return NULL;
}

static Method *find_in_ifaces(Class *c, const char *name, const char *desc)
{
    for (; c; c = c->super)
        for (int k = 0; k < c->nifaces; k++) {
            Class *ic = c->ifaces[k];
            for (int i = 0; i < ic->nmethods; i++)
                if (!strcmp(ic->methods[i].name, name) && !strcmp(ic->methods[i].desc, desc) && ic->methods[i].code) return &ic->methods[i];
            Method *m = find_in_ifaces(ic, name, desc);
            if (m) return m;
        }
    return NULL;
}

Method *vm_find_vmethod(Class *c, const char *name, const char *desc)
{
    for (Class *k = c; k; k = k->super)
        for (int i = 0; i < k->nmethods; i++) {
            Method *m = &k->methods[i];
            if (!(m->access & ACC_STATIC) && !(m->access & ACC_ABSTRACT) && !strcmp(m->name, name) && !strcmp(m->desc, desc)) return m;
        }
    return find_in_ifaces(c, name, desc);
}

Field *vm_find_field(Class *c, const char *name, const char *desc)
{
    for (; c; c = c->super) {
        for (int i = 0; i < c->nfields; i++)
            if (!strcmp(c->fields[i].name, name) && (!desc || !strcmp(c->fields[i].desc, desc))) return &c->fields[i];
        for (int k = 0; k < c->nifaces; k++) {
            Field *f = vm_find_field(c->ifaces[k], name, desc);
            if (f) return f;
        }
    }
    return NULL;
}

int vm_field_slot(Class *c, const char *name)
{
    Field *f = vm_find_field(c, name, NULL);
    return f ? f->slot : -1;
}

int vm_instanceof(Class *s, Class *t)
{
    if (s == t) return 1;
    if (!s || !t) return 0;
    if (s->is_array) {
        if (!t->is_array) return !strcmp(t->name, "java/lang/Object");
        if (s->etype != t->etype) {
            /* [[X is an [Object */
            if (s->etype == '[' && t->etype == 'L') return !strcmp(t->ecls->name, "java/lang/Object");
            return 0;
        }
        if (s->etype == 'L' || s->etype == '[') return vm_instanceof(s->ecls, t->ecls);
        return 1;
    }
    for (Class *c = s; c; c = c->super) {
        if (c == t) return 1;
        for (int i = 0; i < c->nifaces; i++) if (vm_instanceof(c->ifaces[i], t)) return 1;
    }
    return 0;
}

Object *vm_class_object(Class *c)
{
    if (c->jclass) return c->jclass;
    Class *cc = vm_find_class("java/lang/Class");
    Object *o = vm_new_object(cc);
    int s = vm_field_slot(cc, "vmref");
    if (s >= 0) o->fields[s].a = c;
    c->jclass = o;
    return o;
}

/* ------------------------------------------------------------------ */
/* strings                                                             */
/* ------------------------------------------------------------------ */
static Class *g_string_class;

Object *vm_new_string_utf16(const uint16_t *s, int n)
{
    if (!g_string_class) g_string_class = vm_find_class("java/lang/String");
    Array *a = vm_new_prim_array('C', n);
    memcpy(a->u.c, s, n * 2);
    Object *o = vm_new_object(g_string_class);
    o->fields[vm_string_field_value].a = a;
    o->fields[vm_string_field_offset].i = 0;
    o->fields[vm_string_field_count].i = n;
    return o;
}

/* modified UTF-8 -> UTF-16 */
static int utf8_decode(const char *u, uint16_t *out)
{
    int n = 0;
    const unsigned char *p = (const unsigned char *)u;
    while (*p) {
        unsigned c = *p++;
        if (c < 0x80) out[n++] = c;
        else if ((c & 0xE0) == 0xC0) { out[n++] = ((c & 0x1F) << 6) | (*p++ & 0x3F); }
        else { unsigned c2 = *p++; unsigned c3 = *p++; out[n++] = ((c & 0x0F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F); }
    }
    return n;
}

Object *vm_new_string(const char *utf8)
{
    size_t l = strlen(utf8);
    uint16_t *tmp = malloc((l + 1) * 2);
    int n = utf8_decode(utf8, tmp);
    Object *o = vm_new_string_utf16(tmp, n);
    free(tmp);
    return o;
}

char *vm_string_utf8(Object *s, char *buf, int n)
{
    if (!s) { snprintf(buf, n, "null"); return buf; }
    Array *a = s->fields[vm_string_field_value].a;
    int off = s->fields[vm_string_field_offset].i, cnt = s->fields[vm_string_field_count].i;
    int k = 0;
    for (int i = 0; i < cnt && k < n - 4; i++) {
        unsigned c = a->u.c[off + i];
        if (c < 0x80 && c) buf[k++] = (char)c;
        else if (c < 0x800) { buf[k++] = 0xC0 | (c >> 6); buf[k++] = 0x80 | (c & 0x3F); }
        else { buf[k++] = 0xE0 | (c >> 12); buf[k++] = 0x80 | ((c >> 6) & 0x3F); buf[k++] = 0x80 | (c & 0x3F); }
    }
    buf[k] = 0;
    return buf;
}

static int str_eq(Object *s, const uint16_t *u, int n)
{
    if (s->fields[vm_string_field_count].i != n) return 0;
    Array *a = s->fields[vm_string_field_value].a;
    return !memcmp(a->u.c + s->fields[vm_string_field_offset].i, u, n * 2);
}

Object *vm_intern_obj(Object *s)
{
    Array *a = s->fields[vm_string_field_value].a;
    const uint16_t *u = a->u.c + s->fields[vm_string_field_offset].i;
    int n = s->fields[vm_string_field_count].i;
    for (int i = 0; i < g_ninterned; i++) if (str_eq(g_interned[i], u, n)) return g_interned[i];
    if (g_ninterned == g_interned_cap) {
        g_interned_cap = g_interned_cap ? g_interned_cap * 2 : 1024;
        g_interned = realloc(g_interned, g_interned_cap * sizeof(Object *));
    }
    g_interned[g_ninterned++] = s;
    return s;
}

Object *vm_intern(const char *utf8)
{
    size_t l = strlen(utf8);
    uint16_t *tmp = malloc((l + 1) * 2);
    int n = utf8_decode(utf8, tmp);
    for (int i = 0; i < g_ninterned; i++) if (str_eq(g_interned[i], tmp, n)) { free(tmp); return g_interned[i]; }
    Object *o = vm_new_string_utf16(tmp, n);
    free(tmp);
    return vm_intern_obj(o);
}

/* ------------------------------------------------------------------ */
/* exceptions created by the VM                                        */
/* ------------------------------------------------------------------ */
char *vm_stack_trace(JThread *t, char *buf, int n);
void vm_throw(JThread *t, const char *cls, const char *msg)
{
    Class *c = vm_find_class(cls);
    if (!c) c = vm_find_class("java/lang/RuntimeException");
    Object *e = vm_new_object(c);
    int ms = vm_field_slot(c, "detailMessage");
    if (ms >= 0 && msg) e->fields[ms].a = vm_new_string(msg);
    int ts = vm_field_slot(c, "vmTrace");
    if (ts >= 0) {
        char buf[2048];
        e->fields[ts].a = vm_new_string(vm_stack_trace(t, buf, sizeof(buf)));
    }
    t->exc = e;
}

/* ------------------------------------------------------------------ */
static uint8_t *read_file(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n + 1);
    if (!d || fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); return NULL; }
    fclose(f);
    d[n] = 0;
    *len = n;
    return d;
}

static int has_ext(const char *p, const char *e)
{
    size_t lp = strlen(p), le = strlen(e);
    return lp > le && !strcasecmp(p + lp - le, e);
}

/* is this zip a MIDlet suite itself (classes / manifest at the top)? */
static int jar_is_suite(Jar *j)
{
    for (int i = 0; i < j->n; i++) {
        const char *n = j->ent[i].name;
        if (!strcasecmp(n, "META-INF/MANIFEST.MF") || has_ext(n, ".class")) return 1;
    }
    return 0;
}

char vm_game_path[1024];

int vm_init(const uint8_t *rt_jar, int rt_len, const char *game)
{
    uint8_t *rt = malloc(rt_len);
    memcpy(rt, rt_jar, rt_len);
    if (jar_open(&g_rt, rt, rt_len)) { vm_log("bad runtime jar\n"); return -1; }
    char path[1024], base[1024];
    snprintf(path, sizeof(path), "%s", game);
    snprintf(base, sizeof(base), "%s", game);
    char *dot = strrchr(base, '.'), *sl = strrchr(base, '/');
    if (dot && (!sl || dot > sl)) *dot = 0;
    long gl = 0;
    if (has_ext(game, ".jad")) {
        /* a JAD: its attributes first, then find the jar it describes */
        uint8_t *txt = read_file(game, &gl);
        if (txt) { manifest_parse((char *)txt); free(txt); }
        const char *cands[] = { ".jar", ".JAR", ".zip", ".ZIP", NULL };
        path[0] = 0;
        for (int i = 0; cands[i] && !path[0]; i++) {
            char p[1100];
            snprintf(p, sizeof(p), "%s%s", base, cands[i]);
            FILE *f = fopen(p, "rb");
            if (f) { fclose(f); snprintf(path, sizeof(path), "%s", p); }
        }
        const char *url = vm_manifest("MIDlet-Jar-URL");
        if (!path[0] && url) {
            const char *b = strrchr(url, '/');
            b = b ? b + 1 : url;
            char dir[1024];
            snprintf(dir, sizeof(dir), "%s", game);
            char *s2 = strrchr(dir, '/');
            if (s2) *s2 = 0; else strcpy(dir, ".");
            snprintf(path, sizeof(path), "%s/%s", dir, b);
        }
        if (!path[0]) { vm_log("no jar for %s\n", game); return -1; }
    } else {
        /* a JAD next to the jar adds attributes */
        const char *cands[] = { ".jad", ".JAD", NULL };
        for (int i = 0; cands[i]; i++) {
            char p[1100];
            snprintf(p, sizeof(p), "%s%s", base, cands[i]);
            long tl;
            uint8_t *txt = read_file(p, &tl);
            if (txt) { manifest_parse((char *)txt); free(txt); break; }
        }
    }
    snprintf(vm_game_path, sizeof(vm_game_path), "%s", path);
    uint8_t *gd = read_file(path, &gl);
    if (!gd) { vm_log("cannot open %s\n", path); return -1; }
    if (jar_open(&g_game, gd, (int)gl)) { vm_log("not a jar/zip: %s\n", path); return -1; }
    if (!jar_is_suite(&g_game)) {
        /* a zip that contains the game: use the biggest .jar inside (and its .jad) */
        int best = -1;
        for (int i = 0; i < g_game.n; i++)
            if (has_ext(g_game.ent[i].name, ".jar") && (best < 0 || g_game.ent[i].usize > g_game.ent[best].usize)) best = i;
        for (int i = 0; i < g_game.n; i++)
            if (has_ext(g_game.ent[i].name, ".jad")) {
                int tl;
                uint8_t *txt = jar_read(&g_game, g_game.ent[i].name, &tl);
                if (txt) { manifest_parse((char *)txt); free(txt); }
                break;
            }
        if (best < 0) { vm_log("no game inside %s\n", path); return -1; }
        int il = 0;
        uint8_t *inner = jar_read(&g_game, g_game.ent[best].name, &il);
        if (!inner || jar_open(&g_game, inner, il)) { vm_log("bad jar inside %s\n", path); return -1; }
        free(gd);
    }
    int ml = 0;
    uint8_t *mf = jar_read(&g_game, "META-INF/MANIFEST.MF", &ml);
    if (mf) { manifest_parse((char *)mf); free(mf); }
    if (!vm_find_class("java/lang/Object") || !vm_find_class("java/lang/String")) { vm_log("runtime classes missing\n"); return -1; }
    vm_find_class("java/lang/Class");
    return 0;
}

/* does the game have touch code (a class of its own with pointerPressed / pointerDragged)? */
int vm_game_uses_touch(void)
{
    static const uint8_t pat[] = "pointerPressed", pat2[] = "pointerDragged";
    for (int i = 0; i < g_game.n; i++) {
        const char *nm = g_game.ent[i].name;
        size_t l = strlen(nm);
        if (l < 7 || strcasecmp(nm + l - 6, ".class")) continue;
        int len = 0;
        uint8_t *d = jar_read(&g_game, nm, &len);
        if (!d) continue;
        int hit = 0;
        for (int k = 0; k + 14 <= len && !hit; k++)
            if ((d[k] == 'p' && !memcmp(d + k, pat, 14)) || !memcmp(d + k, pat2, 14)) hit = 1;
        free(d);
        if (hit) return 1;
    }
    return 0;
}

/* no MIDlet-1 attribute: find a class that extends MIDlet */
int vm_guess_midlet(char *out, int n)
{
    Class *mid = vm_find_class("javax/microedition/midlet/MIDlet");
    for (int i = 0; i < g_game.n; i++) {
        const char *nm = g_game.ent[i].name;
        size_t l = strlen(nm);
        if (l < 7 || strcasecmp(nm + l - 6, ".class") || strchr(nm, '$')) continue;
        char cn[512];
        snprintf(cn, sizeof(cn), "%.*s", (int)(l - 6), nm);
        Class *c = vm_find_class(cn);
        if (c && c != mid && vm_instanceof(c, mid) && !(c->access & ACC_ABSTRACT)) {
            snprintf(out, n, "%s", cn);
            for (char *q = out; *q; q++) if (*q == '/') *q = '.';
            return 1;
        }
    }
    return 0;
}

void vm_dump_profile(void)
{
    Method *top[30] = { 0 };
    for (Class *c = g_classes; c; c = c->next)
        for (int i = 0; i < c->nmethods; i++) {
            Method *m = &c->methods[i];
            for (int k = 0; k < 30; k++) {
                if (!top[k] || m->icount > top[k]->icount) {
                    memmove(&top[k + 1], &top[k], (29 - k) * sizeof(Method *));
                    top[k] = m;
                    break;
                }
            }
        }
    for (int k = 0; k < 30 && top[k]; k++)
        vm_log("%12llu %8u %s.%s%s\n", (unsigned long long)top[k]->icount, top[k]->calls, top[k]->owner->name, top[k]->name, top[k]->desc);
}

/* ------------------------------------------------------------------ */
/* game browser helper: name / vendor / version / icon of a jar, jad   */
/* or zip without starting the VM                                      */
/* ------------------------------------------------------------------ */
static const char *mf_get(const char *txt, const char *key, char *out, int n)
{
    out[0] = 0;
    if (!txt) return out;
    size_t kl = strlen(key);
    const char *p = txt;
    while (*p) {
        if (!strncmp(p, key, kl) && p[kl] == ':') {
            const char *v = p + kl + 1;
            while (*v == ' ') v++;
            int k = 0;
            while (v[k] && v[k] != '\r' && v[k] != '\n' && k < n - 1) { out[k] = v[k]; k++; }
            out[k] = 0;
            return out;
        }
        p = strchr(p, '\n');
        if (!p) break;
        p++;
    }
    return out;
}

int vm_peek_game(const char *path, char *name, int nn, char *vendor, int vn, char *version, int vv,
                 uint8_t **icon, int *iconlen)
{
    char jadtxt[8192] = "", jarpath[1024];
    *icon = NULL; *iconlen = 0;
    snprintf(jarpath, sizeof(jarpath), "%s", path);
    long l;
    if (has_ext(path, ".jad")) {
        uint8_t *t = read_file(path, &l);
        if (t) { snprintf(jadtxt, sizeof(jadtxt), "%s", (char *)t); free(t); }
        char base[1024];
        snprintf(base, sizeof(base), "%s", path);
        base[strlen(base) - 4] = 0;
        const char *ex[] = { ".jar", ".JAR", ".zip", ".ZIP", NULL };
        for (int i = 0; ex[i]; i++) {
            snprintf(jarpath, sizeof(jarpath), "%s%s", base, ex[i]);
            FILE *f = fopen(jarpath, "rb");
            if (f) { fclose(f); break; }
            jarpath[0] = 0;
        }
    }
    Jar j;
    memset(&j, 0, sizeof(j));
    uint8_t *data = jarpath[0] ? read_file(jarpath, &l) : NULL;
    uint8_t *inner = NULL;
    char *mf = NULL;
    if (data && !jar_open(&j, data, (int)l)) {
        if (!jar_is_suite(&j)) {
            int best = -1;
            for (int i = 0; i < j.n; i++)
                if (has_ext(j.ent[i].name, ".jar") && (best < 0 || j.ent[i].usize > j.ent[best].usize)) best = i;
            if (best >= 0) {
                int il;
                inner = jar_read(&j, j.ent[best].name, &il);
                for (int i = 0; i < j.n; i++) free(j.ent[i].name);
                free(j.ent);
                memset(&j, 0, sizeof(j));
                if (!inner || jar_open(&j, inner, il)) { free(inner); inner = NULL; }
            }
        }
        int ml;
        mf = (char *)jar_read(&j, "META-INF/MANIFEST.MF", &ml);
    }
    char tmp[512];
    /* JAD first, then the manifest */
    const char *src[2] = { jadtxt[0] ? jadtxt : NULL, mf };
    name[0] = vendor[0] = version[0] = 0;
    char iconname[512] = "";
    for (int s = 0; s < 2; s++) {
        if (!src[s]) continue;
        if (!name[0]) snprintf(name, nn, "%s", mf_get(src[s], "MIDlet-Name", tmp, sizeof(tmp)));
        if (!vendor[0]) snprintf(vendor, vn, "%s", mf_get(src[s], "MIDlet-Vendor", tmp, sizeof(tmp)));
        if (!version[0]) snprintf(version, vv, "%s", mf_get(src[s], "MIDlet-Version", tmp, sizeof(tmp)));
        if (!iconname[0]) snprintf(iconname, sizeof(iconname), "%s", mf_get(src[s], "MIDlet-Icon", tmp, sizeof(tmp)));
        if (!iconname[0]) {
            /* MIDlet-1: name, icon, class */
            mf_get(src[s], "MIDlet-1", tmp, sizeof(tmp));
            char *c1 = strchr(tmp, ',');
            if (c1) {
                char *c2 = strchr(c1 + 1, ',');
                if (c2) *c2 = 0;
                char *b = c1 + 1;
                while (*b == ' ') b++;
                size_t bl = strlen(b);
                while (bl && b[bl - 1] == ' ') b[--bl] = 0;
                snprintf(iconname, sizeof(iconname), "%s", b);
            }
        }
    }
    if (iconname[0] && j.n) {
        const char *in = iconname[0] == '/' ? iconname + 1 : iconname;
        *icon = jar_read(&j, in, iconlen);
    }
    free(mf);
    for (int i = 0; i < j.n; i++) free(j.ent[i].name);
    free(j.ent);
    free(inner);
    free(data);
    return name[0] != 0;
}
