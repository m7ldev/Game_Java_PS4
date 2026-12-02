/*
 * M7L JAVA - a small Java ME (CLDC 1.1 / MIDP 2.0) virtual machine
 * written for the PlayStation 2 (and a desktop build for testing).
 * (c) M7L team - Mishal Al-Wahaibi
 */
#ifndef M7L_VM_H
#define M7L_VM_H
#include <stdint.h>
#include <stddef.h>

typedef union {
    int32_t i;
    float f;
    void *a;
    int64_t j;
    double d;
} Slot;

struct Class;
struct Object;
struct JThread;

typedef struct Monitor {
    struct JThread *owner;
    int count;
} Monitor;

typedef struct Object {
    struct Class *cls;
    uint32_t mark;
    uint32_t hash;          /* identity hash (kept by save states) */
    Monitor *mon;
    Slot fields[];
} Object;

typedef struct Array {
    struct Class *cls;
    uint32_t mark;
    uint32_t hash;
    Monitor *mon;
    int32_t length;
    int32_t pad;
    union { int8_t b[1]; int16_t s[1]; uint16_t c[1]; int32_t i[1]; int64_t j[1]; float f[1]; double d[1]; Object *a[1]; } u;
} Array;

/* native results */
enum { NAT_OK = 0, NAT_EXC = 1, NAT_BLOCK = 2, NAT_FRAME = 3 };
typedef int (*NativeFn)(struct JThread *t, Slot *args, Slot *ret);

typedef struct { uint16_t start, end, handler, type; } ExEntry;

typedef struct Method {
    char *name, *desc;
    int access;
    struct Class *owner;
    uint16_t max_stack, max_locals;
    uint8_t *code;
    int code_len;
    ExEntry *ex;
    int nex;
    int nargs;          /* argument slots including 'this' */
    char ret;           /* return type char: V I J F D L Z B C S [ */
    NativeFn native;
    int vindex;         /* vtable index, -1 for static / private / <init> */
    uint32_t calls;
    uint64_t icount;
    int intr;           /* 0 unknown, 1 none, >1 intrinsic id + 1 */
} Method;

typedef struct Field {
    char *name, *desc;
    int access;
    int slot;           /* index into instance fields or statics */
    int cv;             /* ConstantValue cp index (static finals) */
    struct Class *owner;
} Field;

/* constant pool */
enum { CP_UTF8 = 1, CP_INT = 3, CP_FLOAT = 4, CP_LONG = 5, CP_DOUBLE = 6, CP_CLASS = 7, CP_STRING = 8,
       CP_FIELD = 9, CP_METHOD = 10, CP_IMETHOD = 11, CP_NAT = 12 };

typedef struct {
    uint8_t tag, resolved;
    uint16_t a, b;
    union {
        int32_t i; float f; int64_t j; double d;
        char *utf8;
        struct Class *cls;
        Method *m;
        Field *fld;
        Object *str;
    } v;
} CPEntry;

enum { CS_LOADED, CS_LINKED, CS_INITING, CS_INITED, CS_ERROR };

typedef struct Class {
    char *name;
    struct Class *super;
    int access;
    int state;
    struct JThread *init_thread;
    int nifaces;
    struct Class **ifaces;
    int cp_count;
    CPEntry *cp;
    int nfields;
    Field *fields;
    int nmethods;
    Method *methods;
    int inst_slots;
    uint8_t *refmap;        /* per instance slot: 1 = reference */
    int nstatics;
    Slot *statics;
    uint8_t *static_refmap;
    Method **vtable;
    int vtable_len;
    /* arrays */
    int is_array;
    char etype;             /* element type char for arrays */
    struct Class *ecls;     /* element class (reference arrays) */
    int esize;
    Object *jclass;         /* java.lang.Class mirror */
    struct Class *next;
    uint8_t *data;          /* class file bytes (kept: utf8 points into copies) */
    int ssidx;              /* save states: index of the class in the file */
} Class;

/* threads */
typedef struct Frame {
    Method *m;
    Slot *locals;
    Slot *sp;
    uint8_t *pc;
    Object *ret_override;   /* Class.newInstance: push this instead of the void result */
    struct Class *clinit;   /* <clinit> frame: mark the class initialized on return */
    Object *sync;           /* monitor held by a synchronized method */
} Frame;

enum { TS_RUNNABLE, TS_SLEEPING, TS_WAITING, TS_BLOCKED, TS_EVENT, TS_DEAD };

#define MAX_FRAMES 256
#define STACK_SLOTS 16384

typedef struct JThread {
    int id;
    Object *jthread;
    int state;
    int64_t wake_at;
    Object *wait_obj;
    int wait_count;
    Frame frames[MAX_FRAMES];
    int fp;                 /* number of frames */
    Slot *stack;
    Object *exc;            /* pending exception */
    Slot *block_ret;        /* where a blocking native's result goes */
    int daemon;
    struct JThread *next;
} JThread;

/* access flags */
#define ACC_PUBLIC 0x0001
#define ACC_PRIVATE 0x0002
#define ACC_STATIC 0x0008
#define ACC_FINAL 0x0010
#define ACC_SYNCHRONIZED 0x0020
#define ACC_NATIVE 0x0100
#define ACC_INTERFACE 0x0200
#define ACC_ABSTRACT 0x0400

/* vm.c */
void vm_log(const char *fmt, ...);
int vm_init(const uint8_t *rt_jar, int rt_len, const char *game_jar);
Class *vm_find_class(const char *name);           /* load + link, NULL if missing */
Class *vm_array_class(const char *desc);
int vm_init_class(JThread *t, Class *c);          /* 1 = ready, 0 = frame pushed (retry) */
Method *vm_find_method(Class *c, const char *name, const char *desc);
Method *vm_find_vmethod(Class *c, const char *name, const char *desc);
Field *vm_find_field(Class *c, const char *name, const char *desc);
Object *vm_new_object(Class *c);
Array *vm_new_array(Class *ac, int len);
Array *vm_new_prim_array(char t, int len);
Object *vm_new_string(const char *utf8);
Object *vm_new_string_utf16(const uint16_t *s, int n);
Object *vm_intern(const char *utf8);
char *vm_string_utf8(Object *s, char *buf, int n);
int vm_instanceof(Class *s, Class *t);
Object *vm_class_object(Class *c);
void vm_throw(JThread *t, const char *cls, const char *msg);
void vm_gc(void);
void vm_maybe_gc(void);
void vm_add_root(Object **p);
uint8_t *vm_jar_resource(const char *name, int *len);
const char *vm_manifest(const char *key);
extern int vm_string_field_value, vm_string_field_offset, vm_string_field_count;
extern size_t vm_alloc_bytes, vm_heap_bytes;

/* save states (savestate.c) */
Class *vm_class_list(void);                       /* newest first */
void **vm_obj_table(size_t *cap);                 /* hash table of all objects (NULL = empty) */
int vm_is_object(void *p);
void *vm_alloc_obj(size_t sz);
Object **vm_interned_list(int *n);
void vm_set_interned(Object **list, int n);
size_t vm_obj_size(Object *o);
void vm_set_next_tid(int id);
int vm_get_next_tid(void);
Object *vm_intern_obj(Object *s);

/* field helpers (by name, cached) */
int vm_field_slot(Class *c, const char *name);

/* interp.c */
extern JThread *vm_threads, *vm_current;
JThread *vm_new_thread(Object *jthread);
void vm_push_frame(JThread *t, Method *m, Slot *args);   /* args copied into locals */
int vm_run(void);           /* scheduler: returns when all threads are dead or exit requested */
void vm_wake_event_threads(void);
int64_t vm_time_ms(void);
extern volatile int vm_exit_requested;
extern void (*vm_native_trace)(Method *m);

/* natives */
NativeFn vm_lookup_native(const char *cls, const char *name, const char *desc);
#endif
