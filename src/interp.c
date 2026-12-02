/*
 * M7L JAVA - bytecode interpreter and green-thread scheduler
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "vm.h"

JThread *vm_threads, *vm_current;
volatile int vm_exit_requested;
void (*vm_native_trace)(Method *m);     /* optional: called for the first calls of each native */
static int g_next_tid = 1;
void vm_set_next_tid(int id) { g_next_tid = id; }
int vm_get_next_tid(void) { return g_next_tid; }

void plat_poll(void);
void plat_idle(int ms);

JThread *vm_new_thread(Object *jthread)
{
    JThread *t = calloc(1, sizeof(JThread));
    t->id = g_next_tid++;
    t->jthread = jthread;
    t->stack = calloc(STACK_SLOTS, sizeof(Slot));
    t->state = TS_RUNNABLE;
    /* append (keeps round-robin order stable) */
    JThread **pp = &vm_threads;
    while (*pp) pp = &(*pp)->next;
    *pp = t;
    return t;
}

static Slot *frame_top(JThread *t)
{
    if (!t->fp) return t->stack;
    Frame *f = &t->frames[t->fp - 1];
    return f->sp;
}

/* push a frame whose arguments are copied from args (used for thread starts / natives) */
void vm_push_frame(JThread *t, Method *m, Slot *args)
{
    Slot *base = frame_top(t);
    for (int i = 0; i < m->nargs; i++) base[i] = args[i];
    Frame *f = &t->frames[t->fp++];
    memset(f, 0, sizeof(*f));
    f->m = m;
    f->locals = base;
    f->sp = base + m->max_locals;
    f->pc = m->code;
}

char *vm_stack_trace(JThread *t, char *buf, int n)
{
    int k = 0;
    buf[0] = 0;
    if (!t) return buf;
    for (int i = t->fp - 1; i >= 0 && k < n - 100; i--) {
        Frame *f = &t->frames[i];
        k += snprintf(buf + k, n - k, "  at %s.%s (pc %d)\n", f->m->owner->name, f->m->name,
                      f->m->code ? (int)(f->pc - f->m->code) : -1);
    }
    return buf;
}

int64_t vm_time_ms(void);

/* ------------------------------------------------------------------ */
/* monitors                                                            */
/* ------------------------------------------------------------------ */
int vm_mon_enter(JThread *t, Object *o)
{
    if (!o->mon) o->mon = calloc(1, sizeof(Monitor));
    if (!o->mon->owner || o->mon->owner == t) { o->mon->owner = t; o->mon->count++; return 1; }
    return 0;
}
void vm_mon_exit(JThread *t, Object *o)
{
    if (o && o->mon && o->mon->owner == t && --o->mon->count <= 0) { o->mon->owner = NULL; o->mon->count = 0; }
}

/* ------------------------------------------------------------------ */
/* class init                                                          */
/* ------------------------------------------------------------------ */
static Object *cp_string(Class *c, int idx);

int vm_init_class(JThread *t, Class *c)
{
    if (c->state == CS_INITED) return 1;
    if (c->state == CS_INITING) return c->init_thread == t ? 1 : 0;
    if (c->state == CS_ERROR) return 1;
    if (c->super && c->super->state != CS_INITED) {
        if (!vm_init_class(t, c->super)) return 0;
        if (c->super->state != CS_INITED && c->super->init_thread != t) return 0;
    }
    c->state = CS_INITING;
    c->init_thread = t;
    /* ConstantValue for static finals */
    for (int i = 0; i < c->nfields; i++) {
        Field *f = &c->fields[i];
        if (!(f->access & ACC_STATIC) || !f->cv) continue;
        CPEntry *e = &c->cp[f->cv];
        switch (e->tag) {
        case CP_INT: c->statics[f->slot].i = e->v.i; break;
        case CP_FLOAT: c->statics[f->slot].f = e->v.f; break;
        case CP_LONG: c->statics[f->slot].j = e->v.j; break;
        case CP_DOUBLE: c->statics[f->slot].d = e->v.d; break;
        case CP_STRING: c->statics[f->slot].a = cp_string(c, f->cv); break;
        }
    }
    Method *ci = NULL;
    for (int i = 0; i < c->nmethods; i++) if (!strcmp(c->methods[i].name, "<clinit>")) ci = &c->methods[i];
    if (!ci || !ci->code) { c->state = CS_INITED; return 1; }
    if (t->fp >= MAX_FRAMES - 2) { c->state = CS_INITED; return 1; }
    Slot dummy;
    vm_push_frame(t, ci, &dummy);
    t->frames[t->fp - 1].clinit = c;
    return 0;
}

/* ------------------------------------------------------------------ */
/* constant pool resolution                                            */
/* ------------------------------------------------------------------ */
static Object *cp_string(Class *c, int idx)
{
    CPEntry *e = &c->cp[idx];
    if (!e->resolved) {
        e->v.str = vm_intern(c->cp[e->a].v.utf8);
        e->resolved = 1;
    }
    return e->v.str;
}

static Class *cp_class(JThread *t, Class *c, int idx)
{
    CPEntry *e = &c->cp[idx];
    if (e->resolved) return e->v.cls;
    const char *n = c->cp[e->a].v.utf8;
    Class *k = vm_find_class(n);
    if (!k) { vm_throw(t, "java/lang/NoClassDefFoundError", n); return NULL; }
    e->v.cls = k;
    e->resolved = 1;
    return k;
}

static void nat_names(Class *c, int natidx, const char **name, const char **desc)
{
    CPEntry *nat = &c->cp[natidx];
    *name = c->cp[nat->a].v.utf8;
    *desc = c->cp[nat->b].v.utf8;
}

static Field *cp_field(JThread *t, Class *c, int idx)
{
    CPEntry *e = &c->cp[idx];
    if (e->resolved) return e->v.fld;
    Class *k = cp_class(t, c, e->a);
    if (!k) return NULL;
    const char *name, *desc;
    nat_names(c, e->b, &name, &desc);
    Field *f = vm_find_field(k, name, desc);
    if (!f) {
        char m[300];
        snprintf(m, sizeof(m), "%s.%s", k->name, name);
        vm_throw(t, "java/lang/NoSuchFieldError", m);
        return NULL;
    }
    e->v.fld = f;
    e->resolved = 1;
    return f;
}

static Method *cp_method(JThread *t, Class *c, int idx)
{
    CPEntry *e = &c->cp[idx];
    if (e->resolved) return e->v.m;
    Class *k = cp_class(t, c, e->a);
    if (!k) return NULL;
    const char *name, *desc;
    nat_names(c, e->b, &name, &desc);
    Method *m = vm_find_method(k, name, desc);
    if (!m && (k->access & ACC_INTERFACE || k->access & ACC_ABSTRACT)) {
        /* interface / abstract class method declared only in an interface */
        for (Class *q = k; q && !m; q = q->super)
            for (int i = 0; i < q->nifaces && !m; i++) m = vm_find_method(q->ifaces[i], name, desc);
        if (!m) {
            /* search superinterfaces recursively */
            Class *stack[64]; int sn = 0;
            for (Class *q = k; q; q = q->super) for (int i = 0; i < q->nifaces && sn < 64; i++) stack[sn++] = q->ifaces[i];
            while (sn && !m) {
                Class *ic = stack[--sn];
                m = vm_find_method(ic, name, desc);
                for (int i = 0; i < ic->nifaces && sn < 64; i++) stack[sn++] = ic->ifaces[i];
            }
        }
    }
    if (!m) {
        char msg[400];
        snprintf(msg, sizeof(msg), "%s.%s%s", k->name, name, desc);
        vm_throw(t, "java/lang/NoSuchMethodError", msg);
        return NULL;
    }
    e->v.m = m;
    e->resolved = 1;
    return m;
}

/* virtual dispatch cache (class x call site) */
#define VC_SIZE 4096
static struct { Class *cls; void *site; Method *m; } g_vc[VC_SIZE];

static Method *dispatch_slow(Class *cls, Method *rm, void *site)
{
    unsigned h = (unsigned)(((uintptr_t)cls >> 4) ^ ((uintptr_t)site >> 3)) & (VC_SIZE - 1);
    if (g_vc[h].cls == cls && g_vc[h].site == site) return g_vc[h].m;
    Method *m = vm_find_vmethod(cls, rm->name, rm->desc);
    if (!m) m = rm;
    g_vc[h].cls = cls; g_vc[h].site = site; g_vc[h].m = m;
    return m;
}

static inline Method *dispatch(Class *cls, Method *rm, void *site)
{
    if (!(rm->owner->access & ACC_INTERFACE) && rm->vindex >= 0 && rm->vindex < cls->vtable_len && cls->vtable[rm->vindex])
        return cls->vtable[rm->vindex];
    return dispatch_slow(cls, rm, site);
}

/* ------------------------------------------------------------------ */
/* interpreter                                                         */
/* ------------------------------------------------------------------ */
enum {
    Q_GETFIELD = 0xCB, Q_GETFIELD2 = 0xCC, Q_PUTFIELD = 0xCD, Q_PUTFIELD2 = 0xCE,
    Q_IMAX = 0xD0, Q_IMIN = 0xD1, Q_IABS = 0xD2, Q_SCHARAT = 0xD3, Q_SLEN = 0xD4,
    Q_GETSTATIC = 0xD5, Q_GETSTATIC2 = 0xD6, Q_PUTSTATIC = 0xD7, Q_PUTSTATIC2 = 0xD8,
};

static int intrinsic_op(Method *m)
{
    if (!m->intr) {
        int op = 0;
        const char *c = m->owner->name;
        if (!strcmp(c, "java/lang/Math")) {
            if (!strcmp(m->name, "max") && !strcmp(m->desc, "(II)I")) op = Q_IMAX;
            else if (!strcmp(m->name, "min") && !strcmp(m->desc, "(II)I")) op = Q_IMIN;
            else if (!strcmp(m->name, "abs") && !strcmp(m->desc, "(I)I")) op = Q_IABS;
        } else if (!strcmp(c, "java/lang/String")) {
            if (!strcmp(m->name, "charAt") && !strcmp(m->desc, "(I)C")) op = Q_SCHARAT;
            else if (!strcmp(m->name, "length") && !strcmp(m->desc, "()I")) op = Q_SLEN;
        }
        m->intr = op ? op + 1 : 1;
    }
    return m->intr > 1 ? m->intr - 1 : 0;
}

static int instr_len_at(uint8_t *pc) { return (*pc == 0xB9 || *pc == 0xBA) ? 5 : 3; }

#define EXC(cls, msg) do { SAVE(); vm_throw(t, cls, msg); goto exception; } while (0)
#define SAVE() do { f->pc = pc; f->sp = sp; } while (0)
#define LOAD() do { f = &t->frames[t->fp - 1]; m = f->m; pc = f->pc; sp = f->sp; lv = f->locals; cls = m->owner; } while (0)
#define U16(p) ((uint16_t)(((p)[0] << 8) | (p)[1]))
#define S16(p) ((int16_t)(((p)[0] << 8) | (p)[1]))
#define S32(p) ((int32_t)(((uint32_t)(p)[0] << 24) | ((p)[1] << 16) | ((p)[2] << 8) | (p)[3]))
#define NULLCHK(o) do { if (!(o)) EXC("java/lang/NullPointerException", NULL); } while (0)
#define BOUNDS(a, i) do { if ((uint32_t)(i) >= (uint32_t)(a)->length) { char _b[40]; snprintf(_b, 40, "%d", (int)(i)); EXC("java/lang/ArrayIndexOutOfBoundsException", _b); } } while (0)

static int64_t ldiv_safe(int64_t a, int64_t b) { if (b == -1) return -a; return a / b; }
static int64_t lrem_safe(int64_t a, int64_t b) { if (b == -1) return 0; return a % b; }
static int32_t f2i(double v) { if (v != v) return 0; if (v >= 2147483647.0) return 0x7fffffff; if (v <= -2147483648.0) return (int32_t)0x80000000; return (int32_t)v; }
static int64_t f2l(double v) { if (v != v) return 0; if (v >= 9223372036854775807.0) return INT64_MAX; if (v <= -9223372036854775808.0) return INT64_MIN; return (int64_t)v; }

static Array *multi_new(Class *ac, int32_t *dims, int nd)
{
    Array *a = vm_new_array(ac, dims[0]);
    if (nd > 1 && ac->ecls && a)
        for (int i = 0; i < dims[0]; i++) a->u.a[i] = (Object *)multi_new(ac->ecls, dims + 1, nd - 1);
    return a;
}

/* returns: 0 slice used up / yielded, 1 thread blocked, 2 thread finished */
static int interp(JThread *t, int budget)
{
    Frame *f;
    Method *m;
    uint8_t *pc;
    Slot *sp, *lv;
    Class *cls;
    if (t->exc) { LOAD(); goto exception; }
    LOAD();

    while (budget-- > 0) {
        uint8_t op = *pc;
#ifdef PROF
        m->icount++;
#endif
        switch (op) {
        case 0x00: pc++; break;
        case 0x01: (sp++)->a = NULL; pc++; break;
        case 0x02: case 0x03: case 0x04: case 0x05: case 0x06: case 0x07: case 0x08:
            (sp++)->i = op - 0x03; pc++; break;
        case 0x09: case 0x0A: sp->j = op - 0x09; sp += 2; pc++; break;
        case 0x0B: case 0x0C: case 0x0D: (sp++)->f = (float)(op - 0x0B); pc++; break;
        case 0x0E: case 0x0F: sp->d = op - 0x0E; sp += 2; pc++; break;
        case 0x10: (sp++)->i = (int8_t)pc[1]; pc += 2; break;
        case 0x11: (sp++)->i = S16(pc + 1); pc += 3; break;
        case 0x12: case 0x13: {
            int idx = op == 0x12 ? pc[1] : U16(pc + 1);
            CPEntry *e = &cls->cp[idx];
            if (e->tag == CP_INT) (sp++)->i = e->v.i;
            else if (e->tag == CP_FLOAT) (sp++)->f = e->v.f;
            else if (e->tag == CP_STRING) (sp++)->a = cp_string(cls, idx);
            else if (e->tag == CP_CLASS) {
                SAVE();
                Class *k = cp_class(t, cls, idx);
                if (!k) goto exception;
                (sp++)->a = vm_class_object(k);
            }
            pc += op == 0x12 ? 2 : 3;
            break;
        }
        case 0x14: {
            CPEntry *e = &cls->cp[U16(pc + 1)];
            if (e->tag == CP_LONG) sp->j = e->v.j; else sp->d = e->v.d;
            sp += 2; pc += 3; break;
        }
        /* loads */
        case 0x15: case 0x17: case 0x19: *sp++ = lv[pc[1]]; pc += 2; break;
        case 0x16: case 0x18: sp[0] = lv[pc[1]]; sp += 2; pc += 2; break;
        case 0x1A: case 0x1B: case 0x1C: case 0x1D: *sp++ = lv[op - 0x1A]; pc++; break;
        case 0x1E: case 0x1F: case 0x20: case 0x21: sp[0] = lv[op - 0x1E]; sp += 2; pc++; break;
        case 0x22: case 0x23: case 0x24: case 0x25: *sp++ = lv[op - 0x22]; pc++; break;
        case 0x26: case 0x27: case 0x28: case 0x29: sp[0] = lv[op - 0x26]; sp += 2; pc++; break;
        case 0x2A: case 0x2B: case 0x2C: case 0x2D: *sp++ = lv[op - 0x2A]; pc++; break;
        /* array loads */
        case 0x2E: case 0x30: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].i = a->u.i[i]; pc++; break; }
        case 0x2F: case 0x31: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].j = a->u.j[i]; sp++; pc++; break; }
        case 0x32: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].a = a->u.a[i]; pc++; break; }
        case 0x33: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].i = a->u.b[i]; pc++; break; }
        case 0x34: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].i = a->u.c[i]; pc++; break; }
        case 0x35: { int i = (--sp)->i; Array *a = sp[-1].a; NULLCHK(a); BOUNDS(a, i); sp[-1].i = a->u.s[i]; pc++; break; }
        /* stores */
        case 0x36: case 0x38: case 0x3A: lv[pc[1]] = *--sp; pc += 2; break;
        case 0x37: case 0x39: sp -= 2; lv[pc[1]] = sp[0]; pc += 2; break;
        case 0x3B: case 0x3C: case 0x3D: case 0x3E: lv[op - 0x3B] = *--sp; pc++; break;
        case 0x3F: case 0x40: case 0x41: case 0x42: sp -= 2; lv[op - 0x3F] = sp[0]; pc++; break;
        case 0x43: case 0x44: case 0x45: case 0x46: lv[op - 0x43] = *--sp; pc++; break;
        case 0x47: case 0x48: case 0x49: case 0x4A: sp -= 2; lv[op - 0x47] = sp[0]; pc++; break;
        case 0x4B: case 0x4C: case 0x4D: case 0x4E: lv[op - 0x4B] = *--sp; pc++; break;
        /* array stores */
        case 0x4F: case 0x51: { sp -= 3; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i); a->u.i[sp[1].i] = sp[2].i; pc++; break; }
        case 0x50: case 0x52: { sp -= 4; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i); a->u.j[sp[1].i] = sp[2].j; pc++; break; }
        case 0x53: {
            sp -= 3; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i);
            Object *v = sp[2].a;
            if (v && a->cls->ecls && !vm_instanceof(v->cls, a->cls->ecls)) { sp += 3; EXC("java/lang/ArrayStoreException", v->cls->name); }
            a->u.a[sp[1].i] = v; pc++; break;
        }
        case 0x54: { sp -= 3; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i); a->u.b[sp[1].i] = (int8_t)sp[2].i; pc++; break; }
        case 0x55: { sp -= 3; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i); a->u.c[sp[1].i] = (uint16_t)sp[2].i; pc++; break; }
        case 0x56: { sp -= 3; Array *a = sp[0].a; NULLCHK(a); BOUNDS(a, sp[1].i); a->u.s[sp[1].i] = (int16_t)sp[2].i; pc++; break; }
        /* stack */
        case 0x57: sp--; pc++; break;
        case 0x58: sp -= 2; pc++; break;
        case 0x59: sp[0] = sp[-1]; sp++; pc++; break;
        case 0x5A: { Slot a = sp[-1], b = sp[-2]; sp[-2] = a; sp[-1] = b; sp[0] = a; sp++; pc++; break; }
        case 0x5B: { Slot a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = a; sp[-2] = c; sp[-1] = b; sp[0] = a; sp++; pc++; break; }
        case 0x5C: sp[0] = sp[-2]; sp[1] = sp[-1]; sp += 2; pc++; break;
        case 0x5D: { Slot a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = b; sp[-2] = a; sp[-1] = c; sp[0] = b; sp[1] = a; sp += 2; pc++; break; }
        case 0x5E: { Slot a = sp[-1], b = sp[-2], c = sp[-3], d = sp[-4]; sp[-4] = b; sp[-3] = a; sp[-2] = d; sp[-1] = c; sp[0] = b; sp[1] = a; sp += 2; pc++; break; }
        case 0x5F: { Slot a = sp[-1]; sp[-1] = sp[-2]; sp[-2] = a; pc++; break; }
        /* int arithmetic */
        case 0x60: sp--; sp[-1].i = (int32_t)((uint32_t)sp[-1].i + (uint32_t)sp[0].i); pc++; break;
        case 0x61: sp -= 2; sp[-2].j = (int64_t)((uint64_t)sp[-2].j + (uint64_t)sp[0].j); pc++; break;
        case 0x62: sp--; sp[-1].f += sp[0].f; pc++; break;
        case 0x63: sp -= 2; sp[-2].d += sp[0].d; pc++; break;
        case 0x64: sp--; sp[-1].i = (int32_t)((uint32_t)sp[-1].i - (uint32_t)sp[0].i); pc++; break;
        case 0x65: sp -= 2; sp[-2].j = (int64_t)((uint64_t)sp[-2].j - (uint64_t)sp[0].j); pc++; break;
        case 0x66: sp--; sp[-1].f -= sp[0].f; pc++; break;
        case 0x67: sp -= 2; sp[-2].d -= sp[0].d; pc++; break;
        case 0x68: sp--; sp[-1].i = (int32_t)((uint32_t)sp[-1].i * (uint32_t)sp[0].i); pc++; break;
        case 0x69: sp -= 2; sp[-2].j = (int64_t)((uint64_t)sp[-2].j * (uint64_t)sp[0].j); pc++; break;
        case 0x6A: sp--; sp[-1].f *= sp[0].f; pc++; break;
        case 0x6B: sp -= 2; sp[-2].d *= sp[0].d; pc++; break;
        case 0x6C: sp--; if (!sp[0].i) { sp++; EXC("java/lang/ArithmeticException", "/ by zero"); }
            sp[-1].i = (sp[0].i == -1) ? (int32_t)(0u - (uint32_t)sp[-1].i) : sp[-1].i / sp[0].i; pc++; break;
        case 0x6D: sp -= 2; if (!sp[0].j) { sp += 2; EXC("java/lang/ArithmeticException", "/ by zero"); } sp[-2].j = ldiv_safe(sp[-2].j, sp[0].j); pc++; break;
        case 0x6E: sp--; sp[-1].f /= sp[0].f; pc++; break;
        case 0x6F: sp -= 2; sp[-2].d /= sp[0].d; pc++; break;
        case 0x70: sp--; if (!sp[0].i) { sp++; EXC("java/lang/ArithmeticException", "/ by zero"); }
            sp[-1].i = (sp[0].i == -1) ? 0 : sp[-1].i % sp[0].i; pc++; break;
        case 0x71: sp -= 2; if (!sp[0].j) { sp += 2; EXC("java/lang/ArithmeticException", "/ by zero"); } sp[-2].j = lrem_safe(sp[-2].j, sp[0].j); pc++; break;
        case 0x72: sp--; sp[-1].f = fmodf(sp[-1].f, sp[0].f); pc++; break;
        case 0x73: sp -= 2; sp[-2].d = fmod(sp[-2].d, sp[0].d); pc++; break;
        case 0x74: sp[-1].i = (int32_t)(0u - (uint32_t)sp[-1].i); pc++; break;
        case 0x75: sp[-2].j = (int64_t)(0ull - (uint64_t)sp[-2].j); pc++; break;
        case 0x76: sp[-1].f = -sp[-1].f; pc++; break;
        case 0x77: sp[-2].d = -sp[-2].d; pc++; break;
        case 0x78: sp--; sp[-1].i = (int32_t)((uint32_t)sp[-1].i << (sp[0].i & 31)); pc++; break;
        case 0x79: sp--; sp[-2].j = (int64_t)((uint64_t)sp[-2].j << (sp[0].i & 63)); pc++; break;
        case 0x7A: sp--; sp[-1].i = sp[-1].i >> (sp[0].i & 31); pc++; break;
        case 0x7B: sp--; sp[-2].j = sp[-2].j >> (sp[0].i & 63); pc++; break;
        case 0x7C: sp--; sp[-1].i = (int32_t)((uint32_t)sp[-1].i >> (sp[0].i & 31)); pc++; break;
        case 0x7D: sp--; sp[-2].j = (int64_t)((uint64_t)sp[-2].j >> (sp[0].i & 63)); pc++; break;
        case 0x7E: sp--; sp[-1].i &= sp[0].i; pc++; break;
        case 0x7F: sp -= 2; sp[-2].j &= sp[0].j; pc++; break;
        case 0x80: sp--; sp[-1].i |= sp[0].i; pc++; break;
        case 0x81: sp -= 2; sp[-2].j |= sp[0].j; pc++; break;
        case 0x82: sp--; sp[-1].i ^= sp[0].i; pc++; break;
        case 0x83: sp -= 2; sp[-2].j ^= sp[0].j; pc++; break;
        case 0x84: lv[pc[1]].i = (int32_t)((uint32_t)lv[pc[1]].i + (uint32_t)(int8_t)pc[2]); pc += 3; break;
        /* conversions */
        case 0x85: { int32_t v = sp[-1].i; sp[-1].j = v; sp++; pc++; break; }
        case 0x86: sp[-1].f = (float)sp[-1].i; pc++; break;
        case 0x87: { int32_t v = sp[-1].i; sp[-1].d = v; sp++; pc++; break; }
        case 0x88: sp--; sp[-1].i = (int32_t)sp[-1].j; pc++; break;
        case 0x89: sp--; sp[-1].f = (float)sp[-1].j; pc++; break;
        case 0x8A: sp[-2].d = (double)sp[-2].j; pc++; break;
        case 0x8B: sp[-1].i = f2i(sp[-1].f); pc++; break;
        case 0x8C: { float v = sp[-1].f; sp[-1].j = f2l(v); sp++; pc++; break; }
        case 0x8D: { float v = sp[-1].f; sp[-1].d = v; sp++; pc++; break; }
        case 0x8E: sp--; sp[-1].i = f2i(sp[-1].d); pc++; break;
        case 0x8F: sp[-2].j = f2l(sp[-2].d); pc++; break;
        case 0x90: sp--; sp[-1].f = (float)sp[-1].d; pc++; break;
        case 0x91: sp[-1].i = (int8_t)sp[-1].i; pc++; break;
        case 0x92: sp[-1].i = (uint16_t)sp[-1].i; pc++; break;
        case 0x93: sp[-1].i = (int16_t)sp[-1].i; pc++; break;
        /* compare */
        case 0x94: sp -= 3; sp[-1].i = sp[-1].j < sp[1].j ? -1 : sp[-1].j > sp[1].j ? 1 : 0; pc++; break;
        case 0x95: case 0x96: { sp--; float a = sp[-1].f, b = sp[0].f;
            sp[-1].i = a < b ? -1 : a > b ? 1 : a == b ? 0 : (op == 0x95 ? -1 : 1); pc++; break; }
        case 0x97: case 0x98: { sp -= 3; double a = sp[-1].d, b = sp[1].d;
            sp[-1].i = a < b ? -1 : a > b ? 1 : a == b ? 0 : (op == 0x97 ? -1 : 1); pc++; break; }
        /* branches */
#define BR(cond) do { if (cond) pc += S16(pc + 1); else pc += 3; } while (0)
        case 0x99: sp--; BR(sp[0].i == 0); break;
        case 0x9A: sp--; BR(sp[0].i != 0); break;
        case 0x9B: sp--; BR(sp[0].i < 0); break;
        case 0x9C: sp--; BR(sp[0].i >= 0); break;
        case 0x9D: sp--; BR(sp[0].i > 0); break;
        case 0x9E: sp--; BR(sp[0].i <= 0); break;
        case 0x9F: sp -= 2; BR(sp[0].i == sp[1].i); break;
        case 0xA0: sp -= 2; BR(sp[0].i != sp[1].i); break;
        case 0xA1: sp -= 2; BR(sp[0].i < sp[1].i); break;
        case 0xA2: sp -= 2; BR(sp[0].i >= sp[1].i); break;
        case 0xA3: sp -= 2; BR(sp[0].i > sp[1].i); break;
        case 0xA4: sp -= 2; BR(sp[0].i <= sp[1].i); break;
        case 0xA5: sp -= 2; BR(sp[0].a == sp[1].a); break;
        case 0xA6: sp -= 2; BR(sp[0].a != sp[1].a); break;
        case 0xA7: pc += S16(pc + 1); break;
        case 0xA8: (sp++)->a = (void *)(uintptr_t)(pc + 3 - m->code); pc += S16(pc + 1); break;
        case 0xA9: pc = m->code + (uintptr_t)lv[pc[1]].a; break;
        case 0xAA: {
            uint8_t *base = pc;
            uint8_t *p = m->code + (((pc - m->code) + 4) & ~3);
            int32_t def = S32(p), lo = S32(p + 4), hi = S32(p + 8);
            int32_t k = (--sp)->i;
            if (k < lo || k > hi) pc = base + def;
            else pc = base + S32(p + 12 + (k - lo) * 4);
            break;
        }
        case 0xAB: {
            uint8_t *base = pc;
            uint8_t *p = m->code + (((pc - m->code) + 4) & ~3);
            int32_t def = S32(p), n = S32(p + 4);
            int32_t k = (--sp)->i;
            int lo = 0, hi = n - 1, target = def;
            while (lo <= hi) {
                int mid = (lo + hi) >> 1;
                int32_t key = S32(p + 8 + mid * 8);
                if (key == k) { target = S32(p + 12 + mid * 8); break; }
                if (key < k) lo = mid + 1; else hi = mid - 1;
            }
            pc = base + target;
            break;
        }
        /* returns */
        case 0xAC: case 0xAD: case 0xAE: case 0xAF: case 0xB0: case 0xB1: {
            Slot r0 = { 0 }, r1 = { 0 };
            int nret = 0;
            if (op == 0xAD || op == 0xAF) { r0 = sp[-2]; nret = 2; }
            else if (op != 0xB1) { r0 = sp[-1]; nret = 1; }
            if (f->sync) vm_mon_exit(t, f->sync);
            if (f->clinit) f->clinit->state = CS_INITED;
            Object *ovr = f->ret_override;
            int drop = f->clinit != NULL;
            t->fp--;
            if (t->fp == 0) { t->state = TS_DEAD; return 2; }
            LOAD();
            if (drop) break;          /* <clinit> finished: re-execute the triggering instruction */
            pc += instr_len_at(pc);
            if (ovr) (sp++)->a = ovr;
            else if (nret == 1) *sp++ = r0;
            else if (nret == 2) { sp[0] = r0; sp[1] = r1; sp += 2; }
            break;
        }
        /* fields */
        case 0xB2: case 0xB3: {
            SAVE();
            Field *fl = cp_field(t, cls, U16(pc + 1));
            if (!fl) goto exception;
            if (fl->owner->state != CS_INITED) {
                int fp0 = t->fp;
                if (!vm_init_class(t, fl->owner)) { if (t->fp != fp0) { LOAD(); break; } return 0; }
            }
            Slot *st = &fl->owner->statics[fl->slot];
            char ty = fl->desc[0];
            if (fl->owner->state == CS_INITED) {
                int w2 = ty == 'J' || ty == 'D';
                pc[0] = op == 0xB2 ? (w2 ? Q_GETSTATIC2 : Q_GETSTATIC) : (w2 ? Q_PUTSTATIC2 : Q_PUTSTATIC);
            }
            if (op == 0xB2) {
                if (ty == 'J' || ty == 'D') { sp[0] = *st; sp += 2; }
                else *sp++ = *st;
            } else {
                if (ty == 'J' || ty == 'D') { sp -= 2; *st = sp[0]; }
                else {
                    sp--;
                    if (ty == 'Z' || ty == 'B') st->i = (int8_t)sp[0].i;
                    else if (ty == 'C') st->i = (uint16_t)sp[0].i;
                    else if (ty == 'S') st->i = (int16_t)sp[0].i;
                    else *st = sp[0];
                }
            }
            pc += 3;
            break;
        }
        case 0xB4: case 0xB5: {
            SAVE();
            Field *fl = cp_field(t, cls, U16(pc + 1));
            if (!fl) goto exception;
            char ty = fl->desc[0];
            int wide = ty == 'J' || ty == 'D';
            if (fl->slot < 65536) {
                pc[0] = op == 0xB4 ? (wide ? Q_GETFIELD2 : Q_GETFIELD) : (wide ? Q_PUTFIELD2 : Q_PUTFIELD);
                pc[1] = fl->slot >> 8; pc[2] = fl->slot & 0xFF;
            }
            if (op == 0xB4) {
                Object *o = sp[-1].a; NULLCHK(o);
                if (wide) { sp[-1] = o->fields[fl->slot]; sp++; } else sp[-1] = o->fields[fl->slot];
            } else {
                if (wide) { sp -= 3; Object *o = sp[0].a; if (!o) { sp += 3; EXC("java/lang/NullPointerException", NULL); } o->fields[fl->slot] = sp[1]; }
                else { sp -= 2; Object *o = sp[0].a; if (!o) { sp += 2; EXC("java/lang/NullPointerException", NULL); } o->fields[fl->slot] = sp[1]; }
            }
            pc += 3;
            break;
        }
        case Q_GETSTATIC: { Field *fl = cls->cp[U16(pc + 1)].v.fld; *sp++ = fl->owner->statics[fl->slot]; pc += 3; break; }
        case Q_GETSTATIC2: { Field *fl = cls->cp[U16(pc + 1)].v.fld; sp[0] = fl->owner->statics[fl->slot]; sp += 2; pc += 3; break; }
        case Q_PUTSTATIC: { Field *fl = cls->cp[U16(pc + 1)].v.fld; fl->owner->statics[fl->slot] = *--sp; pc += 3; break; }
        case Q_PUTSTATIC2: { Field *fl = cls->cp[U16(pc + 1)].v.fld; sp -= 2; fl->owner->statics[fl->slot] = sp[0]; pc += 3; break; }
        case Q_IMAX: sp--; if (sp[0].i > sp[-1].i) sp[-1].i = sp[0].i; pc += 3; break;
        case Q_IMIN: sp--; if (sp[0].i < sp[-1].i) sp[-1].i = sp[0].i; pc += 3; break;
        case Q_IABS: if (sp[-1].i < 0) sp[-1].i = -sp[-1].i; pc += 3; break;
        case Q_SLEN: { Object *o = sp[-1].a; NULLCHK(o); sp[-1].i = o->fields[vm_string_field_count].i; pc += 3; break; }
        case Q_SCHARAT: {
            Object *o = sp[-2].a; NULLCHK(o);
            int i = sp[-1].i;
            if ((uint32_t)i >= (uint32_t)o->fields[vm_string_field_count].i) { char b[24]; snprintf(b, 24, "%d", i); EXC("java/lang/StringIndexOutOfBoundsException", b); }
            Array *v = o->fields[vm_string_field_value].a;
            sp--;
            sp[-1].i = v->u.c[o->fields[vm_string_field_offset].i + i];
            pc += 3;
            break;
        }
        case Q_GETFIELD: { Object *o = sp[-1].a; NULLCHK(o); sp[-1] = o->fields[U16(pc + 1)]; pc += 3; break; }
        case Q_GETFIELD2: { Object *o = sp[-1].a; NULLCHK(o); sp[-1] = o->fields[U16(pc + 1)]; sp++; pc += 3; break; }
        case Q_PUTFIELD: { Object *o = sp[-2].a; NULLCHK(o); o->fields[U16(pc + 1)] = sp[-1]; sp -= 2; pc += 3; break; }
        case Q_PUTFIELD2: { Object *o = sp[-3].a; NULLCHK(o); o->fields[U16(pc + 1)] = sp[-2]; sp -= 3; pc += 3; break; }
        /* invokes */
        case 0xB6: case 0xB7: case 0xB8: case 0xB9: {
            SAVE();
            CPEntry *site = &cls->cp[U16(pc + 1)];
            Method *rm = cp_method(t, cls, U16(pc + 1));
            if (!rm) goto exception;
            Method *tm = rm;
            Slot *args = sp - rm->nargs;
            if (op != 0xB9) {
                int q = intrinsic_op(rm);
                if (q) { pc[0] = q; break; }      /* re-dispatch as the quick form */
            }
            if (op == 0xB8) {
                if (rm->owner->state != CS_INITED) {
                    int fp0 = t->fp;
                    if (!vm_init_class(t, rm->owner)) { if (t->fp != fp0) { LOAD(); break; } return 0; }
                }
            } else {
                Object *o = args[0].a;
                if (!o) EXC("java/lang/NullPointerException", rm->name);
                if (op == 0xB6 || op == 0xB9) {
                    if (!(rm->access & ACC_PRIVATE) && rm->name[0] != '<') tm = dispatch(o->cls, rm, site);
                } else if (rm->name[0] != '<' && !(rm->access & ACC_PRIVATE) && rm->owner != cls && vm_instanceof(cls, rm->owner)) {
                    /* invokespecial super.method() */
                    tm = dispatch_slow(cls->super, rm, (char *)site + 1);
                }
            }
            if (tm->access & ACC_ABSTRACT) EXC("java/lang/AbstractMethodError", tm->name);
            if (tm->native || (tm->access & ACC_NATIVE)) {
                if (!tm->native) {
                    char msg[300];
                    snprintf(msg, sizeof(msg), "%s.%s%s", tm->owner->name, tm->name, tm->desc);
                    EXC("java/lang/UnsatisfiedLinkError", msg);
                }
                Slot ret[2] = { { 0 }, { 0 } };
                vm_current = t;
                int fp0 = t->fp;
                tm->calls++;
                if (vm_native_trace && tm->calls <= 12) vm_native_trace(tm);
                int r = tm->native(t, args, ret);
                if (r == NAT_EXC) goto exception;
                if (r == NAT_FRAME) {
                    /* the native pushed frame(s) on top of ours */
                    f = &t->frames[fp0 - 1];
                    f->sp = args;
                    f->pc = pc;
                    LOAD();
                    break;
                }
                sp = args;
                char rt = tm->ret;
                Slot *dst = sp;
                if (rt == 'J' || rt == 'D') { sp[0] = ret[0]; sp += 2; }
                else if (rt != 'V') {
                    if (rt == 'Z' || rt == 'B') ret[0].i = (int8_t)ret[0].i;
                    else if (rt == 'C') ret[0].i = (uint16_t)ret[0].i;
                    else if (rt == 'S') ret[0].i = (int16_t)ret[0].i;
                    *sp++ = ret[0];
                }
                pc += op == 0xB9 ? 5 : 3;
                if (r == NAT_BLOCK) {
                    t->block_ret = (rt != 'V') ? dst : NULL;
                    SAVE();
                    return 1;
                }
                break;
            }
            if (!tm->code) EXC("java/lang/AbstractMethodError", tm->name);
            if (t->fp >= MAX_FRAMES || args + tm->max_locals + tm->max_stack >= t->stack + STACK_SLOTS)
                EXC("java/lang/StackOverflowError", tm->name);
            Object *syncobj = NULL;
            if (tm->access & ACC_SYNCHRONIZED) {
                syncobj = (tm->access & ACC_STATIC) ? vm_class_object(tm->owner) : args[0].a;
                if (!vm_mon_enter(t, syncobj)) { SAVE(); return 0; }   /* retry later */
            }
            /* new frame: arguments become locals */
            f->sp = args;
            Frame *nf = &t->frames[t->fp++];
            nf->m = tm;
            nf->locals = args;
            for (int i = tm->nargs; i < tm->max_locals; i++) args[i].j = 0;
            nf->sp = args + tm->max_locals;
            nf->pc = tm->code;
            nf->ret_override = NULL;
            nf->clinit = NULL;
            nf->sync = syncobj;
            tm->calls++;
            LOAD();
            break;
        }
        case 0xBA: EXC("java/lang/UnsupportedOperationException", "invokedynamic");
        /* objects */
        case 0xBB: {
            SAVE();
            Class *k = cp_class(t, cls, U16(pc + 1));
            if (!k) goto exception;
            if (k->state != CS_INITED) {
                int fp0 = t->fp;
                if (!vm_init_class(t, k)) { if (t->fp != fp0) { LOAD(); break; } return 0; }
            }
            Object *o = vm_new_object(k);
            if (!o) EXC("java/lang/OutOfMemoryError", k->name);
            (sp++)->a = o;
            pc += 3;
            break;
        }
        case 0xBC: {
            static const char tc[] = "????ZCFDBSIJ";
            int n = sp[-1].i;
            if (n < 0) EXC("java/lang/NegativeArraySizeException", NULL);
            Array *a = vm_new_prim_array(tc[pc[1]], n);
            if (!a) EXC("java/lang/OutOfMemoryError", NULL);
            sp[-1].a = a;
            pc += 2;
            break;
        }
        case 0xBD: {
            SAVE();
            Class *k = cp_class(t, cls, U16(pc + 1));
            if (!k) goto exception;
            int n = sp[-1].i;
            if (n < 0) EXC("java/lang/NegativeArraySizeException", NULL);
            char d[512];
            if (k->is_array) snprintf(d, sizeof(d), "[%s", k->name); else snprintf(d, sizeof(d), "[L%s;", k->name);
            Array *a = vm_new_array(vm_array_class(d), n);
            if (!a) EXC("java/lang/OutOfMemoryError", NULL);
            sp[-1].a = a;
            pc += 3;
            break;
        }
        case 0xBE: { Array *a = sp[-1].a; NULLCHK(a); sp[-1].i = a->length; pc++; break; }
        case 0xBF: {
            Object *e = sp[-1].a;
            SAVE();
            if (!e) { vm_throw(t, "java/lang/NullPointerException", NULL); goto exception; }
            t->exc = e;
            goto exception;
        }
        case 0xC0: case 0xC1: {
            SAVE();
            Class *k = cp_class(t, cls, U16(pc + 1));
            if (!k) goto exception;
            Object *o = sp[-1].a;
            if (op == 0xC0) {
                if (o && !vm_instanceof(o->cls, k)) {
                    char msg[300];
                    snprintf(msg, sizeof(msg), "%s -> %s", o->cls->name, k->name);
                    EXC("java/lang/ClassCastException", msg);
                }
            } else sp[-1].i = o && vm_instanceof(o->cls, k);
            pc += 3;
            break;
        }
        case 0xC2: {
            Object *o = sp[-1].a; NULLCHK(o);
            if (!vm_mon_enter(t, o)) { SAVE(); return 0; }
            sp--; pc++;
            break;
        }
        case 0xC3: { Object *o = sp[-1].a; NULLCHK(o); vm_mon_exit(t, o); sp--; pc++; break; }
        case 0xC4: {
            uint8_t o2 = pc[1];
            int idx = U16(pc + 2);
            switch (o2) {
            case 0x15: case 0x17: case 0x19: *sp++ = lv[idx]; break;
            case 0x16: case 0x18: sp[0] = lv[idx]; sp += 2; break;
            case 0x36: case 0x38: case 0x3A: lv[idx] = *--sp; break;
            case 0x37: case 0x39: sp -= 2; lv[idx] = sp[0]; break;
            case 0xA9: pc = m->code + (uintptr_t)lv[idx].a; goto next;
            case 0x84: lv[idx].i += S16(pc + 4); pc += 6; goto next;
            }
            pc += 4;
        next:
            break;
        }
        case 0xC5: {
            SAVE();
            Class *k = cp_class(t, cls, U16(pc + 1));
            if (!k) goto exception;
            int nd = pc[3];
            int32_t dims[16];
            sp -= nd;
            for (int i = 0; i < nd && i < 16; i++) { dims[i] = sp[i].i; if (dims[i] < 0) { sp += nd; EXC("java/lang/NegativeArraySizeException", NULL); } }
            (sp++)->a = multi_new(k, dims, nd);
            pc += 4;
            break;
        }
        case 0xC6: sp--; BR(sp[0].a == NULL); break;
        case 0xC7: sp--; BR(sp[0].a != NULL); break;
        case 0xC8: pc += S32(pc + 1); break;
        case 0xC9: (sp++)->a = (void *)(uintptr_t)(pc + 5 - m->code); pc += S32(pc + 1); break;
        default: {
            char msg[64];
            snprintf(msg, sizeof(msg), "bad opcode 0x%02X", op);
            EXC("java/lang/InternalError", msg);
        }
        }
        continue;

    exception:
        /* find a handler, unwinding frames */
        for (;;) {
            Frame *ef = &t->frames[t->fp - 1];
            Method *em = ef->m;
            int off = (int)(ef->pc - em->code);
            int found = -1;
            for (int i = 0; i < em->nex; i++) {
                ExEntry *x = &em->ex[i];
                if (off < x->start || off >= x->end) continue;
                if (x->type) {
                    Object *saved = t->exc;
                    t->exc = NULL;
                    Class *ct = cp_class(t, em->owner, x->type);
                    t->exc = saved;
                    if (!ct || !vm_instanceof(saved->cls, ct)) continue;
                }
                found = x->handler;
                break;
            }
            if (found >= 0) {
                ef->pc = em->code + found;
                ef->sp = ef->locals + em->max_locals;
                (ef->sp++)->a = t->exc;
                t->exc = NULL;
                LOAD();
                break;
            }
            if (ef->sync) vm_mon_exit(t, ef->sync);
            if (ef->clinit) ef->clinit->state = CS_INITED;
            t->fp--;
            if (t->fp == 0) {
                Object *e = t->exc;
                char a[300] = "", b[2048] = "";
                Class *ec = e->cls;
                int ms = vm_field_slot(ec, "detailMessage"), ts = vm_field_slot(ec, "vmTrace");
                if (ms >= 0 && e->fields[ms].a) vm_string_utf8(e->fields[ms].a, a, sizeof(a));
                if (ts >= 0 && e->fields[ts].a) vm_string_utf8(e->fields[ts].a, b, sizeof(b));
                vm_log("Uncaught %s: %s (thread %d)\n%s", ec->name, a, t->id, b);
                t->exc = NULL;
                t->state = TS_DEAD;
                return 2;
            }
        }
    }
    SAVE();
    return 0;
}

/* ------------------------------------------------------------------ */
/* scheduler                                                           */
/* ------------------------------------------------------------------ */
void vm_wake_event_threads(void)
{
    for (JThread *t = vm_threads; t; t = t->next)
        if (t->state == TS_EVENT) t->state = TS_RUNNABLE;
}

int (*vm_event_fill)(JThread *t);     /* set by the MIDP layer: fills a waiting event thread's result */
uint64_t vm_time_us(void);
uint64_t vm_busy_us, vm_instr;
static int g_stats = -1;

void vm_dump_profile(void);
int vm_run(void)
{
    int64_t last_poll = 0;
    while (!vm_exit_requested) {
        int64_t now = vm_time_ms();
        int ran = 0, alive = 0;
        int64_t next_wake = now + 20;
        for (JThread *t = vm_threads; t; t = t->next) {
            if (t->state == TS_DEAD) continue;
            if (!t->daemon) alive++;
            if (t->state == TS_SLEEPING) {
                if (now >= t->wake_at) t->state = TS_RUNNABLE;
                else if (t->wake_at < next_wake) next_wake = t->wake_at;
            }
            if (t->state == TS_WAITING && t->wake_at && now >= t->wake_at) t->state = TS_BLOCKED;
            if (t->state == TS_WAITING && t->wake_at && t->wake_at < next_wake) next_wake = t->wake_at;
            if (t->state == TS_BLOCKED) {
                Object *o = t->wait_obj;
                if (!o || !o->mon || !o->mon->owner) {
                    if (o) { if (!o->mon) o->mon = calloc(1, sizeof(Monitor)); o->mon->owner = t; o->mon->count = t->wait_count; }
                    t->wait_obj = NULL;
                    t->state = TS_RUNNABLE;
                }
            }
            if (t->state == TS_EVENT && vm_event_fill && vm_event_fill(t)) t->state = TS_RUNNABLE;
            if (t->state != TS_RUNNABLE) continue;
            vm_current = t;
            uint64_t t0 = vm_time_us();
            interp(t, 20000);
            vm_busy_us += vm_time_us() - t0;
            ran++;
            if (vm_exit_requested) break;
        }
        if (!alive) break;
        now = vm_time_ms();
        if (g_stats < 0) g_stats = getenv("M7L_STATS") != NULL;
        if (g_stats) {
            static int64_t last;
            if (now - last >= 2000) {
                if (last) vm_log("[stats] busy %.1f%% heap %uKB\n", vm_busy_us / 10.0 / (now - last), (unsigned)(vm_heap_bytes / 1024));
                vm_busy_us = 0;
                last = now;
            }
        }
        if (now - last_poll >= 4 || !ran) { plat_poll(); last_poll = now; }
        vm_maybe_gc();
        if (!ran) {
            int ms = (int)(next_wake - vm_time_ms());
            if (ms > 0) plat_idle(ms > 10 ? 10 : ms);
        }
    }
    return 0;
}
