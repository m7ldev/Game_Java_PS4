/*
 * M7L JAVA - native methods: java.lang / java.io / rms / midlet
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>
#include <sys/stat.h>
#include "vm.h"

char *vm_stack_trace(JThread *t, char *buf, int n);
int vm_mon_enter(JThread *t, Object *o);
void vm_mon_exit(JThread *t, Object *o);
Object *vm_intern_obj(Object *s);
extern char g_rms_dir[512];

#define N(name) static int name(JThread *t, Slot *a, Slot *r)
#define UNUSED (void)t; (void)a; (void)r

static Class *class_of_mirror(Object *m)
{
    int s = vm_field_slot(m->cls, "vmref");
    return (Class *)m->fields[s].a;
}

static Object *str(const char *s) { return s ? vm_new_string(s) : NULL; }

/* ---------------- java.lang.Object ---------------- */
N(obj_getClass) { (void)t; r->a = vm_class_object(((Object *)a[0].a)->cls); return NAT_OK; }
N(obj_hashCode) { (void)t; r->i = (int32_t)((Object *)a[0].a)->hash; return NAT_OK; }
N(obj_clone)
{
    Object *o = a[0].a;
    Class *c = o->cls;
    if (c->is_array) {
        Array *s = (Array *)o;
        Array *d = vm_new_array(c, s->length);
        memcpy(&d->u, &s->u, (size_t)c->esize * s->length);
        r->a = d;
    } else {
        Object *d = vm_new_object(c);
        memcpy(d->fields, o->fields, sizeof(Slot) * c->inst_slots);
        r->a = d;
    }
    (void)t;
    return NAT_OK;
}
static int notify_common(JThread *t, Object *o, int all)
{
    if (!o->mon || o->mon->owner != t) { vm_throw(t, "java/lang/IllegalMonitorStateException", NULL); return NAT_EXC; }
    for (JThread *w = vm_threads; w; w = w->next)
        if (w->state == TS_WAITING && w->wait_obj == o) { w->state = TS_BLOCKED; if (!all) break; }
    return NAT_OK;
}
N(obj_notify) { (void)r; return notify_common(t, a[0].a, 0); }
N(obj_notifyAll) { (void)r; return notify_common(t, a[0].a, 1); }
N(obj_wait)
{
    (void)r;
    Object *o = a[0].a;
    int64_t ms = a[1].j;
    if (!o->mon || o->mon->owner != t) { vm_throw(t, "java/lang/IllegalMonitorStateException", NULL); return NAT_EXC; }
    t->wait_obj = o;
    t->wait_count = o->mon->count;
    o->mon->owner = NULL;
    o->mon->count = 0;
    t->state = TS_WAITING;
    t->wake_at = ms > 0 ? vm_time_ms() + ms : 0;
    return NAT_BLOCK;
}

/* ---------------- java.lang.Class ---------------- */
N(cls_getName)
{
    (void)t;
    Class *c = class_of_mirror(a[0].a);
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", c->name);
    for (char *p = buf; *p; p++) if (*p == '/') *p = '.';
    r->a = vm_intern(buf);
    return NAT_OK;
}
N(cls_forName)
{
    char buf[512];
    if (!a[0].a) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    vm_string_utf8(a[0].a, buf, sizeof(buf));
    for (char *p = buf; *p; p++) if (*p == '.') *p = '/';
    Class *c = vm_find_class(buf);
    if (!c) { vm_throw(t, "java/lang/ClassNotFoundException", buf); return NAT_EXC; }
    r->a = vm_class_object(c);
    return NAT_OK;
}
N(cls_newInstance)
{
    (void)r;
    Class *c = class_of_mirror(a[0].a);
    if (c->access & (ACC_INTERFACE | ACC_ABSTRACT) || c->is_array) { vm_throw(t, "java/lang/InstantiationException", c->name); return NAT_EXC; }
    Method *init = NULL;
    for (int i = 0; i < c->nmethods; i++)
        if (!strcmp(c->methods[i].name, "<init>") && !strcmp(c->methods[i].desc, "()V")) init = &c->methods[i];
    if (!init) { vm_throw(t, "java/lang/InstantiationException", c->name); return NAT_EXC; }
    Object *o = vm_new_object(c);
    Slot arg;
    arg.a = o;
    /* make room above the caller's arguments, then <init>, then <clinit> on top */
    t->frames[t->fp - 1].sp = a + 1;
    vm_push_frame(t, init, &arg);
    t->frames[t->fp - 1].ret_override = o;
    vm_init_class(t, c);
    return NAT_FRAME;
}
N(cls_isInstance) { (void)t; Object *o = a[1].a; r->i = o && vm_instanceof(o->cls, class_of_mirror(a[0].a)); return NAT_OK; }
N(cls_isAssignableFrom) { (void)t; r->i = vm_instanceof(class_of_mirror(a[1].a), class_of_mirror(a[0].a)); return NAT_OK; }
N(cls_isInterface) { (void)t; r->i = (class_of_mirror(a[0].a)->access & ACC_INTERFACE) != 0; return NAT_OK; }
N(cls_isArray) { (void)t; r->i = class_of_mirror(a[0].a)->is_array; return NAT_OK; }
N(cls_getResourceBytes)
{
    (void)t;
    char buf[512];
    vm_string_utf8(a[0].a, buf, sizeof(buf));
    int len = 0;
    uint8_t *d = vm_jar_resource(buf, &len);
    if (!d) { r->a = NULL; return NAT_OK; }
    Array *arr = vm_new_prim_array('B', len);
    memcpy(arr->u.b, d, len);
    free(d);
    r->a = arr;
    return NAT_OK;
}

/* ---------------- String / numbers ---------------- */
static void sv(Object *s, const uint16_t **p, int *n)
{
    Array *v = s->fields[vm_string_field_value].a;
    *p = v->u.c + s->fields[vm_string_field_offset].i;
    *n = s->fields[vm_string_field_count].i;
}
N(str_equals)
{
    (void)t;
    Object *a0 = a[0].a, *b = a[1].a;
    if (a0 == b) { r->i = 1; return NAT_OK; }
    if (!b || b->cls != a0->cls) { r->i = 0; return NAT_OK; }
    const uint16_t *p, *q; int n, m;
    sv(a0, &p, &n); sv(b, &q, &m);
    r->i = n == m && !memcmp(p, q, n * 2);
    return NAT_OK;
}
N(str_hash)
{
    (void)t;
    const uint16_t *p; int n;
    sv(a[0].a, &p, &n);
    uint32_t h = 0;
    for (int i = 0; i < n; i++) h = 31 * h + p[i];
    r->i = (int32_t)h;
    return NAT_OK;
}
N(str_indexOfC)
{
    (void)t;
    const uint16_t *p; int n;
    sv(a[0].a, &p, &n);
    int ch = a[1].i, from = a[2].i;
    if (from < 0) from = 0;
    r->i = -1;
    for (int i = from; i < n; i++) if (p[i] == ch) { r->i = i; break; }
    return NAT_OK;
}
N(str_lastIndexOfC)
{
    (void)t;
    const uint16_t *p; int n;
    sv(a[0].a, &p, &n);
    int ch = a[1].i, from = a[2].i;
    if (from >= n) from = n - 1;
    r->i = -1;
    for (int i = from; i >= 0; i--) if (p[i] == ch) { r->i = i; break; }
    return NAT_OK;
}
N(str_indexOfS)
{
    if (!a[1].a) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    const uint16_t *p, *q; int n, m;
    sv(a[0].a, &p, &n); sv(a[1].a, &q, &m);
    int from = a[2].i;
    if (from < 0) from = 0;
    r->i = -1;
    for (int i = from; i + m <= n; i++) if (!memcmp(p + i, q, m * 2)) { r->i = i; break; }
    return NAT_OK;
}
N(str_compareTo)
{
    if (!a[1].a) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    const uint16_t *p, *q; int n, m;
    sv(a[0].a, &p, &n); sv(a[1].a, &q, &m);
    int k = n < m ? n : m;
    for (int i = 0; i < k; i++) if (p[i] != q[i]) { r->i = p[i] - q[i]; return NAT_OK; }
    r->i = n - m;
    return NAT_OK;
}
N(str_intern) { (void)t; r->a = vm_intern_obj(a[0].a); return NAT_OK; }
N(f_toBits) { (void)t; memcpy(&r->i, &a[0].f, 4); return NAT_OK; }
N(f_fromBits) { (void)t; memcpy(&r->f, &a[0].i, 4); return NAT_OK; }
N(d_toBits) { (void)t; memcpy(&r->j, &a[0].d, 8); return NAT_OK; }
N(d_fromBits) { (void)t; memcpy(&r->d, &a[0].j, 8); return NAT_OK; }
static void fmt_double(double v, char *b, int n)
{
    if (v != v) { snprintf(b, n, "NaN"); return; }
    if (v == (long long)v && fabs(v) < 1e15) { snprintf(b, n, "%.1f", v); return; }
    snprintf(b, n, "%.10g", v);
}
N(f_toString) { (void)t; char b[64]; fmt_double(a[0].f, b, sizeof(b)); r->a = vm_new_string(b); return NAT_OK; }
N(d_toString) { (void)t; char b[64]; fmt_double(a[0].d, b, sizeof(b)); r->a = vm_new_string(b); return NAT_OK; }
static int parse_num(JThread *t, Object *s, double *out)
{
    char b[128], *end;
    if (!s) { vm_throw(t, "java/lang/NullPointerException", NULL); return 0; }
    vm_string_utf8(s, b, sizeof(b));
    *out = strtod(b, &end);
    if (end == b) { vm_throw(t, "java/lang/NumberFormatException", b); return 0; }
    return 1;
}
N(f_parse) { double v; if (!parse_num(t, a[0].a, &v)) return NAT_EXC; r->f = (float)v; return NAT_OK; }
N(d_parse) { double v; if (!parse_num(t, a[0].a, &v)) return NAT_EXC; r->d = v; return NAT_OK; }
#define MATH1(nm, fn) N(nm) { (void)t; r->d = fn(a[0].d); return NAT_OK; }
MATH1(m_sin, sin) MATH1(m_cos, cos) MATH1(m_tan, tan) MATH1(m_asin, asin) MATH1(m_acos, acos) MATH1(m_atan, atan)
MATH1(m_sqrt, sqrt) MATH1(m_exp, exp) MATH1(m_log, log) MATH1(m_ceil, ceil) MATH1(m_floor, floor)
N(m_atan2) { (void)t; r->d = atan2(a[0].d, a[2].d); return NAT_OK; }
N(m_pow) { (void)t; r->d = pow(a[0].d, a[2].d); return NAT_OK; }

/* ---------------- System / Runtime ---------------- */
N(sys_time) { (void)t; (void)a; r->j = vm_time_ms(); return NAT_OK; }
N(sys_arraycopy)
{
    (void)r;
    Array *s = a[0].a, *d = a[2].a;
    int sp = a[1].i, dp = a[3].i, n = a[4].i;
    if (!s || !d) { vm_throw(t, "java/lang/NullPointerException", NULL); return NAT_EXC; }
    if (!s->cls->is_array || !d->cls->is_array || (s->cls->etype != d->cls->etype && !((s->cls->etype == 'L' || s->cls->etype == '[') && (d->cls->etype == 'L' || d->cls->etype == '[')))) {
        vm_throw(t, "java/lang/ArrayStoreException", NULL);
        return NAT_EXC;
    }
    if (n < 0 || sp < 0 || dp < 0 || sp + n > s->length || dp + n > d->length) {
        vm_throw(t, "java/lang/ArrayIndexOutOfBoundsException", NULL);
        return NAT_EXC;
    }
    int es = s->cls->esize;
    memmove((char *)&d->u + (size_t)dp * es, (char *)&s->u + (size_t)sp * es, (size_t)n * es);
    return NAT_OK;
}
N(sys_identityHash) { return obj_hashCode(t, a, r); }
N(sys_gc) { (void)t; (void)a; (void)r; vm_gc(); return NAT_OK; }
N(sys_getProperty)
{
    (void)t;
    char k[128];
    vm_string_utf8(a[0].a, k, sizeof(k));
    const char *v = NULL;
    if (!strcmp(k, "microedition.platform")) v = "Nokia N73";
    else if (!strcmp(k, "microedition.configuration")) v = "CLDC-1.1";
    else if (!strcmp(k, "microedition.profiles")) v = "MIDP-2.0";
    else if (!strcmp(k, "microedition.encoding")) v = "ISO-8859-1";
    else if (!strcmp(k, "microedition.locale")) v = "en-US";
    else if (!strcmp(k, "microedition.media.version")) v = "1.1";
    else if (!strcmp(k, "supports.mixing")) v = "false";
    else if (!strcmp(k, "com.nokia.mid.dateformat")) v = "dd.mm.yyyy";
    r->a = str(v);
    return NAT_OK;
}
N(rt_free) { (void)t; (void)a; r->j = 8 * 1024 * 1024; return NAT_OK; }
N(rt_total) { (void)t; (void)a; r->j = 12 * 1024 * 1024; return NAT_OK; }
N(rt_exit) { (void)t; (void)a; (void)r; vm_exit_requested = 1; return NAT_BLOCK; }

/* ---------------- Thread ---------------- */
static JThread *jthread_of(Object *o)
{
    for (JThread *x = vm_threads; x; x = x->next) if (x->jthread == o) return x;
    return NULL;
}
N(th_start0)
{
    (void)r;
    Object *o = a[0].a;
    Method *run = vm_find_vmethod(o->cls, "run", "()V");
    if (!run) { vm_throw(t, "java/lang/AbstractMethodError", "run"); return NAT_EXC; }
    JThread *nt = vm_new_thread(o);
    Slot arg;
    arg.a = o;
    vm_push_frame(nt, run, &arg);
    return NAT_OK;
}
N(th_current)
{
    (void)a;
    if (!t->jthread) {
        Class *c = vm_find_class("java/lang/Thread");
        t->jthread = vm_new_object(c);
        int ns = vm_field_slot(c, "name"), ps = vm_field_slot(c, "priority");
        if (ns >= 0) t->jthread->fields[ns].a = vm_new_string("main");
        if (ps >= 0) t->jthread->fields[ps].i = 5;
    }
    r->a = t->jthread;
    return NAT_OK;
}
N(th_sleep)
{
    (void)r;
    int64_t ms = a[0].j;
    t->state = TS_SLEEPING;
    t->wake_at = vm_time_ms() + (ms > 0 ? ms : 0);
    return NAT_BLOCK;
}
N(th_yield) { (void)t; (void)a; (void)r; return NAT_BLOCK; }
N(th_isAlive) { (void)t; JThread *x = jthread_of(a[0].a); r->i = x && x->state != TS_DEAD; return NAT_OK; }
N(th_activeCount) { (void)t; (void)a; int n = 0; for (JThread *x = vm_threads; x; x = x->next) if (x->state != TS_DEAD) n++; r->i = n; return NAT_OK; }

N(thr_fill)
{
    Object *o = a[0].a;
    int s = vm_field_slot(o->cls, "vmTrace");
    if (s >= 0) {
        char buf[2048];
        o->fields[s].a = vm_new_string(vm_stack_trace(t, buf, sizeof(buf)));
    }
    r->a = o;
    return NAT_OK;
}

/* ---------------- PrintStream ---------------- */
N(ps_write0)
{
    (void)t; (void)r;
    static char *buf;
    if (!buf) buf = malloc(65536);
    vm_string_utf8(a[1].a, buf, 65536);
    vm_log("%s", buf);
    return NAT_OK;
}

/* ---------------- MIDlet ---------------- */
N(midlet_getProp)
{
    (void)t;
    char k[256];
    vm_string_utf8(a[0].a, k, sizeof(k));
    r->a = str(vm_manifest(k));
    return NAT_OK;
}
N(midlet_exit) { (void)t; (void)a; (void)r; vm_exit_requested = 1; return NAT_BLOCK; }

/* ---------------- RecordStore (files) ---------------- */
char g_rms_dir[512] = "rms";
static void rms_path(Object *name, char *out, int n)
{
    char nm[256], safe[256];
    vm_string_utf8(name, nm, sizeof(nm));
    int k = 0;
    for (int i = 0; nm[i] && k < 200; i++) {
        unsigned char c = nm[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') safe[k++] = c;
        else k += snprintf(safe + k, 4, "%%%02X", c);
    }
    safe[k] = 0;
    snprintf(out, n, "%s/%s.rms", g_rms_dir, safe);
}
N(rms_read)
{
    (void)t;
    char p[800];
    rms_path(a[0].a, p, sizeof(p));
    FILE *f = fopen(p, "rb");
    if (!f) { r->a = NULL; return NAT_OK; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    Array *arr = vm_new_prim_array('B', (int)n);
    if (n > 0 && fread(arr->u.b, 1, n, f) != (size_t)n) arr = NULL;
    fclose(f);
    r->a = arr;
    return NAT_OK;
}
N(rms_write)
{
    (void)t;
    char p[800];
    mkdir(g_rms_dir, 0777);
    rms_path(a[0].a, p, sizeof(p));
    Array *d = a[1].a;
    FILE *f = fopen(p, "wb");
    if (!f) { r->i = 0; return NAT_OK; }
    if (d && d->length) fwrite(d->u.b, 1, d->length, f);
    fclose(f);
    r->i = 1;
    return NAT_OK;
}
N(rms_delete)
{
    (void)t;
    char p[800];
    rms_path(a[0].a, p, sizeof(p));
    r->i = remove(p) == 0;
    return NAT_OK;
}
N(rms_list)
{
    (void)t; (void)a;
    char names[64][128];
    int n = 0;
    DIR *d = opendir(g_rms_dir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) && n < 64) {
            size_t l = strlen(e->d_name);
            if (l > 4 && !strcmp(e->d_name + l - 4, ".rms")) {
                /* undo %XX escaping */
                int k = 0;
                for (size_t i = 0; i < l - 4 && k < 127; i++) {
                    if (e->d_name[i] == '%' && i + 2 < l - 4) {
                        unsigned v;
                        sscanf(e->d_name + i + 1, "%2X", &v);
                        names[n][k++] = (char)v;
                        i += 2;
                    } else names[n][k++] = e->d_name[i];
                }
                names[n][k] = 0;
                n++;
            }
        }
        closedir(d);
    }
    Array *arr = vm_new_array(vm_array_class("[Ljava/lang/String;"), n);
    for (int i = 0; i < n; i++) arr->u.a[i] = vm_new_string(names[i]);
    r->a = arr;
    return NAT_OK;
}

/* ---------------- table ---------------- */
typedef struct { const char *cls, *name, *desc; NativeFn fn; } NatEntry;
extern const NatEntry g_midp_natives[];

static const NatEntry g_natives[] = {
    { "java/lang/Object", "getClass", "()Ljava/lang/Class;", obj_getClass },
    { "java/lang/Object", "hashCode", "()I", obj_hashCode },
    { "java/lang/Object", "clone", "()Ljava/lang/Object;", obj_clone },
    { "java/lang/Object", "notify", "()V", obj_notify },
    { "java/lang/Object", "notifyAll", "()V", obj_notifyAll },
    { "java/lang/Object", "wait", "(J)V", obj_wait },
    { "java/lang/Class", "getName", "()Ljava/lang/String;", cls_getName },
    { "java/lang/Class", "forName", "(Ljava/lang/String;)Ljava/lang/Class;", cls_forName },
    { "java/lang/Class", "newInstance", "()Ljava/lang/Object;", cls_newInstance },
    { "java/lang/Class", "isInstance", "(Ljava/lang/Object;)Z", cls_isInstance },
    { "java/lang/Class", "isAssignableFrom", "(Ljava/lang/Class;)Z", cls_isAssignableFrom },
    { "java/lang/Class", "isInterface", "()Z", cls_isInterface },
    { "java/lang/Class", "isArray", "()Z", cls_isArray },
    { "java/lang/Class", "getResourceBytes", "(Ljava/lang/String;)[B", cls_getResourceBytes },
    { "java/lang/String", "intern", "()Ljava/lang/String;", str_intern },
    { "java/lang/String", "equals", "(Ljava/lang/Object;)Z", str_equals },
    { "java/lang/String", "hashCode", "()I", str_hash },
    { "java/lang/String", "indexOf", "(II)I", str_indexOfC },
    { "java/lang/String", "lastIndexOf", "(II)I", str_lastIndexOfC },
    { "java/lang/String", "indexOf", "(Ljava/lang/String;I)I", str_indexOfS },
    { "java/lang/String", "compareTo", "(Ljava/lang/String;)I", str_compareTo },
    { "java/lang/Float", "floatToIntBits", "(F)I", f_toBits },
    { "java/lang/Float", "intBitsToFloat", "(I)F", f_fromBits },
    { "java/lang/Float", "toString", "(F)Ljava/lang/String;", f_toString },
    { "java/lang/Float", "parseFloat", "(Ljava/lang/String;)F", f_parse },
    { "java/lang/Double", "doubleToLongBits", "(D)J", d_toBits },
    { "java/lang/Double", "longBitsToDouble", "(J)D", d_fromBits },
    { "java/lang/Double", "toString", "(D)Ljava/lang/String;", d_toString },
    { "java/lang/Double", "parseDouble", "(Ljava/lang/String;)D", d_parse },
    { "java/lang/Math", "sin", "(D)D", m_sin }, { "java/lang/Math", "cos", "(D)D", m_cos },
    { "java/lang/Math", "tan", "(D)D", m_tan }, { "java/lang/Math", "asin", "(D)D", m_asin },
    { "java/lang/Math", "acos", "(D)D", m_acos }, { "java/lang/Math", "atan", "(D)D", m_atan },
    { "java/lang/Math", "atan2", "(DD)D", m_atan2 }, { "java/lang/Math", "sqrt", "(D)D", m_sqrt },
    { "java/lang/Math", "pow", "(DD)D", m_pow }, { "java/lang/Math", "exp", "(D)D", m_exp },
    { "java/lang/Math", "log", "(D)D", m_log }, { "java/lang/Math", "ceil", "(D)D", m_ceil },
    { "java/lang/Math", "floor", "(D)D", m_floor },
    { "java/lang/System", "currentTimeMillis", "()J", sys_time },
    { "java/lang/System", "arraycopy", "(Ljava/lang/Object;ILjava/lang/Object;II)V", sys_arraycopy },
    { "java/lang/System", "identityHashCode", "(Ljava/lang/Object;)I", sys_identityHash },
    { "java/lang/System", "gc", "()V", sys_gc },
    { "java/lang/System", "getProperty0", "(Ljava/lang/String;)Ljava/lang/String;", sys_getProperty },
    { "java/lang/Runtime", "freeMemory", "()J", rt_free },
    { "java/lang/Runtime", "totalMemory", "()J", rt_total },
    { "java/lang/Runtime", "exit", "(I)V", rt_exit },
    { "java/lang/Thread", "start0", "()V", th_start0 },
    { "java/lang/Thread", "currentThread", "()Ljava/lang/Thread;", th_current },
    { "java/lang/Thread", "sleep", "(J)V", th_sleep },
    { "java/lang/Thread", "yield", "()V", th_yield },
    { "java/lang/Thread", "isAlive", "()Z", th_isAlive },
    { "java/lang/Thread", "activeCount", "()I", th_activeCount },
    { "java/lang/Throwable", "fillInStackTrace", "()Ljava/lang/Throwable;", thr_fill },
    { "java/io/PrintStream", "write0", "(ILjava/lang/String;)V", ps_write0 },
    { "javax/microedition/midlet/MIDlet", "getProp0", "(Ljava/lang/String;)Ljava/lang/String;", midlet_getProp },
    { "javax/microedition/midlet/MIDlet", "exit0", "()V", midlet_exit },
    { "javax/microedition/rms/RecordStore", "read0", "(Ljava/lang/String;)[B", rms_read },
    { "javax/microedition/rms/RecordStore", "write0", "(Ljava/lang/String;[B)Z", rms_write },
    { "javax/microedition/rms/RecordStore", "delete0", "(Ljava/lang/String;)Z", rms_delete },
    { "javax/microedition/rms/RecordStore", "list0", "()[Ljava/lang/String;", rms_list },
    { 0, 0, 0, 0 }
};

NativeFn vm_lookup_native(const char *cls, const char *name, const char *desc)
{
    for (const NatEntry *e = g_natives; e->cls; e++)
        if (!strcmp(e->cls, cls) && !strcmp(e->name, name) && !strcmp(e->desc, desc)) return e->fn;
    for (const NatEntry *e = g_midp_natives; e->cls; e++)
        if (!strcmp(e->cls, cls) && !strcmp(e->name, name) && !strcmp(e->desc, desc)) return e->fn;
    return NULL;
}
