/* ============================================================================
 * Stone Standalone Native Runtime (`runtime/stone_rt.c`)
 * Zero-Rust runtime bitcode source for Stone's self-hosted LLVM 23 compiler.
 * Feature flags: -DSTONE_THREADS=1 -DSTONE_NO_CYCLE_GC=1 -DSTONE_USE_PQC=1 -DSTONE_USE_COMPRESS=1
 * ============================================================================ */
#ifndef STONE_RT_SPLIT
#define STONE_RT_SPLIT 1
#endif
#ifndef STONE_RT_IMPL
#define STONE_RT_IMPL 1
#endif

#ifdef _WIN32
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#else
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#endif

#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <process.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib")
typedef intptr_t ssize_t;
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
typedef SOCKET stone_sock_t;
#define STONE_INVALID_SOCK INVALID_SOCKET
typedef struct _stat64 stone_stat_t;
#define stone_stat_path(p, st) _stat64((p), (st))
#define stone_fstat_file(f, st) _fstat64(_fileno(f), (st))
#define stone_mkdir_raw(p) _mkdir(p)
#define stone_getpid() ((int)_getpid())
#define stone_isatty(fd) _isatty(fd)
#define stone_getcwd(buf, sz) _getcwd((buf), (int)(sz))
#define stone_strcasecmp(a, b) _stricmp((a), (b))
#elif defined(__wasm__)
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
typedef int stone_sock_t;
#define STONE_INVALID_SOCK (-1)
typedef struct stat stone_stat_t;
#define stone_stat_path(p, st) stat((p), (st))
#define stone_fstat_file(f, st) fstat(fileno(f), (st))
#define stone_mkdir_raw(p) mkdir((p), 0755)
#define stone_getpid() (1)
#define stone_isatty(fd) (0)
#define stone_getcwd(buf, sz) ((void)(buf), (void)(sz), (char*)NULL)
static inline int stone_strcasecmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a++);
        int cb = tolower((unsigned char)*b++);
        if (ca != cb) return ca - cb;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}
#else
#include <strings.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/resource.h>
typedef int stone_sock_t;
#define STONE_INVALID_SOCK (-1)
typedef struct stat stone_stat_t;
#define stone_stat_path(p, st) stat((p), (st))
#define stone_fstat_file(f, st) fstat(fileno(f), (st))
#define stone_mkdir_raw(p) mkdir((p), 0755)
#define stone_getpid() ((int)getpid())
#define stone_isatty(fd) isatty(fd)
#define stone_getcwd(buf, sz) getcwd((buf), (sz))
#define stone_strcasecmp(a, b) strcasecmp((a), (b))
#endif

#ifdef STONE_THREADS
#ifdef _WIN32
#elif defined(__wasm__)
#else
#include <pthread.h>
#endif
#endif

#ifdef STONE_THREADS
#ifdef _MSC_VER
#define STONE_TLS __declspec(thread)
#else
#define STONE_TLS _Thread_local
#endif
#else
#define STONE_TLS
#endif

#ifdef STONE_RT_SPLIT
#define STONE_RT_FN
#define STONE_USER_FN
#ifdef STONE_RT_IMPL
#define STONE_RT_VAR
#define STONE_RT_TLS_VAR STONE_TLS
#else
#define STONE_RT_VAR extern
#define STONE_RT_TLS_VAR extern STONE_TLS
#endif
#else
#define STONE_RT_FN static
#define STONE_USER_FN static
#define STONE_RT_VAR static
#define STONE_RT_TLS_VAR static STONE_TLS
#endif

#ifdef _WIN32
#define STONE_API __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define STONE_API __attribute__((visibility("default")))
#else
#define STONE_API
#endif

#if defined(__GNUC__) || defined(__clang__)
#define STONE_NOINLINE __attribute__((noinline))
#else
#define STONE_NOINLINE
#endif

#if defined(__GNUC__) || defined(__clang__)
#define STONE_LIKELY(x)   __builtin_expect(!!(x), 1)
#define STONE_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define STONE_ATTR(x)     __attribute__(x)
#define STONE_COLD        __attribute__((noinline, cold))
#define STONE_NORETURN    __attribute__((noreturn))
#define STONE_PURE        __attribute__((pure))
#else
#define STONE_LIKELY(x)   (x)
#define STONE_UNLIKELY(x) (x)
#define STONE_ATTR(x)
#define STONE_COLD
#define STONE_NORETURN
#define STONE_PURE
#endif

STONE_RT_FN STONE_COLD STONE_NORETURN void stone_bounds_fail(const char *kind, int64_t idx, size_t len) {
    fprintf(stderr, "Stone bounds error: %s index %" PRId64 " out of bounds for len %zu\n", kind, idx, len);
    exit(1);
}

STONE_RT_FN STONE_COLD STONE_NORETURN void stone_invariant_fail(const char *msg) {
    fprintf(stderr, "Stone runtime error: %s\n", msg);
    exit(1);
}

static bool stone_net_initialized = false;
static void stone_net_init(void) {
#ifdef _WIN32
    if (!stone_net_initialized) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) {
            stone_net_initialized = true;
        }
    }
#else
    stone_net_initialized = true;
    (void)stone_net_initialized;
#endif
}

static inline void stone_close_socket(stone_sock_t fd) {
#ifdef _WIN32
    if (fd != STONE_INVALID_SOCK) closesocket(fd);
#elif defined(__wasm__)
    (void)fd;
#else
    if (fd >= 0) close(fd);
#endif
}

static int64_t stone_monotonic_ns(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER ctr;
    QueryPerformanceCounter(&ctr);
    if (freq.QuadPart <= 0) return 0LL;
    int64_t secs = (int64_t)(ctr.QuadPart / freq.QuadPart);
    int64_t rem  = (int64_t)(ctr.QuadPart % freq.QuadPart);
    return secs * 1000000000LL + (rem * 1000000000LL) / (int64_t)freq.QuadPart;
#elif defined(__wasm__)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
    }
    return 0LL;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
#endif
}

static bool stone_random_bytes(uint8_t *buf, size_t len) {
    if (len == 0) return true;
#ifdef _WIN32
    typedef BOOLEAN (WINAPI *stone_rtl_gen_random_fn)(PVOID, ULONG);
    static stone_rtl_gen_random_fn rtl_gen_random = NULL;
    if (!rtl_gen_random) {
        HMODULE advapi = LoadLibraryA("advapi32.dll");
        if (!advapi) return false;
        union { FARPROC fp; stone_rtl_gen_random_fn fn; } conv;
        conv.fp = GetProcAddress(advapi, "SystemFunction036");
        rtl_gen_random = conv.fn;
        if (!rtl_gen_random) return false;
    }
    size_t off = 0;
    while (off < len) {
        size_t rem = len - off;
        ULONG chunk = (rem > 0x7fffffffUL) ? 0x7fffffffUL : (ULONG)rem;
        if (!rtl_gen_random(buf + off, chunk)) return false;
        off += (size_t)chunk;
    }
    return true;
#elif defined(__APPLE__)
    arc4random_buf(buf, len);
    return true;
#elif defined(__wasm__)
    static uint64_t wasm_rng = 0x9e3779b97f4a7c15ULL;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        wasm_rng ^= ((uint64_t)ts.tv_sec << 32) ^ (uint64_t)ts.tv_nsec;
    }
    for (size_t i = 0; i < len; i++) {
        uint64_t z = (wasm_rng += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        buf[i] = (uint8_t)((z ^ (z >> 31)) & 0xffULL);
    }
    return true;
#else
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return false;
    size_t got = 0;
    while (got < len) {
        ssize_t r = read(fd, buf + got, len - got);
        if (r > 0) {
            got += (size_t)r;
        } else if (r < 0 && errno == EINTR) {
            continue;
        } else {
            close(fd);
            return false;
        }
    }
    close(fd);
    return true;
#endif
}

static size_t stone_mem_rss_bytes(void) {
#ifdef _WIN32
    return 0;
#elif defined(__wasm__)
    return 0;
#elif defined(__APPLE__)
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) == 0) return (size_t)ru.ru_maxrss;
    return 0;
#else
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) == 0) return (size_t)ru.ru_maxrss * 1024ULL;
    return 0;
#endif
}

STONE_RT_VAR int stone_argc = 0;
STONE_RT_VAR char **stone_argv = NULL;

typedef enum StoneTag {
    SV_UNIT = 0,
    SV_BOOL,
    SV_INT,
    SV_UINT,
    SV_FLOAT,
    SV_CHAR,
    SV_STR,
    SV_VEC,
    SV_F64VEC,
    SV_I64VEC,
    SV_PODVEC,
    SV_MAP,
    SV_SET,
    SV_BYTES,
    SV_STRUCT,
    SV_ENUM,
    SV_CLOSURE,
    SV_TUPLE,
    SV_RANGE
} StoneTag;

typedef struct StoneVal {
    uint8_t tag;
    union {
        bool b;
        int64_t i;
        uint64_t u;
        double f;
        void *ptr;
    } as;
} StoneVal;

/* Forward declarations for generated covenant operator dispatchers */
STONE_USER_FN StoneVal stone_dispatch_struct_binop(int op, StoneVal a, StoneVal b, bool *handled);
STONE_USER_FN StoneVal stone_dispatch_struct_neg(StoneVal a, bool *handled);
STONE_USER_FN bool stone_dispatch_struct_eq(StoneVal a, StoneVal b, bool *handled);
STONE_USER_FN StoneVal stone_dispatch_struct_index(StoneVal a, StoneVal idx, bool *handled);

typedef enum StoneGcKind {
    GC_STR = 1,
    GC_VEC,
    GC_F64VEC,
    GC_I64VEC,
    GC_PODVEC,
    GC_BYTES,
    GC_MAP,
    GC_STRUCT,
    GC_ENUM,
    GC_CLOSURE,
    GC_TUPLE,
    GC_RANGE
} StoneGcKind;

typedef struct StoneObjHdr {
    struct StoneObjHdr *gc_next;
    struct StoneObjHdr *gc_prev;
    uint32_t rc; /* reference count; UINT32_MAX = immortal */
    uint8_t gc_kind;
    uint8_t gc_marked;
    uint8_t gc_linked; /* 1 if linked into stone_gc_head, 0 otherwise */
    uint8_t _pad;
    size_t gc_bytes;
} StoneObjHdr;

typedef struct StoneStr {
    StoneObjHdr hdr;
    char *data;
    size_t len;
    size_t cap;
} StoneStr;

typedef struct StoneVec {
    StoneObjHdr hdr;
    StoneVal *data;
    size_t len;
    size_t cap;
} StoneVec;

typedef struct StoneF64Vec {
    StoneObjHdr hdr;
    double *data;
    size_t len;
    size_t cap;
} StoneF64Vec;

typedef struct StoneI64Vec {
    StoneObjHdr hdr;
    int64_t *data;
    size_t len;
    size_t cap;
} StoneI64Vec;

typedef StoneVal (*StonePodBoxFn)(const void *elem);
typedef void (*StonePodUnboxFn)(StoneVal v, void *out);

typedef struct StonePodVec {
    StoneObjHdr hdr;
    const char *type_name;
    size_t elem_size;
    StonePodBoxFn box_elem;
    StonePodUnboxFn unbox_elem;
    uint8_t *data;
    size_t len;
    size_t cap;
} StonePodVec;

typedef struct StoneBytes {
    StoneObjHdr hdr;
    uint8_t *data;
    size_t len;
    size_t cap;
    bool is_mmap;
} StoneBytes;

static inline void stone_bytes_free_buf(StoneBytes *b) {
#ifdef _WIN32
#elif defined(__wasm__)
#else
    if (b->is_mmap) {
        if (b->data && b->cap > 0) munmap(b->data, b->cap);
        return;
    }
#endif
    free(b->data);
}

typedef struct StoneMapItem {
    bool alive;
    uint64_t hash;
    StoneVal key;
    StoneVal val;
} StoneMapItem;

typedef struct StoneMap {
    StoneObjHdr hdr;
    StoneMapItem *items;
    size_t item_len;
    size_t item_cap;
    size_t *buckets; /* 0 = empty, (size_t)-1 = tombstone, else (item_idx + 1) */
    size_t bucket_cap;
    size_t len;
    size_t filled;
    uint64_t k0;
    uint64_t k1;
} StoneMap;

typedef struct StoneStruct {
    StoneObjHdr hdr;
    const char *type_name;
    size_t field_count;
    const char *const *field_names;
    StoneVal *fields;
    uint64_t flags; /* bit 0 = field_names stored inline in this allocation (not static) */
} StoneStruct;

typedef struct StoneEnum {
    StoneObjHdr hdr;
    const char *enum_name;
    const char *variant_name;
    size_t arg_count;
    const char **field_names;
    StoneVal *args;
} StoneEnum;

typedef StoneVal (*StoneClosureFn)(StoneVal *env, StoneVal *args, size_t argc);

typedef struct StoneClosure {
    StoneObjHdr hdr;
    StoneClosureFn fn;
    StoneVal *env;
    size_t env_len;
} StoneClosure;

typedef struct StoneTuple {
    StoneObjHdr hdr;
    size_t len;
    StoneVal *items;
} StoneTuple;

typedef struct StoneRange {
    StoneObjHdr hdr;
    int64_t start;
    int64_t end;
    bool inclusive;
} StoneRange;

typedef struct StoneUnwindNode {
    void (*fn)(void *ctx, bool is_err);
    void *ctx;
    bool err_only;
    struct StoneUnwindNode *prev;
} StoneUnwindNode;

typedef struct StoneOfficeRestore {
    void *dst;
    const void *src;
    size_t size;
} StoneOfficeRestore;

typedef struct StoneVolWbI64 { volatile int64_t *dst; int64_t *src; } StoneVolWbI64;
typedef struct StoneVolWbU64 { volatile uint64_t *dst; uint64_t *src; } StoneVolWbU64;
typedef struct StoneVolWbF64 { volatile double *dst; double *src; } StoneVolWbF64;
typedef struct StoneVolWbBool { volatile bool *dst; bool *src; } StoneVolWbBool;

STONE_RT_TLS_VAR StoneUnwindNode * volatile stone_unwind_top = NULL;

STONE_RT_FN void stone_unwind_restore_mem(void *raw, bool is_err) {
    (void)is_err;
    StoneOfficeRestore *r = (StoneOfficeRestore*)raw;
    memcpy(r->dst, r->src, r->size);
}

STONE_RT_FN void stone_unwind_vol_wb_i64(void *raw, bool is_err) {
    (void)is_err;
    StoneVolWbI64 *w = (StoneVolWbI64*)raw;
    *w->dst = *w->src;
}

STONE_RT_FN void stone_unwind_vol_wb_u64(void *raw, bool is_err) {
    (void)is_err;
    StoneVolWbU64 *w = (StoneVolWbU64*)raw;
    *w->dst = *w->src;
}

STONE_RT_FN void stone_unwind_vol_wb_f64(void *raw, bool is_err) {
    (void)is_err;
    StoneVolWbF64 *w = (StoneVolWbF64*)raw;
    *w->dst = *w->src;
}

STONE_RT_FN void stone_unwind_vol_wb_bool(void *raw, bool is_err) {
    (void)is_err;
    StoneVolWbBool *w = (StoneVolWbBool*)raw;
    *w->dst = *w->src;
}

STONE_RT_FN void stone_unwind_to(StoneUnwindNode *target, bool is_err) {
    while (stone_unwind_top != NULL && stone_unwind_top != target) {
        StoneUnwindNode *n = stone_unwind_top;
        stone_unwind_top = n->prev;
        if (!n->err_only || is_err) {
            n->fn(n->ctx, is_err);
        }
    }
}

typedef struct StoneTryFrame {
    jmp_buf buf;
    StoneVal error;
    size_t saved_scope_top;
    size_t saved_tmp_top;
    StoneUnwindNode *saved_unwind_top;
    struct StoneTryFrame *prev;
} StoneTryFrame;

STONE_RT_TLS_VAR StoneTryFrame * volatile stone_try_top = NULL;

/* === Ownership-Driven Zero-GC Deterministic Memory Manager (RC-1 + Scope/Temp Frames) === */
#ifdef STONE_THREADS
#define STONE_STACK_STATIC_CAP 4096
static STONE_TLS StoneVal *stone_scopes_static[STONE_STACK_STATIC_CAP];
STONE_RT_TLS_VAR StoneVal **stone_scopes = NULL;
STONE_RT_TLS_VAR size_t stone_scope_top = 0;
STONE_RT_TLS_VAR size_t stone_scope_cap = 0;

static STONE_TLS StoneObjHdr *stone_tmps_static[STONE_STACK_STATIC_CAP];
STONE_RT_TLS_VAR StoneObjHdr **stone_tmps = NULL;
STONE_RT_TLS_VAR size_t stone_tmp_top = 0;
STONE_RT_TLS_VAR size_t stone_tmp_cap = 0;

STONE_RT_TLS_VAR bool stone_in_worker_thread = false;
STONE_RT_TLS_VAR size_t stone_tls_det_drops = 0;
#else
#define STONE_STACK_STATIC_CAP 16384
#ifndef STONE_RT_SPLIT
static StoneVal *stone_scopes_static[STONE_STACK_STATIC_CAP];
static StoneVal **stone_scopes = stone_scopes_static;
static size_t stone_scope_top = 0;
static size_t stone_scope_cap = STONE_STACK_STATIC_CAP;

static StoneObjHdr *stone_tmps_static[STONE_STACK_STATIC_CAP];
static StoneObjHdr **stone_tmps = stone_tmps_static;
static size_t stone_tmp_top = 0;
static size_t stone_tmp_cap = STONE_STACK_STATIC_CAP;
#else
#ifdef STONE_RT_IMPL
static StoneVal *stone_scopes_static[STONE_STACK_STATIC_CAP];
StoneVal **stone_scopes = stone_scopes_static;
size_t stone_scope_top = 0;
size_t stone_scope_cap = STONE_STACK_STATIC_CAP;

static StoneObjHdr *stone_tmps_static[STONE_STACK_STATIC_CAP];
StoneObjHdr **stone_tmps = stone_tmps_static;
size_t stone_tmp_top = 0;
size_t stone_tmp_cap = STONE_STACK_STATIC_CAP;
#else
extern StoneVal **stone_scopes;
extern size_t stone_scope_top;
extern size_t stone_scope_cap;

extern StoneObjHdr **stone_tmps;
extern size_t stone_tmp_top;
extern size_t stone_tmp_cap;
#endif
#endif
#endif

static StoneVal **stone_global_roots = NULL;
static size_t stone_global_root_len = 0;
static size_t stone_global_root_cap = 0;

#ifdef STONE_NO_CYCLE_GC
STONE_RT_VAR bool stone_cycle_gc_enabled = false;
#else
STONE_RT_VAR bool stone_cycle_gc_enabled = true;
#endif

STONE_RT_VAR StoneObjHdr *stone_gc_head = NULL;
STONE_RT_VAR size_t stone_gc_live_bytes = 0;
STONE_RT_VAR size_t stone_gc_live_objs = 0;
STONE_RT_VAR size_t stone_peak_live_bytes = 0;
STONE_RT_VAR size_t stone_det_drops = 0;
static size_t stone_gc_sweeps = 0;
STONE_RT_VAR size_t stone_gc_threshold = 64ULL * 1024ULL * 1024ULL;
static bool stone_gc_in_progress = false;

static StoneObjHdr **stone_gc_worklist = NULL;
static size_t stone_gc_wl_len = 0;
static size_t stone_gc_wl_cap = 0;

static STONE_TLS StoneObjHdr **stone_drop_queue = NULL;
static STONE_TLS size_t stone_drop_q_len = 0;
static STONE_TLS size_t stone_drop_q_cap = 0;
static STONE_TLS int stone_drop_depth = 0;

STONE_RT_FN void stone_grow_scopes(void) {
#ifdef STONE_THREADS
    if (stone_scopes == NULL) {
        stone_scopes = stone_scopes_static;
        stone_scope_cap = STONE_STACK_STATIC_CAP;
        return;
    }
#endif
    size_t new_cap = stone_scope_cap ? stone_scope_cap * 2 : STONE_STACK_STATIC_CAP;
    StoneVal **next;
    if (stone_scopes == stone_scopes_static) {
        next = (StoneVal**)malloc(sizeof(StoneVal*) * new_cap);
        memcpy(next, stone_scopes_static, sizeof(StoneVal*) * stone_scope_cap);
    } else {
        next = (StoneVal**)realloc(stone_scopes, sizeof(StoneVal*) * new_cap);
    }
    stone_scopes = next;
    stone_scope_cap = new_cap;
}

static inline void stone_scope_push(StoneVal *slot) {
    if (STONE_UNLIKELY(stone_scope_top >= stone_scope_cap)) {
        stone_grow_scopes();
    }
    stone_scopes[stone_scope_top++] = slot;
}

#define STONE_SCOPE(v) stone_scope_push(&(v))

STONE_RT_FN void stone_grow_tmps(void) {
#ifdef STONE_THREADS
    if (stone_tmps == NULL) {
        stone_tmps = stone_tmps_static;
        stone_tmp_cap = STONE_STACK_STATIC_CAP;
        return;
    }
#endif
    size_t new_cap = stone_tmp_cap ? stone_tmp_cap * 2 : STONE_STACK_STATIC_CAP;
    StoneObjHdr **next;
    if (stone_tmps == stone_tmps_static) {
        next = (StoneObjHdr**)malloc(sizeof(StoneObjHdr*) * new_cap);
        memcpy(next, stone_tmps_static, sizeof(StoneObjHdr*) * stone_tmp_cap);
    } else {
        next = (StoneObjHdr**)realloc(stone_tmps, sizeof(StoneObjHdr*) * new_cap);
    }
    stone_tmps = next;
    stone_tmp_cap = new_cap;
}

static inline void stone_tmp_push_obj(StoneObjHdr *hdr) {
    if (!hdr || hdr->rc == UINT32_MAX) return;
    if (STONE_UNLIKELY(stone_tmp_top >= stone_tmp_cap)) {
        stone_grow_tmps();
    }
    stone_tmps[stone_tmp_top++] = hdr;
}

static inline void stone_tmp_push_val(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        stone_tmp_push_obj((StoneObjHdr*)v.as.ptr);
    }
}

STONE_RT_FN void stone_gc_add_global_root(StoneVal *slot) {
    if (stone_global_root_len >= stone_global_root_cap) {
        stone_global_root_cap = stone_global_root_cap ? stone_global_root_cap * 2 : 64;
        stone_global_roots = (StoneVal**)realloc(stone_global_roots, sizeof(StoneVal*) * stone_global_root_cap);
    }
    stone_global_roots[stone_global_root_len++] = slot;
}

static inline void stone_count_det_drop(void) {
#ifdef STONE_THREADS
    if (stone_in_worker_thread) {
        stone_tls_det_drops += 1;
        return;
    }
#endif
    stone_det_drops += 1;
}

static inline void stone_gc_register(StoneObjHdr *hdr, uint8_t kind, size_t bytes) {
    hdr->rc = 1;
    hdr->gc_kind = kind;
    hdr->gc_marked = 0;
    hdr->gc_linked = 0;
    hdr->_pad = 0;
    hdr->gc_bytes = bytes;
    hdr->gc_prev = NULL;
    hdr->gc_next = NULL;
#ifndef STONE_NO_CYCLE_GC
    if (stone_cycle_gc_enabled) {
#ifdef STONE_THREADS
        if (!stone_in_worker_thread) {
#endif
            hdr->gc_linked = 1;
            hdr->gc_next = stone_gc_head;
            if (stone_gc_head) stone_gc_head->gc_prev = hdr;
            stone_gc_head = hdr;
            stone_gc_live_bytes += bytes;
            stone_gc_live_objs += 1;
            if (stone_gc_live_bytes > stone_peak_live_bytes) {
                stone_peak_live_bytes = stone_gc_live_bytes;
            }
#ifdef STONE_THREADS
        }
#endif
    }
#endif
    stone_tmp_push_obj(hdr);
}

static inline void stone_gc_adjust_bytes(StoneObjHdr *hdr, size_t old_buf_bytes, size_t new_buf_bytes) {
#ifdef STONE_NO_CYCLE_GC
    (void)hdr; (void)old_buf_bytes; (void)new_buf_bytes;
    return;
#else
    if (!hdr->gc_linked) return;
    if (new_buf_bytes >= old_buf_bytes) {
        size_t delta = new_buf_bytes - old_buf_bytes;
        hdr->gc_bytes += delta;
        stone_gc_live_bytes += delta;
        if (stone_gc_live_bytes > stone_peak_live_bytes) {
            stone_peak_live_bytes = stone_gc_live_bytes;
        }
    } else {
        size_t delta = old_buf_bytes - new_buf_bytes;
        hdr->gc_bytes = (hdr->gc_bytes >= delta) ? (hdr->gc_bytes - delta) : 0;
        stone_gc_live_bytes = (stone_gc_live_bytes >= delta) ? (stone_gc_live_bytes - delta) : 0;
    }
#endif
}

static inline void stone_obj_unlink(StoneObjHdr *hdr) {
#ifdef STONE_NO_CYCLE_GC
    (void)hdr;
    return;
#else
    if (!hdr->gc_linked) return;
    hdr->gc_linked = 0;
    if (hdr->gc_prev) hdr->gc_prev->gc_next = hdr->gc_next;
    else stone_gc_head = hdr->gc_next;
    if (hdr->gc_next) hdr->gc_next->gc_prev = hdr->gc_prev;
    hdr->gc_prev = NULL;
    hdr->gc_next = NULL;
    stone_gc_live_bytes = (stone_gc_live_bytes >= hdr->gc_bytes) ? (stone_gc_live_bytes - hdr->gc_bytes) : 0;
    if (stone_gc_live_objs > 0) stone_gc_live_objs -= 1;
#endif
}

STONE_RT_FN void stone_release_obj_slow(StoneObjHdr *hdr);

static inline void stone_retain_obj(StoneObjHdr *hdr) {
    if (!hdr) return;
#ifdef STONE_THREADS
    if (STONE_UNLIKELY(stone_in_worker_thread)) {
#ifdef _WIN32
        if (hdr->rc != UINT32_MAX) {
            InterlockedIncrement((volatile LONG*)&hdr->rc);
        }
#elif defined(__GNUC__) || defined(__clang__)
        if (__atomic_load_n(&hdr->rc, __ATOMIC_RELAXED) != UINT32_MAX) {
            __atomic_fetch_add(&hdr->rc, 1U, __ATOMIC_RELAXED);
        }
#else
        if (hdr->rc != UINT32_MAX) {
            hdr->rc += 1U;
        }
#endif
        return;
    }
#endif
    if (hdr->rc != UINT32_MAX) {
        hdr->rc += 1U;
    }
}

static inline void stone_retain(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        stone_retain_obj((StoneObjHdr*)v.as.ptr);
    }
}

static inline StoneVal stone_retain_val(StoneVal v) {
    stone_retain(v);
    return v;
}

static inline void stone_release_obj(StoneObjHdr *hdr) {
    if (!hdr) return;
#ifdef STONE_THREADS
    if (STONE_UNLIKELY(stone_in_worker_thread)) {
#ifdef _WIN32
        if (hdr->rc == UINT32_MAX) return;
        if (InterlockedDecrement((volatile LONG*)&hdr->rc) == 0) {
            stone_release_obj_slow(hdr);
        }
#elif defined(__GNUC__) || defined(__clang__)
        if (__atomic_load_n(&hdr->rc, __ATOMIC_RELAXED) == UINT32_MAX) return;
        if (__atomic_fetch_sub(&hdr->rc, 1U, __ATOMIC_ACQ_REL) == 1U) {
            stone_release_obj_slow(hdr);
        }
#else
        if (hdr->rc == UINT32_MAX) return;
        if (--hdr->rc == 0U) {
            stone_release_obj_slow(hdr);
        }
#endif
        return;
    }
#endif
    if (hdr->rc == UINT32_MAX) return;
    if (--hdr->rc == 0U) {
        stone_release_obj_slow(hdr);
    }
}

static inline void stone_release(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        stone_release_obj((StoneObjHdr*)v.as.ptr);
    }
}

static inline void stone_assign(StoneVal *slot, StoneVal val) {
    stone_retain(val);
    StoneVal old = *slot;
    *slot = val;
    stone_release(old);
}

/* BE-2: non-inlined StoneVal assignment keeps stack slots memory-backed across setjmp/longjmp */
STONE_RT_FN STONE_NOINLINE void stone_assign_v(StoneVal *slot, StoneVal val) {
    stone_retain(val);
    StoneVal old = *slot;
    *slot = val;
    stone_release(old);
}

static inline void stone_tmp_flush(size_t mark) {
    while (stone_tmp_top > mark) {
        StoneObjHdr *obj = stone_tmps[--stone_tmp_top];
        stone_release_obj(obj);
    }
}

static inline void stone_scope_drop(size_t mark) {
    while (stone_scope_top > mark) {
        StoneVal *slot = stone_scopes[--stone_scope_top];
        StoneVal v = *slot;
        slot->tag = SV_UNIT;
        slot->as.i = 0;
        stone_release(v);
    }
}

static void stone_drop_enqueue(StoneObjHdr *hdr) {
    if (stone_drop_q_len >= stone_drop_q_cap) {
        stone_drop_q_cap = stone_drop_q_cap ? stone_drop_q_cap * 2 : 256;
        stone_drop_queue = (StoneObjHdr**)realloc(stone_drop_queue, sizeof(StoneObjHdr*) * stone_drop_q_cap);
    }
    stone_drop_queue[stone_drop_q_len++] = hdr;
}

static void stone_obj_destroy_one(StoneObjHdr *hdr) {
    stone_obj_unlink(hdr);
    stone_count_det_drop();
    switch (hdr->gc_kind) {
        case GC_STR: {
            StoneStr *s = (StoneStr*)hdr;
            free(s->data);
            free(s);
            break;
        }
        case GC_BYTES: {
            StoneBytes *b = (StoneBytes*)hdr;
            stone_bytes_free_buf(b);
            free(b);
            break;
        }
        case GC_RANGE: {
            free((StoneRange*)hdr);
            break;
        }
        case GC_F64VEC: {
            StoneF64Vec *v = (StoneF64Vec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_I64VEC: {
            StoneI64Vec *v = (StoneI64Vec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_PODVEC: {
            StonePodVec *v = (StonePodVec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_VEC: {
            StoneVec *v = (StoneVec*)hdr;
            for (size_t i = 0; i < v->len; i++) stone_release(v->data[i]);
            free(v->data);
            free(v);
            break;
        }
        case GC_MAP: {
            StoneMap *m = (StoneMap*)hdr;
            for (size_t i = 0; i < m->item_len; i++) {
                if (m->items[i].alive) {
                    stone_release(m->items[i].key);
                    stone_release(m->items[i].val);
                }
            }
            free(m->buckets);
            free(m->items);
            free(m);
            break;
        }
        case GC_STRUCT: {
            StoneStruct *st = (StoneStruct*)hdr;
            for (size_t i = 0; i < st->field_count; i++) stone_release(st->fields[i]);
            free(st);
            break;
        }
        case GC_ENUM: {
            StoneEnum *en = (StoneEnum*)hdr;
            for (size_t i = 0; i < en->arg_count; i++) stone_release(en->args[i]);
            free(en->field_names);
            free(en->args);
            free(en);
            break;
        }
        case GC_CLOSURE: {
            StoneClosure *cl = (StoneClosure*)hdr;
            for (size_t i = 0; i < cl->env_len; i++) stone_release(cl->env[i]);
            free(cl->env);
            free(cl);
            break;
        }
        case GC_TUPLE: {
            StoneTuple *tp = (StoneTuple*)hdr;
            for (size_t i = 0; i < tp->len; i++) stone_release(tp->items[i]);
            free(tp->items);
            free(tp);
            break;
        }
        default:
            free(hdr);
            break;
    }
}

STONE_RT_FN void stone_release_obj_slow(StoneObjHdr *hdr) {
    if (hdr->gc_kind == GC_STR) {
        StoneStr *s = (StoneStr*)hdr;
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        free(s->data);
        free(s);
        return;
    }
    if (hdr->gc_kind == GC_BYTES) {
        StoneBytes *b = (StoneBytes*)hdr;
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        stone_bytes_free_buf(b);
        free(b);
        return;
    }
    if (hdr->gc_kind == GC_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)hdr;
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        free(v->data);
        free(v);
        return;
    }
    if (hdr->gc_kind == GC_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)hdr;
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        free(v->data);
        free(v);
        return;
    }
    if (hdr->gc_kind == GC_PODVEC) {
        StonePodVec *v = (StonePodVec*)hdr;
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        free(v->data);
        free(v);
        return;
    }
    if (hdr->gc_kind == GC_RANGE) {
        stone_obj_unlink(hdr);
        stone_count_det_drop();
        free((StoneRange*)hdr);
        return;
    }
    if (stone_drop_depth >= 128) {
        stone_drop_enqueue(hdr);
        return;
    }
    stone_drop_depth += 1;
    stone_obj_destroy_one(hdr);
    stone_drop_depth -= 1;
    if (stone_drop_depth == 0) {
        while (stone_drop_q_len > 0) {
            StoneObjHdr *next = stone_drop_queue[--stone_drop_q_len];
            stone_drop_depth += 1;
            stone_obj_destroy_one(next);
            stone_drop_depth -= 1;
        }
    }
}

STONE_RT_FN void stone_make_immortal(StoneVal v);

static void stone_make_immortal_obj(StoneObjHdr *hdr) {
    if (!hdr || hdr->rc == UINT32_MAX) return;
    hdr->rc = UINT32_MAX;
    switch (hdr->gc_kind) {
        case GC_VEC: {
            StoneVec *v = (StoneVec*)hdr;
            for (size_t i = 0; i < v->len; i++) stone_make_immortal(v->data[i]);
            break;
        }
        case GC_MAP: {
            StoneMap *m = (StoneMap*)hdr;
            for (size_t i = 0; i < m->item_len; i++) {
                if (m->items[i].alive) {
                    stone_make_immortal(m->items[i].key);
                    stone_make_immortal(m->items[i].val);
                }
            }
            break;
        }
        case GC_STRUCT: {
            StoneStruct *st = (StoneStruct*)hdr;
            for (size_t i = 0; i < st->field_count; i++) stone_make_immortal(st->fields[i]);
            break;
        }
        case GC_ENUM: {
            StoneEnum *en = (StoneEnum*)hdr;
            for (size_t i = 0; i < en->arg_count; i++) stone_make_immortal(en->args[i]);
            break;
        }
        case GC_CLOSURE: {
            StoneClosure *cl = (StoneClosure*)hdr;
            for (size_t i = 0; i < cl->env_len; i++) stone_make_immortal(cl->env[i]);
            break;
        }
        case GC_TUPLE: {
            StoneTuple *tp = (StoneTuple*)hdr;
            for (size_t i = 0; i < tp->len; i++) stone_make_immortal(tp->items[i]);
            break;
        }
        default:
            break;
    }
}

STONE_RT_FN void stone_make_immortal(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        stone_make_immortal_obj((StoneObjHdr*)v.as.ptr);
    }
}

static void stone_gc_mark_obj(StoneObjHdr *hdr) {
    if (!hdr || hdr->gc_marked) return;
    hdr->gc_marked = 1;
    if (hdr->gc_kind == GC_STR || hdr->gc_kind == GC_BYTES || hdr->gc_kind == GC_RANGE ||
        hdr->gc_kind == GC_F64VEC || hdr->gc_kind == GC_I64VEC || hdr->gc_kind == GC_PODVEC) {
        return;
    }
    if (stone_gc_wl_len >= stone_gc_wl_cap) {
        stone_gc_wl_cap = stone_gc_wl_cap ? stone_gc_wl_cap * 2 : 1024;
        stone_gc_worklist = (StoneObjHdr**)realloc(stone_gc_worklist, sizeof(StoneObjHdr*) * stone_gc_wl_cap);
    }
    stone_gc_worklist[stone_gc_wl_len++] = hdr;
}

static void stone_gc_mark_val(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        stone_gc_mark_obj((StoneObjHdr*)v.as.ptr);
    }
}

static void stone_gc_drain_worklist(void) {
    while (stone_gc_wl_len > 0) {
        StoneObjHdr *hdr = stone_gc_worklist[--stone_gc_wl_len];
        switch (hdr->gc_kind) {
            case GC_VEC: {
                StoneVec *v = (StoneVec*)hdr;
                for (size_t i = 0; i < v->len; i++) stone_gc_mark_val(v->data[i]);
                break;
            }
            case GC_MAP: {
                StoneMap *m = (StoneMap*)hdr;
                for (size_t i = 0; i < m->item_len; i++) {
                    if (m->items[i].alive) {
                        stone_gc_mark_val(m->items[i].key);
                        stone_gc_mark_val(m->items[i].val);
                    }
                }
                break;
            }
            case GC_STRUCT: {
                StoneStruct *st = (StoneStruct*)hdr;
                for (size_t i = 0; i < st->field_count; i++) stone_gc_mark_val(st->fields[i]);
                break;
            }
            case GC_ENUM: {
                StoneEnum *en = (StoneEnum*)hdr;
                for (size_t i = 0; i < en->arg_count; i++) stone_gc_mark_val(en->args[i]);
                break;
            }
            case GC_CLOSURE: {
                StoneClosure *cl = (StoneClosure*)hdr;
                for (size_t i = 0; i < cl->env_len; i++) stone_gc_mark_val(cl->env[i]);
                break;
            }
            case GC_TUPLE: {
                StoneTuple *tp = (StoneTuple*)hdr;
                for (size_t i = 0; i < tp->len; i++) stone_gc_mark_val(tp->items[i]);
                break;
            }
            default:
                break;
        }
    }
}

static void stone_gc_free_obj_shallow(StoneObjHdr *hdr) {
    switch (hdr->gc_kind) {
        case GC_STR: {
            StoneStr *s = (StoneStr*)hdr;
            free(s->data);
            free(s);
            break;
        }
        case GC_VEC: {
            StoneVec *v = (StoneVec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_F64VEC: {
            StoneF64Vec *v = (StoneF64Vec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_I64VEC: {
            StoneI64Vec *v = (StoneI64Vec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_PODVEC: {
            StonePodVec *v = (StonePodVec*)hdr;
            free(v->data);
            free(v);
            break;
        }
        case GC_BYTES: {
            StoneBytes *b = (StoneBytes*)hdr;
            stone_bytes_free_buf(b);
            free(b);
            break;
        }
        case GC_MAP: {
            StoneMap *m = (StoneMap*)hdr;
            free(m->buckets);
            free(m->items);
            free(m);
            break;
        }
        case GC_STRUCT: {
            free((StoneStruct*)hdr);
            break;
        }
        case GC_ENUM: {
            StoneEnum *en = (StoneEnum*)hdr;
            free(en->field_names);
            free(en->args);
            free(en);
            break;
        }
        case GC_CLOSURE: {
            StoneClosure *cl = (StoneClosure*)hdr;
            free(cl->env);
            free(cl);
            break;
        }
        case GC_TUPLE: {
            StoneTuple *tp = (StoneTuple*)hdr;
            free(tp->items);
            free(tp);
            break;
        }
        case GC_RANGE: {
            free((StoneRange*)hdr);
            break;
        }
        default:
            free(hdr);
            break;
    }
}

static inline void stone_gc_dec_marked_child(StoneVal v) {
    if (v.tag >= SV_STR && v.as.ptr) {
        StoneObjHdr *c = (StoneObjHdr*)v.as.ptr;
        if (c->gc_marked && c->rc != UINT32_MAX && c->rc > 1) {
            c->rc -= 1;
        }
    }
}

/* Emergency cycle-breaker fallback GC (only triggered if live_bytes >= 64 MB) */
STONE_RT_FN void stone_gc_collect(void) {
    if (!stone_cycle_gc_enabled || stone_gc_in_progress) return;
    stone_gc_in_progress = true;

    for (size_t i = 0; i < stone_global_root_len; i++) {
        stone_gc_mark_val(*stone_global_roots[i]);
    }
    for (size_t i = 0; i < stone_scope_top; i++) {
        stone_gc_mark_val(*stone_scopes[i]);
    }
    for (size_t i = 0; i < stone_tmp_top; i++) {
        stone_gc_mark_obj(stone_tmps[i]);
    }
    for (StoneTryFrame *f = stone_try_top; f != NULL; f = f->prev) {
        stone_gc_mark_val(f->error);
    }
    stone_gc_drain_worklist();

    /* Adjust RC on any marked object referenced by an unmarked cyclic object */
    for (StoneObjHdr *obj = stone_gc_head; obj != NULL; obj = obj->gc_next) {
        if (obj->gc_marked || obj->rc == UINT32_MAX) continue;
        switch (obj->gc_kind) {
            case GC_VEC: {
                StoneVec *v = (StoneVec*)obj;
                for (size_t i = 0; i < v->len; i++) stone_gc_dec_marked_child(v->data[i]);
                break;
            }
            case GC_MAP: {
                StoneMap *m = (StoneMap*)obj;
                for (size_t i = 0; i < m->item_len; i++) {
                    if (m->items[i].alive) {
                        stone_gc_dec_marked_child(m->items[i].key);
                        stone_gc_dec_marked_child(m->items[i].val);
                    }
                }
                break;
            }
            case GC_STRUCT: {
                StoneStruct *st = (StoneStruct*)obj;
                for (size_t i = 0; i < st->field_count; i++) stone_gc_dec_marked_child(st->fields[i]);
                break;
            }
            case GC_ENUM: {
                StoneEnum *en = (StoneEnum*)obj;
                for (size_t i = 0; i < en->arg_count; i++) stone_gc_dec_marked_child(en->args[i]);
                break;
            }
            case GC_CLOSURE: {
                StoneClosure *cl = (StoneClosure*)obj;
                for (size_t i = 0; i < cl->env_len; i++) stone_gc_dec_marked_child(cl->env[i]);
                break;
            }
            case GC_TUPLE: {
                StoneTuple *tp = (StoneTuple*)obj;
                for (size_t i = 0; i < tp->len; i++) stone_gc_dec_marked_child(tp->items[i]);
                break;
            }
            default:
                break;
        }
    }

    size_t surviving_bytes = 0;
    size_t surviving_objs = 0;
    StoneObjHdr *cur = stone_gc_head;
    while (cur != NULL) {
        StoneObjHdr *next = cur->gc_next;
        if (cur->gc_marked || cur->rc == UINT32_MAX) {
            cur->gc_marked = 0;
            surviving_bytes += cur->gc_bytes;
            surviving_objs += 1;
        } else {
            stone_obj_unlink(cur);
            stone_gc_free_obj_shallow(cur);
        }
        cur = next;
    }
    stone_gc_live_bytes = surviving_bytes;
    stone_gc_live_objs = surviving_objs;

    size_t min_thresh = 64ULL * 1024ULL * 1024ULL;
    size_t next_thresh = surviving_bytes * 2ULL;
    stone_gc_threshold = next_thresh > min_thresh ? next_thresh : min_thresh;
    stone_gc_sweeps += 1;
    stone_gc_in_progress = false;
}

static inline void stone_gc_maybe_collect(void) {
#ifndef STONE_NO_CYCLE_GC
    if (!stone_cycle_gc_enabled) return;
#ifdef STONE_THREADS
    if (stone_in_worker_thread) return;
#endif
    if (STONE_UNLIKELY(stone_gc_live_bytes >= stone_gc_threshold)) {
        stone_gc_collect();
    }
#endif
}

#ifdef STONE_USE_PQC
STONE_RT_FN void stone_pqc_shutdown(void);
#endif

STONE_RT_FN void stone_gc_shutdown(void) {
#ifdef STONE_USE_PQC
    stone_pqc_shutdown();
#endif
    const char *stats_env = getenv("STONE_MEM_STATS");
    if (stats_env && stats_env[0] == '1') {
        fprintf(stderr, "stone_mem: det_drops=%zu gc_sweeps=%zu peak_live_bytes=%zu\n",
                stone_det_drops, stone_gc_sweeps, stone_peak_live_bytes);
    }
    StoneObjHdr *cur = stone_gc_head;
    stone_gc_head = NULL;
    while (cur != NULL) {
        StoneObjHdr *next = cur->gc_next;
        cur->gc_linked = 0;
        stone_gc_free_obj_shallow(cur);
        cur = next;
    }
    stone_gc_live_bytes = 0;
    stone_gc_live_objs = 0;
    (void)stone_gc_live_bytes;
    (void)stone_gc_live_objs;
    (void)stone_gc_threshold;
    free(stone_gc_worklist);
    stone_gc_worklist = NULL;
    stone_gc_wl_len = 0;
    stone_gc_wl_cap = 0;
    free(stone_drop_queue);
    stone_drop_queue = NULL;
    stone_drop_q_len = 0;
    stone_drop_q_cap = 0;
    free(stone_global_roots);
    stone_global_roots = NULL;
    stone_global_root_len = 0;
    stone_global_root_cap = 0;
    if (stone_scopes != NULL && stone_scopes != stone_scopes_static) {
        free(stone_scopes);
    }
#ifdef STONE_THREADS
    stone_scopes = NULL;
    stone_scope_cap = 0;
#else
    stone_scopes = stone_scopes_static;
    stone_scope_cap = STONE_STACK_STATIC_CAP;
#endif
    stone_scope_top = 0;
    if (stone_tmps != NULL && stone_tmps != stone_tmps_static) {
        free(stone_tmps);
    }
#ifdef STONE_THREADS
    stone_tmps = NULL;
    stone_tmp_cap = 0;
#else
    stone_tmps = stone_tmps_static;
    stone_tmp_cap = STONE_STACK_STATIC_CAP;
#endif
    stone_tmp_top = 0;
}

static inline StoneVal stone_unit(void) { StoneVal v; v.tag = SV_UNIT; v.as.i = 0; return v; }
static inline StoneVal stone_bool(bool b) { StoneVal v; v.tag = SV_BOOL; v.as.b = b; return v; }
static inline StoneVal stone_int(int64_t i) { StoneVal v; v.tag = SV_INT; v.as.i = i; return v; }
static inline StoneVal stone_uint(uint64_t u) { StoneVal v; v.tag = SV_UINT; v.as.u = u; return v; }
static inline StoneVal stone_float(double f) { StoneVal v; v.tag = SV_FLOAT; v.as.f = f; return v; }
static inline StoneVal stone_char(int64_t cp) { StoneVal v; v.tag = SV_CHAR; v.as.i = cp; return v; }

/* BE-8: Saturating IEEE-754 float -> int64/uint64 conversions (zero C11 UB on NaN/Inf/overflow) */
static inline int64_t stone_f64_to_i64(double x) {
    if (isnan(x)) return 0LL;
    if (x <= -9223372036854775808.0) return INT64_MIN;
    if (x >= 9223372036854775808.0) return INT64_MAX;
    return (int64_t)x;
}

static inline uint64_t stone_f64_to_u64(double x) {
    if (isnan(x) || x <= 0.0) return 0ULL;
    if (x >= 18446744073709551616.0) return UINT64_MAX;
    return (uint64_t)x;
}

static inline int64_t stone_as_i64(StoneVal v) {
    if (v.tag == SV_INT || v.tag == SV_CHAR) return v.as.i;
    if (v.tag == SV_UINT) return (int64_t)v.as.u;
    if (v.tag == SV_FLOAT) return stone_f64_to_i64(v.as.f);
    if (v.tag == SV_BOOL) return v.as.b ? 1LL : 0LL;
    return 0LL;
}

static inline uint64_t stone_as_u64(StoneVal v) {
    if (v.tag == SV_UINT) return v.as.u;
    if (v.tag == SV_INT || v.tag == SV_CHAR) return (uint64_t)v.as.i;
    if (v.tag == SV_FLOAT) return stone_f64_to_u64(v.as.f);
    if (v.tag == SV_BOOL) return v.as.b ? 1ULL : 0ULL;
    return 0ULL;
}

static inline double stone_as_f64(StoneVal v) {
    if (v.tag == SV_FLOAT) return v.as.f;
    if (v.tag == SV_INT || v.tag == SV_CHAR) return (double)v.as.i;
    if (v.tag == SV_UINT) return (double)v.as.u;
    if (v.tag == SV_BOOL) return v.as.b ? 1.0 : 0.0;
    return 0.0;
}

static inline bool stone_as_bool(StoneVal v) {
    if (v.tag == SV_BOOL) return v.as.b;
    if (v.tag == SV_INT || v.tag == SV_CHAR) return v.as.i != 0;
    if (v.tag == SV_UINT) return v.as.u != 0ULL;
    if (v.tag == SV_FLOAT) return v.as.f != 0.0;
    if (v.tag == SV_UNIT) return false;
    return true;
}

static inline int64_t stone_abs_i64(int64_t a) {
    return (a < 0) ? (int64_t)(0ULL - (uint64_t)a) : a;
}
static inline int64_t stone_min_i64(int64_t a, int64_t b) { return a < b ? a : b; }
static inline int64_t stone_max_i64(int64_t a, int64_t b) { return a > b ? a : b; }
static inline uint64_t stone_min_u64(uint64_t a, uint64_t b) { return a < b ? a : b; }
static inline uint64_t stone_max_u64(uint64_t a, uint64_t b) { return a > b ? a : b; }
static inline int64_t stone_signum_i64(int64_t a) { return a > 0 ? 1LL : (a < 0 ? -1LL : 0LL); }
static inline double stone_signum_f64(double a) { return isnan(a) ? a : (a < 0.0 ? -1.0 : 1.0); }
static inline double stone_fract(double a) { return a - trunc(a); }
static inline int64_t stone_f64_to_u8(double v) {
    if (isnan(v) || v <= 0.0) return 0LL;
    if (v >= 255.0) return 255LL;
    return (int64_t)(uint8_t)v;
}
static inline int64_t stone_ipow(int64_t base, int64_t exp) {
    if (exp < 0) return 0LL;
    uint64_t res = 1ULL, b = (uint64_t)base, e = (uint64_t)exp;
    while (e > 0) {
        if (e & 1ULL) res *= b;
        b *= b;
        e >>= 1;
    }
    return (int64_t)res;
}
static inline uint64_t stone_upow(uint64_t base, uint64_t exp) {
    uint64_t res = 1ULL, b = base, e = exp;
    while (e > 0ULL) {
        if (e & 1ULL) res *= b;
        b *= b;
        e >>= 1;
    }
    return res;
}

STONE_RT_FN StoneVal stone_some(StoneVal inner);
STONE_RT_FN StoneVal stone_none(void);
STONE_RT_FN StoneVal stone_ok(StoneVal inner);
STONE_RT_FN StoneVal stone_err(StoneVal inner);
STONE_RT_FN StoneVal stone_clone(StoneVal v);

static inline StoneVal stone_checked_add(int64_t a, int64_t b) {
    int64_t r;
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_add_overflow(a, b, &r)) return stone_none();
#else
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return stone_none();
    r = a + b;
#endif
    return stone_some(stone_int(r));
}
static inline StoneVal stone_checked_sub(int64_t a, int64_t b) {
    int64_t r;
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_sub_overflow(a, b, &r)) return stone_none();
#else
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) return stone_none();
    r = a - b;
#endif
    return stone_some(stone_int(r));
}
static inline StoneVal stone_checked_mul(int64_t a, int64_t b) {
    int64_t r;
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_mul_overflow(a, b, &r)) return stone_none();
#else
    if (a == 0 || b == 0) {
        r = 0;
    } else if (a > 0) {
        if (b > 0) {
            if (a > INT64_MAX / b) return stone_none();
        } else {
            if (b < INT64_MIN / a) return stone_none();
        }
        r = a * b;
    } else {
        if (b > 0) {
            if (a < INT64_MIN / b) return stone_none();
        } else {
            if (b < INT64_MAX / a) return stone_none();
        }
        r = a * b;
    }
#endif
    return stone_some(stone_int(r));
}
static inline StoneVal stone_checked_div(int64_t a, int64_t b) {
    if (b == 0 || (a == INT64_MIN && b == -1)) return stone_none();
    return stone_some(stone_int(a / b));
}

static inline int64_t stone_div_checked(int64_t a, int64_t b) {
    if (b == 0) {
        fprintf(stderr, "Stone runtime error: division by zero\n");
        exit(1);
    }
    if (a == INT64_MIN && b == -1) {
        fprintf(stderr, "Stone runtime error: integer division overflow\n");
        exit(1);
    }
    return a / b;
}

static inline int64_t stone_rem_checked(int64_t a, int64_t b) {
    if (b == 0) {
        fprintf(stderr, "Stone runtime error: remainder by zero\n");
        exit(1);
    }
    if (a == INT64_MIN && b == -1) {
        fprintf(stderr, "Stone runtime error: integer remainder overflow\n");
        exit(1);
    }
    return a % b;
}

static inline uint64_t stone_udiv_checked(uint64_t a, uint64_t b) {
    if (b == 0ULL) {
        fprintf(stderr, "Stone runtime error: division by zero\n");
        exit(1);
    }
    return a / b;
}

static inline uint64_t stone_urem_checked(uint64_t a, uint64_t b) {
    if (b == 0ULL) {
        fprintf(stderr, "Stone runtime error: remainder by zero\n");
        exit(1);
    }
    return a % b;
}

/* === String Runtime === */
static StoneStr *stone_str_alloc(size_t cap) {
    if (cap < 1) cap = 1;
    StoneStr *st = (StoneStr*)malloc(sizeof(StoneStr));
    st->len = 0;
    st->cap = cap;
    st->data = (char*)malloc(cap);
    st->data[0] = '\0';
    stone_gc_register(&st->hdr, GC_STR, sizeof(StoneStr) + cap);
    return st;
}

static StoneStr *stone_str_raw(const char *s, size_t len) {
    StoneStr *st = stone_str_alloc(len + 1);
    st->len = len;
    if (len > 0 && s) memcpy(st->data, s, len);
    st->data[len] = '\0';
    return st;
}

STONE_RT_FN StoneVal stone_str(const char *s, size_t len) {
    StoneVal v;
    v.tag = SV_STR;
    v.as.ptr = stone_str_raw(s, len);
    return v;
}

static inline StoneVal stone_lit_str_val(StoneStr *s) {
    StoneVal v;
    v.tag = SV_STR;
    v.as.ptr = s;
    return v;
}

static inline StoneVal stone_unshare_immortal_str(StoneVal v) {
    if (STONE_UNLIKELY(v.tag == SV_STR && ((StoneStr*)v.as.ptr)->cap == 0)) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        return stone_str(s->data, s->len);
    }
    return v;
}

static inline void stone_ensure_mut_str_slot(StoneVal *slot) {
    if (STONE_UNLIKELY(slot->tag == SV_STR && ((StoneStr*)slot->as.ptr)->cap == 0)) {
        StoneStr *s = (StoneStr*)slot->as.ptr;
        *slot = stone_retain_val(stone_str(s->data, s->len));
    }
}

STONE_RT_FN StoneVal stone_str_with_cap(size_t cap) {
    StoneVal v;
    v.tag = SV_STR;
    v.as.ptr = stone_str_alloc(cap);
    return v;
}

STONE_RT_FN StoneVal stone_str_cstr(const char *s) {
    return stone_str(s ? s : "", s ? strlen(s) : 0);
}

static inline void stone_str_append_raw(StoneStr *st, const char *data, size_t n);
static inline void stone_str_append_i64(StoneStr *st, int64_t val) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRId64, val);
    if (n > 0) stone_str_append_raw(st, buf, (size_t)n);
}
static inline void stone_str_append_u64(StoneStr *st, uint64_t val) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRIu64, val);
    if (n > 0) stone_str_append_raw(st, buf, (size_t)n);
}
STONE_RT_FN StoneVal stone_u64_to_str(uint64_t val) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRIu64, val);
    return stone_str(buf, n > 0 ? (size_t)n : 0ULL);
}
static inline void stone_str_append_bool(StoneStr *st, bool b) {
    if (b) stone_str_append_raw(st, "true", 4);
    else stone_str_append_raw(st, "false", 5);
}
STONE_RT_FN StoneStr *stone_val_to_str(StoneVal v);
static inline void stone_str_append_val(StoneStr *st, StoneVal v) {
    if (v.tag == SV_STR) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        stone_str_append_raw(st, s->data, s->len);
        return;
    }
    if (v.tag == SV_INT) {
        stone_str_append_i64(st, v.as.i);
        return;
    }
    if (v.tag == SV_UINT) {
        stone_str_append_u64(st, v.as.u);
        return;
    }
    if (v.tag == SV_BOOL) {
        stone_str_append_bool(st, v.as.b);
        return;
    }
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    stone_str_append_raw(st, s->data, s->len);
    stone_tmp_flush(_tp);
}
static inline bool stone_str_eq_cstr(StoneVal v, const char *s, size_t len) {
    if (v.tag == SV_STR) {
        StoneStr *sv = (StoneStr*)v.as.ptr;
        return sv->len == len && (len == 0 || memcmp(sv->data, s, len) == 0);
    }
    return false;
}

static size_t stone_utf8_encode(uint32_t cp, char out[4]) {
    if (cp <= 0x7F) {
        out[0] = (char)cp;
        return 1;
    } else if (cp <= 0x7FF) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp <= 0xFFFF) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    } else if (cp <= 0x10FFFF) {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        return 4;
    }
    out[0] = '?';
    return 1;
}

STONE_RT_FN uint32_t stone_utf8_decode_next(const char *s, size_t len, size_t *pos) {
    if (*pos >= len) return 0;
    unsigned char b0 = (unsigned char)s[*pos];
    if (b0 < 0x80) {
        (*pos) += 1;
        return b0;
    } else if ((b0 & 0xE0) == 0xC0 && *pos + 1 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x1F) << 6) | ((uint32_t)((unsigned char)s[*pos + 1] & 0x3F));
        (*pos) += 2;
        return cp;
    } else if ((b0 & 0xF0) == 0xE0 && *pos + 2 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x0F) << 12)
                    | ((uint32_t)((unsigned char)s[*pos + 1] & 0x3F) << 6)
                    | ((uint32_t)((unsigned char)s[*pos + 2] & 0x3F));
        (*pos) += 3;
        return cp;
    } else if ((b0 & 0xF8) == 0xF0 && *pos + 3 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x07) << 18)
                    | ((uint32_t)((unsigned char)s[*pos + 1] & 0x3F) << 12)
                    | ((uint32_t)((unsigned char)s[*pos + 2] & 0x3F) << 6)
                    | ((uint32_t)((unsigned char)s[*pos + 3] & 0x3F));
        (*pos) += 4;
        return cp;
    }
    (*pos) += 1;
    return b0;
}

STONE_RT_FN StoneStr *stone_val_to_str(StoneVal v);
static StoneVal stone_val_to_debug_str(StoneVal v);

STONE_RT_FN StoneVal stone_str_concat(StoneVal a, StoneVal b) {
    if (a.tag == SV_STR && b.tag == SV_STR) {
        StoneStr *sa = (StoneStr*)a.as.ptr;
        StoneStr *sb = (StoneStr*)b.as.ptr;
        size_t n = sa->len + sb->len;
        StoneStr *r = stone_str_alloc(n + 1);
        r->len = n;
        if (sa->len > 0) memcpy(r->data, sa->data, sa->len);
        if (sb->len > 0) memcpy(r->data + sa->len, sb->data, sb->len);
        r->data[n] = '\0';
        StoneVal out;
        out.tag = SV_STR;
        out.as.ptr = r;
        return out;
    }
    size_t _tp = stone_tmp_top;
    StoneStr *sa = (a.tag == SV_STR) ? (StoneStr*)a.as.ptr : stone_val_to_str(a);
    StoneStr *sb = (b.tag == SV_STR) ? (StoneStr*)b.as.ptr : stone_val_to_str(b);
    size_t n = sa->len + sb->len;
    StoneStr *r = stone_str_alloc(n + 1);
    r->len = n;
    if (sa->len > 0) memcpy(r->data, sa->data, sa->len);
    if (sb->len > 0) memcpy(r->data + sa->len, sb->data, sb->len);
    r->data[n] = '\0';
    stone_retain_obj(&r->hdr);
    stone_tmp_flush(_tp);
    stone_tmp_push_obj(&r->hdr);
    StoneVal out;
    out.tag = SV_STR;
    out.as.ptr = r;
    return out;
}

static StoneVal stone_escape_json_str(StoneStr *s) {
    StoneStr *r = stone_str_alloc(s->len + 16);
    for (size_t i = 0; i < s->len; i++) {
        char c = s->data[i];
        const char *esc = NULL;
        char ubuf[8];
        if (c == '"') esc = "\\\"";
        else if (c == '\\') esc = "\\\\";
        else if (c == '\n') esc = "\\n";
        else if (c == '\r') esc = "\\r";
        else if (c == '\t') esc = "\\t";
        else if ((unsigned char)c < 0x20) {
            snprintf(ubuf, sizeof(ubuf), "\\u%04x", (unsigned char)c);
            esc = ubuf;
        }
        size_t add = esc ? strlen(esc) : 1;
        if (r->len + add + 1 > r->cap) {
            size_t old_cap = r->cap;
            r->cap = (r->len + add + 1) * 2;
            r->data = (char*)realloc(r->data, r->cap);
            stone_gc_adjust_bytes(&r->hdr, old_cap, r->cap);
        }
        if (esc) { memcpy(r->data + r->len, esc, add); r->len += add; }
        else { r->data[r->len++] = c; }
    }
    r->data[r->len] = '\0';
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

static StoneVal stone_val_to_debug_str(StoneVal v) {
    if (v.tag == SV_STR) {
        StoneStr *r = stone_str_alloc(((StoneStr*)v.as.ptr)->len + 16);
        size_t _tp = stone_tmp_top;
        StoneVal esc = stone_escape_json_str((StoneStr*)v.as.ptr);
        StoneStr *es = (StoneStr*)esc.as.ptr;
        stone_str_append_raw(r, "\"", 1);
        stone_str_append_raw(r, es->data, es->len);
        stone_str_append_raw(r, "\"", 1);
        stone_tmp_flush(_tp);
        StoneVal out; out.tag = SV_STR; out.as.ptr = r;
        return out;
    }
    if (v.tag == SV_CHAR) {
        char buf[8];
        buf[0] = '\'';
        size_t n = stone_utf8_encode((uint32_t)v.as.i, buf + 1);
        buf[1 + n] = '\'';
        return stone_str(buf, n + 2);
    }
    StoneStr *s = stone_val_to_str(v);
    StoneVal out; out.tag = SV_STR; out.as.ptr = s;
    return out;
}

static void stone_str_append_debug_val(StoneStr *r, StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneVal ds = stone_val_to_debug_str(v);
    StoneStr *s = (StoneStr*)ds.as.ptr;
    stone_str_append_raw(r, s->data, s->len);
    stone_tmp_flush(_tp);
}

STONE_RT_FN StoneStr *stone_val_to_str(StoneVal v) {
    char buf[128];
    switch (v.tag) {
        case SV_UNIT: return stone_str_raw("()", 2);
        case SV_BOOL: return v.as.b ? stone_str_raw("true", 4) : stone_str_raw("false", 5);
        case SV_INT: {
            int n = snprintf(buf, sizeof(buf), "%" PRId64, v.as.i);
            return stone_str_raw(buf, (size_t)n);
        }
        case SV_UINT: {
            int n = snprintf(buf, sizeof(buf), "%" PRIu64, v.as.u);
            return stone_str_raw(buf, (size_t)n);
        }
        case SV_CHAR: {
            char cbuf[4];
            size_t n = stone_utf8_encode((uint32_t)v.as.i, cbuf);
            return stone_str_raw(cbuf, n);
        }
        case SV_FLOAT: {
            if (isfinite(v.as.f) && trunc(v.as.f) == v.as.f && fabs(v.as.f) < 1e15) {
                int n = snprintf(buf, sizeof(buf), "%.1f", v.as.f);
                return stone_str_raw(buf, (size_t)n);
            }
            int n = snprintf(buf, sizeof(buf), "%.15g", v.as.f);
            if (isfinite(v.as.f) && !strchr(buf, '.') && !strchr(buf, 'e') && !strchr(buf, 'E')) {
                if ((size_t)n + 2 < sizeof(buf)) {
                    buf[n++] = '.';
                    buf[n++] = '0';
                    buf[n] = '\0';
                }
            }
            return stone_str_raw(buf, (size_t)n);
        }
        case SV_STR: return (StoneStr*)v.as.ptr;
        case SV_VEC: {
            StoneVec *vec = (StoneVec*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                stone_str_append_debug_val(r, vec->data[i]);
            }
            stone_str_append_raw(r, "]", 1);
            return r;
        }
        case SV_F64VEC: {
            StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                stone_str_append_debug_val(r, stone_float(vec->data[i]));
            }
            stone_str_append_raw(r, "]", 1);
            return r;
        }
        case SV_I64VEC: {
            StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                stone_str_append_i64(r, vec->data[i]);
            }
            stone_str_append_raw(r, "]", 1);
            return r;
        }
        case SV_PODVEC: {
            StonePodVec *pv = (StonePodVec*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < pv->len; i++) {
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                size_t _tp = stone_tmp_top;
                StoneVal ev = pv->box_elem(pv->data + i * pv->elem_size);
                stone_str_append_debug_val(r, ev);
                stone_tmp_flush(_tp);
            }
            stone_str_append_raw(r, "]", 1);
            return r;
        }
        case SV_STRUCT: {
            StoneStruct *st = (StoneStruct*)v.as.ptr;
            StoneStr *r = stone_str_alloc(64);
            stone_str_append_raw(r, st->type_name, strlen(st->type_name));
            stone_str_append_raw(r, " { ", 3);
            /* Sort field indices alphabetically to match VM BTreeMap display order */
            size_t *ord = NULL;
            if (st->field_count > 0) {
                ord = (size_t*)malloc(sizeof(size_t) * st->field_count);
                for (size_t i = 0; i < st->field_count; i++) ord[i] = i;
                for (size_t i = 1; i < st->field_count; i++) {
                    size_t key = ord[i], j = i;
                    while (j > 0 && strcmp(st->field_names[ord[j - 1]], st->field_names[key]) > 0) {
                        ord[j] = ord[j - 1];
                        j--;
                    }
                    ord[j] = key;
                }
            }
            for (size_t i = 0; i < st->field_count; i++) {
                size_t idx = ord[i];
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                stone_str_append_raw(r, st->field_names[idx], strlen(st->field_names[idx]));
                stone_str_append_raw(r, ": ", 2);
                stone_str_append_debug_val(r, st->fields[idx]);
            }
            free(ord);
            stone_str_append_raw(r, " }", 2);
            return r;
        }
        case SV_ENUM: {
            StoneEnum *en = (StoneEnum*)v.as.ptr;
            StoneStr *r = stone_str_alloc(48);
            if (en->enum_name && en->enum_name[0] != '\0') {
                stone_str_append_raw(r, en->enum_name, strlen(en->enum_name));
                stone_str_append_raw(r, ".", 1);
                stone_str_append_raw(r, en->variant_name, strlen(en->variant_name));
            } else {
                stone_str_append_raw(r, ".", 1);
                stone_str_append_raw(r, en->variant_name, strlen(en->variant_name));
            }
            if (en->arg_count > 0 && en->field_names != NULL) {
                stone_str_append_raw(r, " { ", 3);
                size_t *ord = (size_t*)malloc(sizeof(size_t) * en->arg_count);
                for (size_t i = 0; i < en->arg_count; i++) ord[i] = i;
                for (size_t i = 1; i < en->arg_count; i++) {
                    size_t key = ord[i], j = i;
                    while (j > 0 && strcmp(en->field_names[ord[j - 1]], en->field_names[key]) > 0) {
                        ord[j] = ord[j - 1];
                        j--;
                    }
                    ord[j] = key;
                }
                for (size_t i = 0; i < en->arg_count; i++) {
                    size_t idx = ord[i];
                    if (i > 0) stone_str_append_raw(r, ", ", 2);
                    stone_str_append_raw(r, en->field_names[idx], strlen(en->field_names[idx]));
                    stone_str_append_raw(r, ": ", 2);
                    stone_str_append_debug_val(r, en->args[idx]);
                }
                free(ord);
                stone_str_append_raw(r, " }", 2);
            } else if (en->arg_count > 0) {
                stone_str_append_raw(r, "(", 1);
                for (size_t i = 0; i < en->arg_count; i++) {
                    if (i > 0) stone_str_append_raw(r, ", ", 2);
                    stone_str_append_debug_val(r, en->args[i]);
                }
                stone_str_append_raw(r, ")", 1);
            }
            return r;
        }
        case SV_TUPLE: {
            StoneTuple *tp = (StoneTuple*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "(", 1);
            for (size_t i = 0; i < tp->len; i++) {
                if (i > 0) stone_str_append_raw(r, ", ", 2);
                stone_str_append_debug_val(r, tp->items[i]);
            }
            stone_str_append_raw(r, ")", 1);
            return r;
        }
        case SV_BYTES: {
            StoneBytes *b = (StoneBytes*)v.as.ptr;
            StoneStr *r = stone_str_alloc(16 + b->len * 3);
            stone_str_append_raw(r, "Bytes([", 7);
            for (size_t i = 0; i < b->len; i++) {
                if (i > 0) stone_str_append_raw(r, " ", 1);
                int n = snprintf(buf, sizeof(buf), "%02x", b->data[i]);
                stone_str_append_raw(r, buf, (size_t)n);
            }
            stone_str_append_raw(r, "])", 2);
            return r;
        }
        case SV_MAP: {
            StoneMap *m = (StoneMap*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "Map{", 4);
            bool first = true;
            for (size_t i = 0; i < m->item_len; i++) {
                if (!m->items[i].alive) continue;
                if (!first) stone_str_append_raw(r, ", ", 2);
                first = false;
                stone_str_append_debug_val(r, m->items[i].key);
                stone_str_append_raw(r, ": ", 2);
                stone_str_append_debug_val(r, m->items[i].val);
            }
            stone_str_append_raw(r, "}", 1);
            return r;
        }
        case SV_SET: {
            StoneMap *m = (StoneMap*)v.as.ptr;
            StoneStr *r = stone_str_alloc(32);
            stone_str_append_raw(r, "Set{", 4);
            bool first = true;
            for (size_t i = 0; i < m->item_len; i++) {
                if (!m->items[i].alive) continue;
                if (!first) stone_str_append_raw(r, ", ", 2);
                first = false;
                stone_str_append_debug_val(r, m->items[i].key);
            }
            stone_str_append_raw(r, "}", 1);
            return r;
        }
        case SV_CLOSURE: return stone_str_raw("<closure>", 9);
        case SV_RANGE: {
            StoneRange *r = (StoneRange*)v.as.ptr;
            int n = snprintf(buf, sizeof(buf), "%" PRId64 "%s%" PRId64, r->start, r->inclusive ? "..=" : "..", r->end);
            return stone_str_raw(buf, (size_t)n);
        }
        default: return stone_str_raw("<val>", 5);
    }
}

STONE_RT_FN StoneVal stone_val_to_str_val(StoneVal v) {
    StoneStr *s = stone_val_to_str(v);
    StoneVal out;
    out.tag = SV_STR;
    out.as.ptr = s;
    return out;
}

STONE_RT_FN StoneVal stone_to_str_method(StoneVal v) {
    if (v.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)v.as.ptr;
        return stone_str((const char*)b->data, b->len);
    }
    return stone_val_to_str_val(v);
}

STONE_RT_FN StoneVal stone_fmt(StoneVal tmpl_val, StoneVal *args, size_t argc) {
    StoneStr *r = stone_str_alloc(32);
    size_t _tp = stone_tmp_top;
    StoneStr *t = stone_val_to_str(tmpl_val);
    size_t ai = 0;
    size_t i = 0, seg = 0;
    while (i < t->len) {
        if (t->data[i] == '{' && i + 1 < t->len && t->data[i + 1] == '}' && ai < argc) {
            if (i > seg) stone_str_append_raw(r, t->data + seg, i - seg);
            stone_str_append_val(r, args[ai++]);
            i += 2;
            seg = i;
        } else {
            i++;
        }
    }
    if (t->len > seg) stone_str_append_raw(r, t->data + seg, t->len - seg);
    stone_tmp_flush(_tp);
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

STONE_RT_FN void stone_println(StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    fwrite(s->data, 1, s->len, stdout);
    fputc('\n', stdout);
    fflush(stdout);
    stone_tmp_flush(_tp);
}

STONE_RT_FN void stone_print(StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    fwrite(s->data, 1, s->len, stdout);
    fflush(stdout);
    stone_tmp_flush(_tp);
}

STONE_RT_FN void stone_eprintln(StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    fwrite(s->data, 1, s->len, stderr);
    fputc('\n', stderr);
    fflush(stderr);
    stone_tmp_flush(_tp);
}

STONE_RT_FN void stone_eprint(StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    fwrite(s->data, 1, s->len, stderr);
    fflush(stderr);
    stone_tmp_flush(_tp);
}

STONE_RT_FN void stone_panic(StoneVal v) {
    StoneStr *s = stone_val_to_str(v);
    fprintf(stderr, "Stone panic: %.*s\n", (int)s->len, s->data);
    exit(1);
}

STONE_RT_FN void stone_fail(StoneVal err) {
    if (stone_try_top != NULL) {
        StoneTryFrame *target = stone_try_top;
        stone_assign(&target->error, err);
        stone_unwind_to(target->saved_unwind_top, true);
        stone_scope_drop(target->saved_scope_top);
        stone_tmp_flush(target->saved_tmp_top);
        longjmp(target->buf, 1);
    }
    stone_unwind_to(NULL, true);
    StoneStr *s = stone_val_to_str(err);
    fprintf(stderr, "Unhandled Stone failure: %.*s\n", (int)s->len, s->data);
    exit(1);
}

/* === Enum & Struct Runtime === */
STONE_RT_FN StoneVal stone_enum(const char *ename, const char *vname, const char **fnames, StoneVal *args, size_t n) {
    StoneEnum *en = (StoneEnum*)malloc(sizeof(StoneEnum));
    en->enum_name = ename;
    en->variant_name = vname;
    en->arg_count = n;
    en->field_names = NULL;
    en->args = NULL;
    size_t bytes = sizeof(StoneEnum);
    if (n > 0) {
        en->args = (StoneVal*)malloc(sizeof(StoneVal) * n);
        for (size_t i = 0; i < n; i++) {
            en->args[i] = args ? stone_retain_val(args[i]) : stone_unit();
        }
        bytes += sizeof(StoneVal) * n;
        if (fnames) {
            en->field_names = (const char**)malloc(sizeof(const char*) * n);
            memcpy(en->field_names, fnames, sizeof(const char*) * n);
            bytes += sizeof(const char*) * n;
        }
    }
    stone_gc_register(&en->hdr, GC_ENUM, bytes);
    StoneVal v;
    v.tag = SV_ENUM;
    v.as.ptr = en;
    return v;
}

STONE_RT_FN StoneVal stone_some(StoneVal inner) {
    return stone_enum("Option", "Some", NULL, &inner, 1);
}

STONE_RT_FN StoneVal stone_none(void) {
    return stone_enum("Option", "None", NULL, NULL, 0);
}

STONE_RT_FN StoneVal stone_ok(StoneVal inner) {
    return stone_enum("Result", "Ok", NULL, &inner, 1);
}

STONE_RT_FN StoneVal stone_err(StoneVal inner) {
    return stone_enum("Result", "Err", NULL, &inner, 1);
}

static inline bool stone_enum_is(StoneVal v, const char *variant) {
    if (v.tag != SV_ENUM) return false;
    StoneEnum *en = (StoneEnum*)v.as.ptr;
    return strcmp(en->variant_name, variant) == 0;
}

static inline bool stone_enum_type_is(StoneVal v, const char *ename) {
    if (v.tag != SV_ENUM) return false;
    StoneEnum *en = (StoneEnum*)v.as.ptr;
    return en->enum_name != NULL && strcmp(en->enum_name, ename) == 0;
}

static inline size_t stone_enum_arg_count(StoneVal v) {
    if (v.tag != SV_ENUM) return 0;
    return ((StoneEnum*)v.as.ptr)->arg_count;
}

static inline StoneVal stone_enum_arg(StoneVal v, size_t idx) {
    if (v.tag != SV_ENUM) return stone_unit();
    StoneEnum *en = (StoneEnum*)v.as.ptr;
    if (idx < en->arg_count) return en->args[idx];
    return stone_unit();
}

static inline bool stone_is_empty_variant(StoneVal v) {
    if (v.tag != SV_ENUM) return false;
    StoneEnum *en = (StoneEnum*)v.as.ptr;
    return strcmp(en->variant_name, "None") == 0 || strcmp(en->variant_name, "Err") == 0;
}

static inline StoneVal stone_unwrap_if_variant(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if ((strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) && en->arg_count > 0) {
            return en->args[0];
        }
    }
    return v;
}

STONE_RT_FN StoneVal stone_closure_call(StoneVal cl_val, StoneVal *args, size_t argc);

STONE_RT_FN StoneVal stone_unwrap(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if ((strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) && en->arg_count > 0) {
            return en->args[0];
        }
        fprintf(stderr, "Stone unwrap failed on variant %s\n", en->variant_name);
        exit(1);
    }
    return v;
}

STONE_RT_FN StoneVal stone_unwrap_err(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Err") == 0 && en->arg_count > 0) return en->args[0];
        fprintf(stderr, "Stone unwrap_err failed on variant %s\n", en->variant_name);
        exit(1);
    }
    return v;
}

STONE_RT_FN StoneVal stone_expect(StoneVal v, StoneVal msg) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if ((strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) && en->arg_count > 0) {
            return en->args[0];
        }
        StoneStr *ms = stone_val_to_str(msg);
        fprintf(stderr, "Stone expect failed: %.*s\n", (int)ms->len, ms->data);
        exit(1);
    }
    return v;
}

STONE_RT_FN StoneVal stone_unwrap_or(StoneVal v, StoneVal fb) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if ((strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) && en->arg_count > 0) {
            return en->args[0];
        }
        return fb;
    }
    return v;
}

STONE_RT_FN StoneVal stone_unwrap_or_else(StoneVal v, StoneVal fn) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if ((strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) && en->arg_count > 0) {
            return en->args[0];
        }
        return stone_closure_call(fn, NULL, 0);
    }
    return v;
}

STONE_RT_FN StoneVal stone_result_ok_opt(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Ok") == 0) {
            return stone_some(en->arg_count > 0 ? en->args[0] : stone_unit());
        }
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_result_err_opt(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Err") == 0) {
            return stone_some(en->arg_count > 0 ? en->args[0] : stone_unit());
        }
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_option_or(StoneVal v, StoneVal other) {
    if (v.tag == SV_ENUM && strcmp(((StoneEnum*)v.as.ptr)->variant_name, "Some") == 0) return v;
    return other;
}

STONE_RT_FN StoneVal stone_enum_and_then(StoneVal v, StoneVal fn) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Some") == 0 || strcmp(en->variant_name, "Ok") == 0) {
            StoneVal arg = en->arg_count > 0 ? en->args[0] : stone_unit();
            return stone_closure_call(fn, &arg, 1);
        }
    }
    return v;
}

STONE_RT_FN bool stone_propagate_extract_err(StoneVal v, StoneVal *out_err) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Err") == 0) {
            stone_assign(out_err, en->arg_count > 0 ? en->args[0] : stone_unit());
            return true;
        }
        if (strcmp(en->variant_name, "None") == 0) {
            stone_assign(out_err, stone_none());
            return true;
        }
    }
    return false;
}

STONE_RT_FN StoneVal stone_propagate(StoneVal v) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Ok") == 0 || strcmp(en->variant_name, "Some") == 0) {
            return en->arg_count > 0 ? en->args[0] : stone_unit();
        }
        if (strcmp(en->variant_name, "Err") == 0) {
            stone_fail(en->arg_count > 0 ? en->args[0] : stone_unit());
        }
        if (strcmp(en->variant_name, "None") == 0) {
            stone_fail(stone_none());
        }
    }
    return v;
}

/* P1-1a: Single-allocation StoneStruct using static field_names table (1 malloc, 1 free!) */
STONE_RT_FN StoneVal stone_struct_new_static(const char *tname, const char *const *static_fnames, StoneVal *fields, size_t n) {
    size_t bytes = sizeof(StoneStruct) + sizeof(StoneVal) * n;
    StoneStruct *st = (StoneStruct*)malloc(bytes);
    st->type_name = tname;
    st->field_count = n;
    st->field_names = static_fnames;
    st->fields = n > 0 ? (StoneVal*)(void*)(st + 1) : NULL;
    st->flags = 0ULL;
    for (size_t i = 0; i < n; i++) {
        st->fields[i] = fields ? stone_retain_val(fields[i]) : stone_unit();
    }
    stone_gc_register(&st->hdr, GC_STRUCT, bytes);
    StoneVal v;
    v.tag = SV_STRUCT;
    v.as.ptr = st;
    return v;
}

STONE_RT_FN StoneVal stone_struct_new(const char *tname, const char **fnames, StoneVal *fields, size_t n) {
    size_t bytes = sizeof(StoneStruct) + sizeof(StoneVal) * n + sizeof(const char*) * n;
    StoneStruct *st = (StoneStruct*)malloc(bytes);
    st->type_name = tname;
    st->field_count = n;
    st->fields = n > 0 ? (StoneVal*)(void*)(st + 1) : NULL;
    st->flags = 1ULL;
    if (n > 0) {
        const char **fn_dst = (const char**)(void*)(st->fields + n);
        if (fnames) memcpy(fn_dst, fnames, sizeof(const char*) * n);
        else memset(fn_dst, 0, sizeof(const char*) * n);
        st->field_names = fn_dst;
        for (size_t i = 0; i < n; i++) {
            st->fields[i] = fields ? stone_retain_val(fields[i]) : stone_unit();
        }
    } else {
        st->field_names = NULL;
    }
    stone_gc_register(&st->hdr, GC_STRUCT, bytes);
    StoneVal v;
    v.tag = SV_STRUCT;
    v.as.ptr = st;
    return v;
}

STONE_RT_FN void stone_fail_typed(const char *err_type, const char *msg) {
    static const char *const fnames[1] = { "message" };
    StoneVal fvals[1] = { stone_str_cstr(msg) };
    StoneVal err = stone_struct_new_static(err_type, fnames, fvals, 1);
    stone_fail(err);
}

STONE_RT_FN StoneVal stone_struct_clone(StoneVal v) {
    if (v.tag != SV_STRUCT) return v;
    return stone_clone(v);
}

static inline bool stone_struct_is(StoneVal v, const char *tname) {
    if (v.tag != SV_STRUCT) return false;
    return strcmp(((StoneStruct*)v.as.ptr)->type_name, tname) == 0;
}

STONE_RT_FN STONE_COLD STONE_PURE StoneVal stone_struct_get(StoneVal v, const char *field) {
    if (v.tag == SV_STRUCT) {
        StoneStruct *st = (StoneStruct*)v.as.ptr;
        for (size_t i = 0; i < st->field_count; i++) {
            if (st->field_names[i] == field || strcmp(st->field_names[i], field) == 0) return st->fields[i];
        }
    } else if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (en->field_names) {
            for (size_t i = 0; i < en->arg_count; i++) {
                if (en->field_names[i] == field || strcmp(en->field_names[i], field) == 0) return en->args[i];
            }
        }
    }
    return stone_unit();
}

static inline StoneVal stone_struct_ensure_mut_str(StoneVal v, const char *field) {
    if (STONE_LIKELY(v.tag == SV_STRUCT)) {
        StoneStruct *st = (StoneStruct*)v.as.ptr;
        for (size_t i = 0; i < st->field_count; i++) {
            if (st->field_names[i] == field || strcmp(st->field_names[i], field) == 0) {
                stone_ensure_mut_str_slot(&st->fields[i]);
                return st->fields[i];
            }
        }
    }
    return stone_struct_get(v, field);
}

static inline StoneVal stone_struct_get_at(StoneVal v, size_t idx, const char *field) {
    if (STONE_LIKELY(v.tag == SV_STRUCT)) {
        StoneStruct *st = (StoneStruct*)v.as.ptr;
        if (STONE_LIKELY(idx < st->field_count && (st->field_names[idx] == field || strcmp(st->field_names[idx], field) == 0))) {
            return st->fields[idx];
        }
    }
    return stone_struct_get(v, field);
}

static inline int64_t stone_struct_get_i64_at(StoneVal v, size_t idx, const char *field) {
    return stone_as_i64(stone_struct_get_at(v, idx, field));
}

static inline uint64_t stone_struct_get_u64_at(StoneVal v, size_t idx, const char *field) {
    return stone_as_u64(stone_struct_get_at(v, idx, field));
}

static inline double stone_struct_get_f64_at(StoneVal v, size_t idx, const char *field) {
    return stone_as_f64(stone_struct_get_at(v, idx, field));
}

static inline bool stone_struct_get_bool_at(StoneVal v, size_t idx, const char *field) {
    return stone_as_bool(stone_struct_get_at(v, idx, field));
}

static inline void stone_struct_set(StoneVal v, const char *field, StoneVal val) {
    if (v.tag != SV_STRUCT) return;
    StoneStruct *st = (StoneStruct*)v.as.ptr;
    for (size_t i = 0; i < st->field_count; i++) {
        if (st->field_names[i] == field || strcmp(st->field_names[i], field) == 0) {
            stone_assign(&st->fields[i], val);
            return;
        }
    }
}

static inline void stone_struct_set_at(StoneVal v, size_t idx, const char *field, StoneVal val) {
    if (v.tag == SV_STRUCT) {
        StoneStruct *st = (StoneStruct*)v.as.ptr;
        if (idx < st->field_count && (st->field_names[idx] == field || strcmp(st->field_names[idx], field) == 0)) {
            stone_assign(&st->fields[idx], val);
            return;
        }
    }
    stone_struct_set(v, field, val);
}

/* === Tuple & Range Runtime === */
STONE_RT_FN StoneVal stone_tuple(StoneVal *items, size_t len) {
    StoneTuple *tp = (StoneTuple*)malloc(sizeof(StoneTuple));
    tp->len = len;
    tp->items = len > 0 ? (StoneVal*)malloc(sizeof(StoneVal) * len) : NULL;
    for (size_t i = 0; i < len; i++) {
        tp->items[i] = items ? stone_retain_val(items[i]) : stone_unit();
    }
    stone_gc_register(&tp->hdr, GC_TUPLE, sizeof(StoneTuple) + sizeof(StoneVal) * len);
    StoneVal v;
    v.tag = SV_TUPLE;
    v.as.ptr = tp;
    return v;
}

static inline StoneVal stone_tuple_get(StoneVal v, size_t idx) {
    if (v.tag != SV_TUPLE) return stone_unit();
    StoneTuple *tp = (StoneTuple*)v.as.ptr;
    return idx < tp->len ? tp->items[idx] : stone_unit();
}

static inline void stone_tuple_set(StoneVal v, size_t idx, StoneVal val) {
    if (v.tag != SV_TUPLE) return;
    StoneTuple *tp = (StoneTuple*)v.as.ptr;
    if (idx < tp->len) stone_assign(&tp->items[idx], val);
}

STONE_RT_FN StoneVal stone_range(int64_t start, int64_t end, bool inclusive) {
    StoneRange *r = (StoneRange*)malloc(sizeof(StoneRange));
    r->start = start;
    r->end = end;
    r->inclusive = inclusive;
    stone_gc_register(&r->hdr, GC_RANGE, sizeof(StoneRange));
    StoneVal v;
    v.tag = SV_RANGE;
    v.as.ptr = r;
    return v;
}

/* === Closure Runtime === */
STONE_RT_FN StoneVal stone_closure_new(StoneClosureFn fn, StoneVal *env, size_t env_len) {
    StoneClosure *cl = (StoneClosure*)malloc(sizeof(StoneClosure));
    cl->fn = fn;
    cl->env_len = 0;
    cl->env = NULL;
    size_t bytes = sizeof(StoneClosure);
    if (env_len > 0 && env) {
        cl->env = (StoneVal*)malloc(sizeof(StoneVal) * env_len);
        bytes += sizeof(StoneVal) * env_len;
    }
    stone_gc_register(&cl->hdr, GC_CLOSURE, bytes);
    /* BE-4: snapshot captured aggregates via stone_clone (matching VM snapshot_env semantics) */
    if (env_len > 0 && env) {
        for (size_t i = 0; i < env_len; i++) {
            size_t _tp = stone_tmp_top;
            cl->env[i] = stone_retain_val(stone_clone(env[i]));
            cl->env_len = i + 1;
            stone_tmp_flush(_tp);
        }
    }
    StoneVal v;
    v.tag = SV_CLOSURE;
    v.as.ptr = cl;
    return v;
}

/* Zero-clone closure for synchronous non-escaping operations (Parallel.*, sort_by, map/filter/fold) */
STONE_RT_FN StoneVal stone_closure_new_borrowed(StoneClosureFn fn, StoneVal *env, size_t env_len) {
    StoneClosure *cl = (StoneClosure*)malloc(sizeof(StoneClosure));
    cl->fn = fn;
    cl->env_len = 0;
    cl->env = NULL;
    size_t bytes = sizeof(StoneClosure);
    if (env_len > 0 && env) {
        cl->env = (StoneVal*)malloc(sizeof(StoneVal) * env_len);
        bytes += sizeof(StoneVal) * env_len;
    }
    stone_gc_register(&cl->hdr, GC_CLOSURE, bytes);
    if (env_len > 0 && env) {
        for (size_t i = 0; i < env_len; i++) {
            cl->env[i] = stone_retain_val(env[i]);
            cl->env_len = i + 1;
        }
    }
    StoneVal v;
    v.tag = SV_CLOSURE;
    v.as.ptr = cl;
    return v;
}

STONE_RT_FN StoneVal stone_closure_call(StoneVal cl_val, StoneVal *args, size_t argc) {
    if (cl_val.tag != SV_CLOSURE) {
        fprintf(stderr, "Stone runtime error: attempted to call non-closure value\n");
        exit(1);
    }
    StoneClosure *cl = (StoneClosure*)cl_val.as.ptr;
    return cl->fn(cl->env, args, argc);
}

static inline bool stone_is_any_vec(uint8_t tag) {
    return tag == SV_VEC || tag == SV_F64VEC || tag == SV_I64VEC || tag == SV_PODVEC;
}

static inline size_t stone_any_vec_len(StoneVal v) {
    if (v.tag == SV_VEC) return ((StoneVec*)v.as.ptr)->len;
    if (v.tag == SV_F64VEC) return ((StoneF64Vec*)v.as.ptr)->len;
    if (v.tag == SV_I64VEC) return ((StoneI64Vec*)v.as.ptr)->len;
    if (v.tag == SV_PODVEC) return ((StonePodVec*)v.as.ptr)->len;
    return 0;
}

static inline StoneVal stone_any_vec_get_val(StoneVal v, size_t i) {
    if (v.tag == SV_VEC) return ((StoneVec*)v.as.ptr)->data[i];
    if (v.tag == SV_F64VEC) return stone_float(((StoneF64Vec*)v.as.ptr)->data[i]);
    if (v.tag == SV_I64VEC) return stone_int(((StoneI64Vec*)v.as.ptr)->data[i]);
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        return pv->box_elem(pv->data + i * pv->elem_size);
    }
    return stone_unit();
}

/* === Equality, Comparison, Arithmetic on StoneVal === */
STONE_RT_FN StoneMapItem *stone_map_find(StoneMap *m, StoneVal key);

typedef struct StoneEqPair {
    StoneVal a;
    StoneVal b;
} StoneEqPair;

/* BE-14 + BE-15 + BE-18: Iterative heap-worklist equality with IEEE NaN, packed Vecs & structural Map/Set */
STONE_RT_FN bool stone_val_eq(StoneVal root_a, StoneVal root_b) {
    StoneEqPair sbuf[64];
    StoneEqPair *stk = sbuf;
    size_t cap = 64;
    size_t sp = 0;
    stk[sp].a = root_a;
    stk[sp].b = root_b;
    sp++;
    bool eq = true;

    while (sp > 0) {
        StoneVal a = stk[--sp].a;
        StoneVal b = stk[sp].b;
        if (a.tag == SV_STRUCT) {
            bool handled = false;
            bool res = stone_dispatch_struct_eq(a, b, &handled);
            if (handled) {
                if (!res) { eq = false; break; }
                continue;
            }
        }
        if (a.tag == SV_INT && b.tag == SV_UINT) {
            if (!(a.as.i >= 0 && (uint64_t)a.as.i == b.as.u)) { eq = false; break; }
            continue;
        }
        if (a.tag == SV_UINT && b.tag == SV_INT) {
            if (!(b.as.i >= 0 && a.as.u == (uint64_t)b.as.i)) { eq = false; break; }
            continue;
        }
        if (a.tag == SV_INT && b.tag == SV_FLOAT) {
            if (!((double)a.as.i == b.as.f)) { eq = false; break; }
            continue;
        }
        if (a.tag == SV_FLOAT && b.tag == SV_INT) {
            if (!(a.as.f == (double)b.as.i)) { eq = false; break; }
            continue;
        }
        if (a.tag == SV_UINT && b.tag == SV_FLOAT) {
            if (!((double)a.as.u == b.as.f)) { eq = false; break; }
            continue;
        }
        if (a.tag == SV_FLOAT && b.tag == SV_UINT) {
            if (!(a.as.f == (double)b.as.u)) { eq = false; break; }
            continue;
        }
        if (a.tag != b.tag) {
            if (stone_is_any_vec(a.tag) && stone_is_any_vec(b.tag)) {
                size_t na = stone_any_vec_len(a);
                size_t nb = stone_any_vec_len(b);
                if (na != nb) { eq = false; break; }
                for (size_t i = 0; i < na; i++) {
                    size_t _tp = stone_tmp_top;
                    StoneVal ea = stone_any_vec_get_val(a, i);
                    StoneVal eb = stone_any_vec_get_val(b, i);
                    bool item_eq = stone_val_eq(ea, eb);
                    stone_tmp_flush(_tp);
                    if (!item_eq) { eq = false; break; }
                }
                if (!eq) break;
                continue;
            }
            eq = false;
            break;
        }
        switch (a.tag) {
            case SV_UNIT: break;
            case SV_BOOL:
                if (a.as.b != b.as.b) { eq = false; }
                break;
            case SV_INT:
            case SV_CHAR:
                if (a.as.i != b.as.i) { eq = false; }
                break;
            case SV_UINT:
                if (a.as.u != b.as.u) { eq = false; }
                break;
            case SV_FLOAT:
                /* BE-14: strict IEEE-754 (NaN == NaN is false) */
                if (!(a.as.f == b.as.f)) { eq = false; }
                break;
            case SV_STR: {
                if (a.as.ptr == b.as.ptr) break;
                StoneStr *sa = (StoneStr*)a.as.ptr;
                StoneStr *sb = (StoneStr*)b.as.ptr;
                if (sa->len != sb->len || (sa->len > 0 && memcmp(sa->data, sb->data, sa->len) != 0)) {
                    eq = false;
                }
                break;
            }
            case SV_BYTES: {
                if (a.as.ptr == b.as.ptr) break;
                StoneBytes *ba = (StoneBytes*)a.as.ptr;
                StoneBytes *bb = (StoneBytes*)b.as.ptr;
                if (ba->len != bb->len || (ba->len > 0 && memcmp(ba->data, bb->data, ba->len) != 0)) {
                    eq = false;
                }
                break;
            }
            case SV_VEC: {
                StoneVec *va = (StoneVec*)a.as.ptr;
                StoneVec *vb = (StoneVec*)b.as.ptr;
                if (va->len != vb->len) { eq = false; break; }
                if (sp + va->len > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + va->len) ncap *= 2;
                    StoneEqPair *ns = (StoneEqPair*)malloc(sizeof(StoneEqPair) * ncap);
                    memcpy(ns, stk, sizeof(StoneEqPair) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = va->len; i > 0; i--) {
                    stk[sp].a = va->data[i - 1];
                    stk[sp].b = vb->data[i - 1];
                    sp++;
                }
                break;
            }
            case SV_I64VEC: {
                StoneI64Vec *va = (StoneI64Vec*)a.as.ptr;
                StoneI64Vec *vb = (StoneI64Vec*)b.as.ptr;
                if (va->len != vb->len || (va->len > 0 && memcmp(va->data, vb->data, sizeof(int64_t) * va->len) != 0)) {
                    eq = false;
                }
                break;
            }
            case SV_F64VEC: {
                StoneF64Vec *va = (StoneF64Vec*)a.as.ptr;
                StoneF64Vec *vb = (StoneF64Vec*)b.as.ptr;
                if (va->len != vb->len) { eq = false; break; }
                for (size_t i = 0; i < va->len; i++) {
                    if (!(va->data[i] == vb->data[i])) { eq = false; break; }
                }
                break;
            }
            case SV_PODVEC: {
                StonePodVec *pa = (StonePodVec*)a.as.ptr;
                StonePodVec *pb = (StonePodVec*)b.as.ptr;
                if (pa->len != pb->len) { eq = false; break; }
                for (size_t i = 0; i < pa->len; i++) {
                    size_t _tp = stone_tmp_top;
                    StoneVal ea = pa->box_elem(pa->data + i * pa->elem_size);
                    StoneVal eb = pb->box_elem(pb->data + i * pb->elem_size);
                    bool item_eq = stone_val_eq(ea, eb);
                    stone_tmp_flush(_tp);
                    if (!item_eq) { eq = false; break; }
                }
                break;
            }
            case SV_STRUCT: {
                StoneStruct *sa = (StoneStruct*)a.as.ptr;
                StoneStruct *sb = (StoneStruct*)b.as.ptr;
                if (strcmp(sa->type_name, sb->type_name) != 0 || sa->field_count != sb->field_count) {
                    eq = false;
                    break;
                }
                if (sp + sa->field_count > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + sa->field_count) ncap *= 2;
                    StoneEqPair *ns = (StoneEqPair*)malloc(sizeof(StoneEqPair) * ncap);
                    memcpy(ns, stk, sizeof(StoneEqPair) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = sa->field_count; i > 0; i--) {
                    size_t idx = i - 1;
                    stk[sp].a = sa->fields[idx];
                    stk[sp].b = stone_struct_get_at(b, idx, sa->field_names[idx]);
                    sp++;
                }
                break;
            }
            case SV_ENUM: {
                StoneEnum *ea = (StoneEnum*)a.as.ptr;
                StoneEnum *eb = (StoneEnum*)b.as.ptr;
                if (strcmp(ea->variant_name, eb->variant_name) != 0 || ea->arg_count != eb->arg_count) {
                    eq = false;
                    break;
                }
                if (sp + ea->arg_count > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + ea->arg_count) ncap *= 2;
                    StoneEqPair *ns = (StoneEqPair*)malloc(sizeof(StoneEqPair) * ncap);
                    memcpy(ns, stk, sizeof(StoneEqPair) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = ea->arg_count; i > 0; i--) {
                    stk[sp].a = ea->args[i - 1];
                    stk[sp].b = eb->args[i - 1];
                    sp++;
                }
                break;
            }
            case SV_TUPLE: {
                StoneTuple *ta = (StoneTuple*)a.as.ptr;
                StoneTuple *tb = (StoneTuple*)b.as.ptr;
                if (ta->len != tb->len) { eq = false; break; }
                if (sp + ta->len > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + ta->len) ncap *= 2;
                    StoneEqPair *ns = (StoneEqPair*)malloc(sizeof(StoneEqPair) * ncap);
                    memcpy(ns, stk, sizeof(StoneEqPair) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = ta->len; i > 0; i--) {
                    stk[sp].a = ta->items[i - 1];
                    stk[sp].b = tb->items[i - 1];
                    sp++;
                }
                break;
            }
            case SV_MAP: {
                /* BE-15: structural Map equality */
                StoneMap *ma = (StoneMap*)a.as.ptr;
                StoneMap *mb = (StoneMap*)b.as.ptr;
                if (ma->len != mb->len) { eq = false; break; }
                if (sp + ma->len > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + ma->len) ncap *= 2;
                    StoneEqPair *ns = (StoneEqPair*)malloc(sizeof(StoneEqPair) * ncap);
                    memcpy(ns, stk, sizeof(StoneEqPair) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = 0; i < ma->item_len; i++) {
                    if (!ma->items[i].alive) continue;
                    StoneMapItem *hit = stone_map_find(mb, ma->items[i].key);
                    if (!hit) { eq = false; break; }
                    stk[sp].a = ma->items[i].val;
                    stk[sp].b = hit->val;
                    sp++;
                }
                break;
            }
            case SV_SET: {
                /* BE-15: structural Set equality */
                StoneMap *ma = (StoneMap*)a.as.ptr;
                StoneMap *mb = (StoneMap*)b.as.ptr;
                if (ma->len != mb->len) { eq = false; break; }
                for (size_t i = 0; i < ma->item_len; i++) {
                    if (!ma->items[i].alive) continue;
                    if (!stone_map_find(mb, ma->items[i].key)) { eq = false; break; }
                }
                break;
            }
            default:
                if (a.as.ptr != b.as.ptr) { eq = false; }
                break;
        }
        if (!eq) break;
    }

    if (stk != sbuf) free(stk);
    return eq;
}

/* Total order comparator (safe for qsort; puts NaN last) */
static inline int stone_val_cmp(StoneVal a, StoneVal b) {
    if ((a.tag == SV_INT || a.tag == SV_CHAR) && (b.tag == SV_INT || b.tag == SV_CHAR)) {
        return (a.as.i < b.as.i) ? -1 : (a.as.i > b.as.i ? 1 : 0);
    }
    if (a.tag == SV_UINT && b.tag == SV_UINT) {
        return (a.as.u < b.as.u) ? -1 : (a.as.u > b.as.u ? 1 : 0);
    }
    if (a.tag == SV_INT && b.tag == SV_UINT) {
        if (a.as.i < 0) return -1;
        uint64_t ua = (uint64_t)a.as.i;
        return (ua < b.as.u) ? -1 : (ua > b.as.u ? 1 : 0);
    }
    if (a.tag == SV_UINT && b.tag == SV_INT) {
        if (b.as.i < 0) return 1;
        uint64_t ub = (uint64_t)b.as.i;
        return (a.as.u < ub) ? -1 : (a.as.u > ub ? 1 : 0);
    }
    if ((a.tag == SV_FLOAT || a.tag == SV_INT || a.tag == SV_UINT) &&
        (b.tag == SV_FLOAT || b.tag == SV_INT || b.tag == SV_UINT)) {
        double da = stone_as_f64(a), db = stone_as_f64(b);
        bool na = (isnan(da) != 0), nb = (isnan(db) != 0);
        if (na && nb) return 0;
        if (na) return 1;
        if (nb) return -1;
        return (da < db) ? -1 : (da > db ? 1 : 0);
    }
    if (a.tag == SV_BOOL && b.tag == SV_BOOL) {
        return (a.as.b < b.as.b) ? -1 : (a.as.b > b.as.b ? 1 : 0);
    }
    if (a.tag == SV_STR && b.tag == SV_STR) {
        StoneStr *sa = (StoneStr*)a.as.ptr;
        StoneStr *sb = (StoneStr*)b.as.ptr;
        size_t m = sa->len < sb->len ? sa->len : sb->len;
        int c = m > 0 ? memcmp(sa->data, sb->data, m) : 0;
        if (c != 0) return c < 0 ? -1 : 1;
        return (sa->len < sb->len) ? -1 : (sa->len > sb->len ? 1 : 0);
    }
    return 0;
}

/* BE-14: IEEE-754 partial-order comparator returning 2 when NaN makes operands unordered */
static inline int stone_val_cmp_ord(StoneVal a, StoneVal b) {
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) {
        double da = stone_as_f64(a), db = stone_as_f64(b);
        if (isnan(da) || isnan(db)) return 2;
        return (da < db) ? -1 : (da > db ? 1 : 0);
    }
    return stone_val_cmp(a, b);
}

static inline bool stone_val_lt(StoneVal a, StoneVal b) { return stone_val_cmp_ord(a, b) == -1; }
static inline bool stone_val_le(StoneVal a, StoneVal b) { int c = stone_val_cmp_ord(a, b); return c == -1 || c == 0; }
static inline bool stone_val_gt(StoneVal a, StoneVal b) { return stone_val_cmp_ord(a, b) == 1; }
static inline bool stone_val_ge(StoneVal a, StoneVal b) { int c = stone_val_cmp_ord(a, b); return c == 1 || c == 0; }

static inline StoneVal stone_val_add(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(0, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_STR || b.tag == SV_STR) return stone_str_concat(a, b);
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(stone_as_f64(a) + stone_as_f64(b));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_as_u64(a) + stone_as_u64(b));
    return stone_int((int64_t)((uint64_t)stone_as_i64(a) + (uint64_t)stone_as_i64(b)));
}

static inline StoneVal stone_val_sub(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(1, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(stone_as_f64(a) - stone_as_f64(b));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_as_u64(a) - stone_as_u64(b));
    return stone_int((int64_t)((uint64_t)stone_as_i64(a) - (uint64_t)stone_as_i64(b)));
}

static inline StoneVal stone_val_mul(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(2, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(stone_as_f64(a) * stone_as_f64(b));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_as_u64(a) * stone_as_u64(b));
    return stone_int((int64_t)((uint64_t)stone_as_i64(a) * (uint64_t)stone_as_i64(b)));
}

static inline StoneVal stone_val_div(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(3, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(stone_as_f64(a) / stone_as_f64(b));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_udiv_checked(stone_as_u64(a), stone_as_u64(b)));
    return stone_int(stone_div_checked(stone_as_i64(a), stone_as_i64(b)));
}

static inline StoneVal stone_val_div_proven(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(3, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(stone_as_f64(a) / stone_as_f64(b));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_as_u64(a) / stone_as_u64(b));
    return stone_int(stone_as_i64(a) / stone_as_i64(b));
}

static inline StoneVal stone_val_rem(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(4, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(fmod(stone_as_f64(a), stone_as_f64(b)));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_urem_checked(stone_as_u64(a), stone_as_u64(b)));
    return stone_int(stone_rem_checked(stone_as_i64(a), stone_as_i64(b)));
}

static inline StoneVal stone_val_rem_proven(StoneVal a, StoneVal b) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_binop(4, a, b, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(fmod(stone_as_f64(a), stone_as_f64(b)));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_as_u64(a) % stone_as_u64(b));
    return stone_int(stone_as_i64(a) % stone_as_i64(b));
}

static inline StoneVal stone_val_neg(StoneVal a) {
    if (a.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_neg(a, &handled);
        if (handled) return res;
    }
    if (a.tag == SV_FLOAT) return stone_float(-a.as.f);
    if (a.tag == SV_UINT) return stone_uint(0ULL - a.as.u);
    return stone_int((int64_t)(0ULL - (uint64_t)stone_as_i64(a)));
}

static inline StoneVal stone_val_abs(StoneVal a) {
    if (a.tag == SV_FLOAT) return stone_float(fabs(a.as.f));
    if (a.tag == SV_UINT) return a;
    return stone_int(stone_abs_i64(stone_as_i64(a)));
}

static inline StoneVal stone_val_signum(StoneVal a) {
    if (a.tag == SV_FLOAT) return stone_float(stone_signum_f64(a.as.f));
    if (a.tag == SV_UINT) return stone_uint(a.as.u > 0ULL ? 1ULL : 0ULL);
    return stone_int(stone_signum_i64(stone_as_i64(a)));
}

static inline StoneVal stone_val_min(StoneVal a, StoneVal b) {
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(fmin(stone_as_f64(a), stone_as_f64(b)));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_min_u64(stone_as_u64(a), stone_as_u64(b)));
    return stone_int(stone_min_i64(stone_as_i64(a), stone_as_i64(b)));
}

static inline StoneVal stone_val_max(StoneVal a, StoneVal b) {
    if (a.tag == SV_FLOAT || b.tag == SV_FLOAT) return stone_float(fmax(stone_as_f64(a), stone_as_f64(b)));
    if (a.tag == SV_UINT || b.tag == SV_UINT) return stone_uint(stone_max_u64(stone_as_u64(a), stone_as_u64(b)));
    return stone_int(stone_max_i64(stone_as_i64(a), stone_as_i64(b)));
}

static inline StoneVal stone_val_clamp(StoneVal x, StoneVal lo, StoneVal hi) {
    if (x.tag == SV_FLOAT || lo.tag == SV_FLOAT || hi.tag == SV_FLOAT) {
        return stone_float(fmin(fmax(stone_as_f64(x), stone_as_f64(lo)), stone_as_f64(hi)));
    }
    if (x.tag == SV_UINT || lo.tag == SV_UINT || hi.tag == SV_UINT) {
        return stone_uint(stone_min_u64(stone_max_u64(stone_as_u64(x), stone_as_u64(lo)), stone_as_u64(hi)));
    }
    return stone_int(stone_min_i64(stone_max_i64(stone_as_i64(x), stone_as_i64(lo)), stone_as_i64(hi)));
}

STONE_RT_FN int64_t stone_val_to_i64(StoneVal v) {
    if (v.tag == SV_STR) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        char *end = NULL;
        errno = 0;
        const char *p = s->data;
        while (*p && isspace((unsigned char)*p)) p++;
        long long val = strtoll(p, &end, 10);
        while (end && *end && isspace((unsigned char)*end)) end++;
        if (errno == 0 && end != p && *end == '\0') return (int64_t)val;
        stone_fail(stone_str_cstr("parse_i64 failed"));
    }
    return stone_as_i64(v);
}

STONE_RT_FN uint64_t stone_val_to_u64(StoneVal v) {
    if (v.tag == SV_STR) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        char *end = NULL;
        errno = 0;
        const char *p = s->data;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '-') stone_fail(stone_str_cstr("parse_u64 failed"));
        unsigned long long val = strtoull(p, &end, 10);
        while (end && *end && isspace((unsigned char)*end)) end++;
        if (errno == 0 && end != p && *end == '\0') return (uint64_t)val;
        stone_fail(stone_str_cstr("parse_u64 failed"));
    }
    return stone_as_u64(v);
}

STONE_RT_FN int64_t stone_val_to_u8(StoneVal v) {
    if (v.tag == SV_FLOAT) return stone_f64_to_u8(v.as.f);
    return (int64_t)(uint8_t)stone_as_u64(v);
}

STONE_RT_FN double stone_val_to_f64(StoneVal v) {
    if (v.tag == SV_STR) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        char *end = NULL;
        errno = 0;
        const char *p = s->data;
        while (*p && isspace((unsigned char)*p)) p++;
        double val = strtod(p, &end);
        while (end && *end && isspace((unsigned char)*end)) end++;
        if (errno == 0 && end != p && *end == '\0') return val;
        stone_fail(stone_str_cstr("parse_f64 failed"));
    }
    return stone_as_f64(v);
}

/* === Vec, Packed Typed Vec (f64/i64/POD) & Bytes Runtime === */
STONE_RT_FN StoneVal stone_vec_with_cap(size_t cap) {
    StoneVec *v = (StoneVec*)malloc(sizeof(StoneVec));
    v->len = 0;
    v->cap = cap < 4 ? 4 : cap;
    v->data = (StoneVal*)malloc(sizeof(StoneVal) * v->cap);
    stone_gc_register(&v->hdr, GC_VEC, sizeof(StoneVec) + sizeof(StoneVal) * v->cap);
    StoneVal out;
    out.tag = SV_VEC;
    out.as.ptr = v;
    return out;
}

STONE_RT_FN StoneVal stone_vec_new(void) { return stone_vec_with_cap(8); }

STONE_RT_FN StoneVal stone_f64vec_with_cap(size_t cap) {
    StoneF64Vec *v = (StoneF64Vec*)malloc(sizeof(StoneF64Vec));
    v->len = 0;
    v->cap = cap < 4 ? 4 : cap;
    v->data = (double*)malloc(sizeof(double) * v->cap);
    stone_gc_register(&v->hdr, GC_F64VEC, sizeof(StoneF64Vec) + sizeof(double) * v->cap);
    StoneVal out;
    out.tag = SV_F64VEC;
    out.as.ptr = v;
    return out;
}

STONE_RT_FN StoneVal stone_f64vec_new(void) { return stone_f64vec_with_cap(8); }

STONE_RT_FN StoneVal stone_f64vec_repeat(double elem, int64_t count) {
    size_t n = count > 0 ? (size_t)count : 0;
    StoneVal v = stone_f64vec_with_cap(n);
    StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
    for (size_t i = 0; i < n; i++) vec->data[i] = elem;
    vec->len = n;
    return v;
}

STONE_RT_FN void stone_f64vec_grow(StoneF64Vec *vec) {
    size_t old_cap = vec->cap;
    vec->cap = vec->cap ? vec->cap * 2 : 8;
    vec->data = (double*)realloc(vec->data, sizeof(double) * vec->cap);
    stone_gc_adjust_bytes(&vec->hdr, sizeof(double) * old_cap, sizeof(double) * vec->cap);
}

STONE_RT_FN StoneVal stone_i64vec_with_cap(size_t cap) {
    StoneI64Vec *v = (StoneI64Vec*)malloc(sizeof(StoneI64Vec));
    v->len = 0;
    v->cap = cap < 4 ? 4 : cap;
    v->data = (int64_t*)malloc(sizeof(int64_t) * v->cap);
    stone_gc_register(&v->hdr, GC_I64VEC, sizeof(StoneI64Vec) + sizeof(int64_t) * v->cap);
    StoneVal out;
    out.tag = SV_I64VEC;
    out.as.ptr = v;
    return out;
}

STONE_RT_FN StoneVal stone_i64vec_new(void) { return stone_i64vec_with_cap(8); }

STONE_RT_FN StoneVal stone_i64vec_repeat(int64_t elem, int64_t count) {
    size_t n = count > 0 ? (size_t)count : 0;
    StoneVal v = stone_i64vec_with_cap(n);
    StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
    for (size_t i = 0; i < n; i++) vec->data[i] = elem;
    vec->len = n;
    return v;
}

STONE_RT_FN void stone_i64vec_grow(StoneI64Vec *vec) {
    size_t old_cap = vec->cap;
    vec->cap = vec->cap ? vec->cap * 2 : 8;
    vec->data = (int64_t*)realloc(vec->data, sizeof(int64_t) * vec->cap);
    stone_gc_adjust_bytes(&vec->hdr, sizeof(int64_t) * old_cap, sizeof(int64_t) * vec->cap);
}

STONE_RT_FN StoneVal stone_podvec_with_cap(const char *tname, size_t elem_size, StonePodBoxFn box_fn, StonePodUnboxFn unbox_fn, size_t cap) {
    StonePodVec *pv = (StonePodVec*)malloc(sizeof(StonePodVec));
    pv->type_name = tname;
    pv->elem_size = elem_size > 0 ? elem_size : 1;
    pv->box_elem = box_fn;
    pv->unbox_elem = unbox_fn;
    pv->len = 0;
    pv->cap = cap < 4 ? 4 : cap;
    pv->data = (uint8_t*)malloc(pv->elem_size * pv->cap);
    stone_gc_register(&pv->hdr, GC_PODVEC, sizeof(StonePodVec) + pv->elem_size * pv->cap);
    StoneVal out;
    out.tag = SV_PODVEC;
    out.as.ptr = pv;
    return out;
}

STONE_RT_FN StoneVal stone_podvec_new(const char *tname, size_t elem_size, StonePodBoxFn box_fn, StonePodUnboxFn unbox_fn) {
    return stone_podvec_with_cap(tname, elem_size, box_fn, unbox_fn, 8);
}

STONE_RT_FN StoneVal stone_podvec_repeat_raw(const char *tname, size_t elem_size, StonePodBoxFn box_fn, StonePodUnboxFn unbox_fn, const void *elem, int64_t count) {
    size_t n = count > 0 ? (size_t)count : 0;
    StoneVal v = stone_podvec_with_cap(tname, elem_size, box_fn, unbox_fn, n);
    StonePodVec *pv = (StonePodVec*)v.as.ptr;
    for (size_t i = 0; i < n; i++) {
        memcpy(pv->data + i * pv->elem_size, elem, pv->elem_size);
    }
    pv->len = n;
    return v;
}

STONE_RT_FN void stone_podvec_grow(StonePodVec *pv) {
    size_t old_cap = pv->cap;
    pv->cap = pv->cap ? pv->cap * 2 : 8;
    pv->data = (uint8_t*)realloc(pv->data, pv->elem_size * pv->cap);
    stone_gc_adjust_bytes(&pv->hdr, pv->elem_size * old_cap, pv->elem_size * pv->cap);
}

static inline void stone_podvec_push_raw(StoneVal v, const void *elem) {
    StonePodVec *pv = (StonePodVec*)v.as.ptr;
    if (STONE_UNLIKELY(pv->len >= pv->cap)) {
        stone_podvec_grow(pv);
    }
    memcpy(pv->data + pv->len * pv->elem_size, elem, pv->elem_size);
    pv->len++;
}

STONE_RT_FN StoneVal stone_vec_repeat(StoneVal elem, int64_t count) {
    size_t n = count > 0 ? (size_t)count : 0;
    StoneVal v = stone_vec_with_cap(n);
    StoneVec *vec = (StoneVec*)v.as.ptr;
    /* BE-4: clone each slot so nested repeats like [[0; 2]; 2] create independent rows */
    for (size_t i = 0; i < n; i++) {
        size_t _tp = stone_tmp_top;
        vec->data[i] = stone_retain_val(stone_clone(elem));
        vec->len = i + 1;
        stone_tmp_flush(_tp);
    }
    return v;
}

static inline void stone_vec_push(StoneVal v, StoneVal item) {
    if (STONE_LIKELY(v.tag == SV_VEC)) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (STONE_UNLIKELY(vec->len >= vec->cap)) {
            size_t old_cap = vec->cap;
            vec->cap = vec->cap ? vec->cap * 2 : 8;
            vec->data = (StoneVal*)realloc(vec->data, sizeof(StoneVal) * vec->cap);
            stone_gc_adjust_bytes(&vec->hdr, sizeof(StoneVal) * old_cap, sizeof(StoneVal) * vec->cap);
        }
        vec->data[vec->len++] = stone_retain_val(item);
        return;
    }
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (STONE_UNLIKELY(vec->len >= vec->cap)) stone_f64vec_grow(vec);
        vec->data[vec->len++] = stone_as_f64(item);
        return;
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (STONE_UNLIKELY(vec->len >= vec->cap)) stone_i64vec_grow(vec);
        vec->data[vec->len++] = stone_as_i64(item);
        return;
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (STONE_UNLIKELY(pv->len >= pv->cap)) stone_podvec_grow(pv);
        pv->unbox_elem(item, pv->data + pv->len * pv->elem_size);
        pv->len++;
    }
}

static inline void stone_f64vec_push(StoneVal v, double item) {
    if (STONE_LIKELY(v.tag == SV_F64VEC)) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (STONE_UNLIKELY(vec->len >= vec->cap)) stone_f64vec_grow(vec);
        vec->data[vec->len++] = item;
        return;
    }
    stone_vec_push(v, stone_float(item));
}

static inline void stone_i64vec_push(StoneVal v, int64_t item) {
    if (STONE_LIKELY(v.tag == SV_I64VEC)) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (STONE_UNLIKELY(vec->len >= vec->cap)) stone_i64vec_grow(vec);
        vec->data[vec->len++] = item;
        return;
    }
    stone_vec_push(v, stone_int(item));
}

STONE_RT_FN StoneVal stone_range_vec(int64_t start, int64_t end) {
    size_t n = (end > start) ? (size_t)(end - start) : 0;
    StoneVal v = stone_i64vec_with_cap(n);
    StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
    for (size_t i = 0; i < n; i++) vec->data[i] = start + (int64_t)i;
    vec->len = n;
    return v;
}

STONE_RT_FN StoneVal stone_vec_pop(StoneVal v) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (vec->len == 0) return stone_none();
        StoneVal popped = vec->data[--vec->len];
        StoneVal res = stone_some(popped);
        stone_release(popped);
        return res;
    }
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (vec->len == 0) return stone_none();
        return stone_some(stone_float(vec->data[--vec->len]));
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (vec->len == 0) return stone_none();
        return stone_some(stone_int(vec->data[--vec->len]));
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (pv->len == 0) return stone_none();
        pv->len--;
        size_t _tp = stone_tmp_top;
        StoneVal elem = pv->box_elem(pv->data + pv->len * pv->elem_size);
        StoneVal res = stone_retain_val(stone_some(elem));
        stone_tmp_flush(_tp);
        stone_tmp_push_val(res);
        return res;
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_vec_first(StoneVal v) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        return vec->len > 0 ? stone_some(vec->data[0]) : stone_none();
    }
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        return vec->len > 0 ? stone_some(stone_float(vec->data[0])) : stone_none();
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        return vec->len > 0 ? stone_some(stone_int(vec->data[0])) : stone_none();
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (pv->len == 0) return stone_none();
        size_t _tp = stone_tmp_top;
        StoneVal elem = pv->box_elem(pv->data);
        StoneVal res = stone_retain_val(stone_some(elem));
        stone_tmp_flush(_tp);
        stone_tmp_push_val(res);
        return res;
    }
    if (v.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)v.as.ptr;
        return b->len > 0 ? stone_some(stone_int((int64_t)b->data[0])) : stone_none();
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_vec_last(StoneVal v) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        return vec->len > 0 ? stone_some(vec->data[vec->len - 1]) : stone_none();
    }
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        return vec->len > 0 ? stone_some(stone_float(vec->data[vec->len - 1])) : stone_none();
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        return vec->len > 0 ? stone_some(stone_int(vec->data[vec->len - 1])) : stone_none();
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (pv->len == 0) return stone_none();
        size_t _tp = stone_tmp_top;
        StoneVal elem = pv->box_elem(pv->data + (pv->len - 1) * pv->elem_size);
        StoneVal res = stone_retain_val(stone_some(elem));
        stone_tmp_flush(_tp);
        stone_tmp_push_val(res);
        return res;
    }
    if (v.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)v.as.ptr;
        return b->len > 0 ? stone_some(stone_int((int64_t)b->data[b->len - 1])) : stone_none();
    }
    return stone_none();
}

STONE_RT_FN void stone_vec_reverse(StoneVal v) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        for (size_t i = 0; i < vec->len / 2; i++) {
            StoneVal tmp = vec->data[i];
            vec->data[i] = vec->data[vec->len - 1 - i];
            vec->data[vec->len - 1 - i] = tmp;
        }
    } else if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        for (size_t i = 0; i < vec->len / 2; i++) {
            double tmp = vec->data[i];
            vec->data[i] = vec->data[vec->len - 1 - i];
            vec->data[vec->len - 1 - i] = tmp;
        }
    } else if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        for (size_t i = 0; i < vec->len / 2; i++) {
            int64_t tmp = vec->data[i];
            vec->data[i] = vec->data[vec->len - 1 - i];
            vec->data[vec->len - 1 - i] = tmp;
        }
    } else if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (pv->len <= 1) return;
        size_t es = pv->elem_size;
        uint8_t sbuf[256];
        uint8_t *tmp = es <= sizeof(sbuf) ? sbuf : (uint8_t*)malloc(es);
        for (size_t i = 0; i < pv->len / 2; i++) {
            uint8_t *a = pv->data + i * es;
            uint8_t *b = pv->data + (pv->len - 1 - i) * es;
            memcpy(tmp, a, es);
            memcpy(a, b, es);
            memcpy(b, tmp, es);
        }
        if (tmp != sbuf) free(tmp);
    }
}

STONE_RT_FN StoneVal stone_vec_reversed(StoneVal v) {
    StoneVal c = stone_clone(v);
    stone_vec_reverse(c);
    return c;
}

static int stone_qsort_cmp(const void *a, const void *b) {
    return stone_val_cmp(*(const StoneVal*)a, *(const StoneVal*)b);
}

static int stone_qsort_i64_cmp(const void *a, const void *b) {
    int64_t ia = *(const int64_t*)a, ib = *(const int64_t*)b;
    return (ia < ib) ? -1 : (ia > ib ? 1 : 0);
}

static int stone_qsort_f64_cmp(const void *a, const void *b) {
    double da = *(const double*)a, db = *(const double*)b;
    bool na = (isnan(da) != 0), nb = (isnan(db) != 0);
    if (na && nb) return 0;
    if (na) return 1;
    if (nb) return -1;
    return (da < db) ? -1 : (da > db ? 1 : 0);
}

STONE_RT_FN void stone_vec_sort(StoneVal v) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (vec->len > 1) qsort(vec->data, vec->len, sizeof(StoneVal), stone_qsort_cmp);
    } else if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (vec->len > 1) qsort(vec->data, vec->len, sizeof(int64_t), stone_qsort_i64_cmp);
    } else if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (vec->len > 1) qsort(vec->data, vec->len, sizeof(double), stone_qsort_f64_cmp);
    }
}

/* KiCad Enabler: O(N log N) stable iterative bottom-up merge sort (longjmp-safe, zero RC churn, packed Vec aware) */
STONE_RT_FN void stone_vec_sort_by(StoneVal v, StoneVal fn) {
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        size_t n = vec->len;
        if (n <= 1) return;
        size_t _tp_sort = stone_tmp_top;
        StoneVal b1_v = stone_f64vec_with_cap(n);
        StoneVal b2_v = stone_f64vec_with_cap(n);
        double *src = ((StoneF64Vec*)b1_v.as.ptr)->data;
        double *dst = ((StoneF64Vec*)b2_v.as.ptr)->data;
        memcpy(src, vec->data, sizeof(double) * n);
        for (size_t width = 1; width < n; width *= 2) {
            for (size_t left = 0; left < n; left += 2 * width) {
                size_t mid = left + width; if (mid > n) mid = n;
                size_t right = left + 2 * width; if (right > n) right = n;
                size_t i = left, j = mid, k = left;
                while (i < mid && j < right) {
                    stone_gc_maybe_collect();
                    size_t _tp = stone_tmp_top;
                    StoneVal args[2] = { stone_float(src[i]), stone_float(src[j]) };
                    StoneVal cv = stone_closure_call(fn, args, 2);
                    bool take_right = (cv.tag == SV_INT) ? (cv.as.i > 0) : (cv.tag == SV_BOOL ? !cv.as.b : false);
                    stone_tmp_flush(_tp);
                    if (take_right) dst[k++] = src[j++];
                    else dst[k++] = src[i++];
                }
                while (i < mid) dst[k++] = src[i++];
                while (j < right) dst[k++] = src[j++];
            }
            double *tmp_p = src; src = dst; dst = tmp_p;
        }
        memcpy(vec->data, src, sizeof(double) * n);
        stone_tmp_flush(_tp_sort);
        return;
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        size_t n = vec->len;
        if (n <= 1) return;
        size_t _tp_sort = stone_tmp_top;
        StoneVal b1_v = stone_i64vec_with_cap(n);
        StoneVal b2_v = stone_i64vec_with_cap(n);
        int64_t *src = ((StoneI64Vec*)b1_v.as.ptr)->data;
        int64_t *dst = ((StoneI64Vec*)b2_v.as.ptr)->data;
        memcpy(src, vec->data, sizeof(int64_t) * n);
        for (size_t width = 1; width < n; width *= 2) {
            for (size_t left = 0; left < n; left += 2 * width) {
                size_t mid = left + width; if (mid > n) mid = n;
                size_t right = left + 2 * width; if (right > n) right = n;
                size_t i = left, j = mid, k = left;
                while (i < mid && j < right) {
                    stone_gc_maybe_collect();
                    size_t _tp = stone_tmp_top;
                    StoneVal args[2] = { stone_int(src[i]), stone_int(src[j]) };
                    StoneVal cv = stone_closure_call(fn, args, 2);
                    bool take_right = (cv.tag == SV_INT) ? (cv.as.i > 0) : (cv.tag == SV_BOOL ? !cv.as.b : false);
                    stone_tmp_flush(_tp);
                    if (take_right) dst[k++] = src[j++];
                    else dst[k++] = src[i++];
                }
                while (i < mid) dst[k++] = src[i++];
                while (j < right) dst[k++] = src[j++];
            }
            int64_t *tmp_p = src; src = dst; dst = tmp_p;
        }
        memcpy(vec->data, src, sizeof(int64_t) * n);
        stone_tmp_flush(_tp_sort);
        return;
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        size_t n = pv->len;
        if (n <= 1) return;
        size_t es = pv->elem_size;
        size_t _tp_sort = stone_tmp_top;
        StoneVal b1_v = stone_podvec_with_cap(pv->type_name, es, pv->box_elem, pv->unbox_elem, n);
        StoneVal b2_v = stone_podvec_with_cap(pv->type_name, es, pv->box_elem, pv->unbox_elem, n);
        uint8_t *src = ((StonePodVec*)b1_v.as.ptr)->data;
        uint8_t *dst = ((StonePodVec*)b2_v.as.ptr)->data;
        memcpy(src, pv->data, es * n);
        for (size_t width = 1; width < n; width *= 2) {
            for (size_t left = 0; left < n; left += 2 * width) {
                size_t mid = left + width; if (mid > n) mid = n;
                size_t right = left + 2 * width; if (right > n) right = n;
                size_t i = left, j = mid, k = left;
                while (i < mid && j < right) {
                    stone_gc_maybe_collect();
                    size_t _tp = stone_tmp_top;
                    StoneVal args[2] = { pv->box_elem(src + i * es), pv->box_elem(src + j * es) };
                    StoneVal cv = stone_closure_call(fn, args, 2);
                    bool take_right = (cv.tag == SV_INT) ? (cv.as.i > 0) : (cv.tag == SV_BOOL ? !cv.as.b : false);
                    stone_tmp_flush(_tp);
                    if (take_right) { memcpy(dst + k * es, src + j * es, es); k++; j++; }
                    else { memcpy(dst + k * es, src + i * es, es); k++; i++; }
                }
                if (i < mid) { memcpy(dst + k * es, src + i * es, (mid - i) * es); k += (mid - i); }
                if (j < right) { memcpy(dst + k * es, src + j * es, (right - j) * es); }
            }
            uint8_t *tmp_p = src; src = dst; dst = tmp_p;
        }
        memcpy(pv->data, src, es * n);
        stone_tmp_flush(_tp_sort);
        return;
    }
    if (v.tag != SV_VEC) return;
    StoneVec *vec = (StoneVec*)v.as.ptr;
    size_t n = vec->len;
    if (n <= 1) return;
    size_t _tp_sort = stone_tmp_top;
    StoneVal b1_v = stone_vec_with_cap(n);
    StoneVal b2_v = stone_vec_with_cap(n);
    StoneVec *b1 = (StoneVec*)b1_v.as.ptr;
    StoneVec *b2 = (StoneVec*)b2_v.as.ptr;
    /* Keep b1->len == 0 and b2->len == 0 so temporary drop frees work buffers without double-releasing items */
    StoneVal *src = b1->data;
    StoneVal *dst = b2->data;
    memcpy(src, vec->data, sizeof(StoneVal) * n);
    for (size_t width = 1; width < n; width *= 2) {
        for (size_t left = 0; left < n; left += 2 * width) {
            size_t mid = left + width;
            if (mid > n) mid = n;
            size_t right = left + 2 * width;
            if (right > n) right = n;
            size_t i = left, j = mid, k = left;
            while (i < mid && j < right) {
                stone_gc_maybe_collect();
                size_t _tp = stone_tmp_top;
                StoneVal args[2] = { src[i], src[j] };
                StoneVal cv = stone_closure_call(fn, args, 2);
                bool take_right = (cv.tag == SV_INT) ? (cv.as.i > 0) : (cv.tag == SV_BOOL ? !cv.as.b : false);
                stone_tmp_flush(_tp);
                if (take_right) dst[k++] = src[j++];
                else dst[k++] = src[i++];
            }
            while (i < mid) dst[k++] = src[i++];
            while (j < right) dst[k++] = src[j++];
        }
        StoneVal *tmp_p = src;
        src = dst;
        dst = tmp_p;
    }
    memcpy(vec->data, src, sizeof(StoneVal) * n);
    stone_tmp_flush(_tp_sort);
}

STONE_RT_FN void stone_vec_swap(StoneVal v, int64_t a, int64_t b) {
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (a < 0 || b < 0 || (size_t)a >= vec->len || (size_t)b >= vec->len) {
            fprintf(stderr, "Stone bounds error in Vec.swap\n");
            exit(1);
        }
        StoneVal tmp = vec->data[a];
        vec->data[a] = vec->data[b];
        vec->data[b] = tmp;
    } else if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (a < 0 || b < 0 || (size_t)a >= vec->len || (size_t)b >= vec->len) {
            fprintf(stderr, "Stone bounds error in Vec.swap\n");
            exit(1);
        }
        double tmp = vec->data[a];
        vec->data[a] = vec->data[b];
        vec->data[b] = tmp;
    } else if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (a < 0 || b < 0 || (size_t)a >= vec->len || (size_t)b >= vec->len) {
            fprintf(stderr, "Stone bounds error in Vec.swap\n");
            exit(1);
        }
        int64_t tmp = vec->data[a];
        vec->data[a] = vec->data[b];
        vec->data[b] = tmp;
    } else if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (a < 0 || b < 0 || (size_t)a >= pv->len || (size_t)b >= pv->len) {
            fprintf(stderr, "Stone bounds error in Vec.swap\n");
            exit(1);
        }
        if (a == b) return;
        size_t es = pv->elem_size;
        uint8_t sbuf[256];
        uint8_t *tmp = es <= sizeof(sbuf) ? sbuf : (uint8_t*)malloc(es);
        uint8_t *pa = pv->data + (size_t)a * es;
        uint8_t *pb = pv->data + (size_t)b * es;
        memcpy(tmp, pa, es);
        memcpy(pa, pb, es);
        memcpy(pb, tmp, es);
        if (tmp != sbuf) free(tmp);
    }
}

STONE_RT_FN void stone_vec_truncate(StoneVal v, int64_t n) {
    size_t nn = n > 0 ? (size_t)n : 0;
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (nn < vec->len) {
            for (size_t i = nn; i < vec->len; i++) stone_release(vec->data[i]);
            vec->len = nn;
        }
    } else if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (nn < vec->len) vec->len = nn;
    } else if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (nn < vec->len) vec->len = nn;
    } else if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (nn < pv->len) pv->len = nn;
    }
}

STONE_RT_FN void stone_vec_resize(StoneVal v, int64_t n, StoneVal fill) {
    size_t nn = n > 0 ? (size_t)n : 0;
    if (v.tag == SV_VEC) {
        StoneVec *vec = (StoneVec*)v.as.ptr;
        if (nn <= vec->len) {
            for (size_t i = nn; i < vec->len; i++) stone_release(vec->data[i]);
            vec->len = nn;
            return;
        }
        if (nn > vec->cap) {
            size_t old_cap = vec->cap;
            vec->cap = nn;
            vec->data = (StoneVal*)realloc(vec->data, sizeof(StoneVal) * vec->cap);
            stone_gc_adjust_bytes(&vec->hdr, sizeof(StoneVal) * old_cap, sizeof(StoneVal) * vec->cap);
        }
        for (size_t i = vec->len; i < nn; i++) vec->data[i] = stone_retain_val(fill);
        vec->len = nn;
    } else if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        if (nn <= vec->len) { vec->len = nn; return; }
        if (nn > vec->cap) {
            size_t old_cap = vec->cap;
            vec->cap = nn;
            vec->data = (double*)realloc(vec->data, sizeof(double) * vec->cap);
            stone_gc_adjust_bytes(&vec->hdr, sizeof(double) * old_cap, sizeof(double) * vec->cap);
        }
        double fv = stone_as_f64(fill);
        for (size_t i = vec->len; i < nn; i++) vec->data[i] = fv;
        vec->len = nn;
    } else if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        if (nn <= vec->len) { vec->len = nn; return; }
        if (nn > vec->cap) {
            size_t old_cap = vec->cap;
            vec->cap = nn;
            vec->data = (int64_t*)realloc(vec->data, sizeof(int64_t) * vec->cap);
            stone_gc_adjust_bytes(&vec->hdr, sizeof(int64_t) * old_cap, sizeof(int64_t) * vec->cap);
        }
        int64_t iv = stone_as_i64(fill);
        for (size_t i = vec->len; i < nn; i++) vec->data[i] = iv;
        vec->len = nn;
    } else if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        if (nn <= pv->len) { pv->len = nn; return; }
        if (nn > pv->cap) {
            size_t old_cap = pv->cap;
            pv->cap = nn;
            pv->data = (uint8_t*)realloc(pv->data, pv->elem_size * pv->cap);
            stone_gc_adjust_bytes(&pv->hdr, pv->elem_size * old_cap, pv->elem_size * pv->cap);
        }
        size_t es = pv->elem_size;
        uint8_t sbuf[256];
        uint8_t *fbuf = es <= sizeof(sbuf) ? sbuf : (uint8_t*)malloc(es);
        pv->unbox_elem(fill, fbuf);
        for (size_t i = pv->len; i < nn; i++) memcpy(pv->data + i * es, fbuf, es);
        if (fbuf != sbuf) free(fbuf);
        pv->len = nn;
    }
}

STONE_RT_FN StoneVal stone_vec_sum(StoneVal v) {
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        double fsum = 0.0;
        for (size_t i = 0; i < vec->len; i++) fsum += vec->data[i];
        return stone_float(fsum);
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        int64_t isum = 0;
        for (size_t i = 0; i < vec->len; i++) isum = (int64_t)((uint64_t)isum + (uint64_t)vec->data[i]);
        return stone_int(isum);
    }
    if (v.tag != SV_VEC) return stone_int(0);
    StoneVec *vec = (StoneVec*)v.as.ptr;
    bool is_f = false;
    bool is_u = false;
    int64_t isum = 0;
    uint64_t usum = 0;
    double fsum = 0.0;
    for (size_t i = 0; i < vec->len; i++) {
        if (vec->data[i].tag == SV_FLOAT) { is_f = true; fsum += vec->data[i].as.f; }
        else if (vec->data[i].tag == SV_UINT) { is_u = true; usum += vec->data[i].as.u; isum = (int64_t)((uint64_t)isum + vec->data[i].as.u); fsum += (double)vec->data[i].as.u; }
        else if (vec->data[i].tag == SV_INT) { isum = (int64_t)((uint64_t)isum + (uint64_t)vec->data[i].as.i); usum += (uint64_t)vec->data[i].as.i; fsum += (double)vec->data[i].as.i; }
    }
    if (is_f) return stone_float(fsum);
    if (is_u) return stone_uint(usum);
    return stone_int(isum);
}

static inline double stone_f64vec_sum(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_F64VEC)) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        double s = 0.0;
        for (size_t i = 0; i < vec->len; i++) s += vec->data[i];
        return s;
    }
    return stone_as_f64(stone_vec_sum(v));
}

static inline int64_t stone_i64vec_sum(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_I64VEC)) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        int64_t s = 0;
        for (size_t i = 0; i < vec->len; i++) s = (int64_t)((uint64_t)s + (uint64_t)vec->data[i]);
        return s;
    }
    return stone_as_i64(stone_vec_sum(v));
}

STONE_RT_FN StoneVal stone_vec_join(StoneVal v, StoneVal sep) {
    if (!stone_is_any_vec(v.tag)) return stone_str("", 0);
    size_t n = stone_any_vec_len(v);
    if (n == 0) return stone_str("", 0);
    size_t _tp = stone_tmp_top;
    StoneStr *sp = stone_val_to_str(sep);
    StoneStr **parts = (StoneStr**)malloc(sizeof(StoneStr*) * n);
    size_t total = sp->len * (n - 1);
    for (size_t i = 0; i < n; i++) {
        parts[i] = stone_val_to_str(stone_any_vec_get_val(v, i));
        total += parts[i]->len;
    }
    StoneStr *r = stone_str_alloc(total + 1);
    r->len = total;
    size_t pos = 0;
    for (size_t i = 0; i < n; i++) {
        if (i > 0 && sp->len > 0) {
            memcpy(r->data + pos, sp->data, sp->len);
            pos += sp->len;
        }
        if (parts[i]->len > 0) {
            memcpy(r->data + pos, parts[i]->data, parts[i]->len);
            pos += parts[i]->len;
        }
    }
    r->data[total] = '\0';
    free(parts);
    stone_retain_obj(&r->hdr);
    stone_tmp_flush(_tp);
    stone_tmp_push_obj(&r->hdr);
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

STONE_RT_FN StoneVal stone_vec_map(StoneVal v, StoneVal fn) {
    StoneVal out = stone_vec_new();
    if (!stone_is_any_vec(v.tag)) return out;
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_any_vec_get_val(v, i);
        StoneVal mapped = stone_closure_call(fn, &arg, 1);
        stone_vec_push(out, mapped);
        stone_tmp_flush(_tp);
    }
    return out;
}

STONE_RT_FN StoneVal stone_map_method(StoneVal v, StoneVal fn) {
    if (v.tag == SV_ENUM) {
        StoneEnum *en = (StoneEnum*)v.as.ptr;
        if (strcmp(en->variant_name, "Some") == 0) {
            size_t _tp = stone_tmp_top;
            StoneVal arg = en->arg_count > 0 ? en->args[0] : stone_unit();
            StoneVal mapped = stone_closure_call(fn, &arg, 1);
            StoneVal res = stone_retain_val(stone_some(mapped));
            stone_tmp_flush(_tp);
            stone_tmp_push_val(res);
            return res;
        }
        if (strcmp(en->variant_name, "Ok") == 0) {
            size_t _tp = stone_tmp_top;
            StoneVal arg = en->arg_count > 0 ? en->args[0] : stone_unit();
            StoneVal mapped = stone_closure_call(fn, &arg, 1);
            StoneVal res = stone_retain_val(stone_ok(mapped));
            stone_tmp_flush(_tp);
            stone_tmp_push_val(res);
            return res;
        }
        return v;
    }
    return stone_vec_map(v, fn);
}

STONE_RT_FN StoneVal stone_vec_filter(StoneVal v, StoneVal fn) {
    if (v.tag == SV_F64VEC) {
        StoneVal out = stone_f64vec_new();
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        for (size_t i = 0; i < vec->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = stone_float(vec->data[i]);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_f64vec_push(out, vec->data[i]);
        }
        return out;
    }
    if (v.tag == SV_I64VEC) {
        StoneVal out = stone_i64vec_new();
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        for (size_t i = 0; i < vec->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = stone_int(vec->data[i]);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_i64vec_push(out, vec->data[i]);
        }
        return out;
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        StoneVal out = stone_podvec_new(pv->type_name, pv->elem_size, pv->box_elem, pv->unbox_elem);
        for (size_t i = 0; i < pv->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = pv->box_elem(pv->data + i * pv->elem_size);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_podvec_push_raw(out, pv->data + i * pv->elem_size);
        }
        return out;
    }
    StoneVal out = stone_vec_new();
    if (v.tag != SV_VEC) return out;
    StoneVec *vec = (StoneVec*)v.as.ptr;
    for (size_t i = 0; i < vec->len; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = vec->data[i];
        bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
        stone_tmp_flush(_tp);
        if (keep) {
            stone_vec_push(out, arg);
        }
    }
    return out;
}

STONE_RT_FN StoneVal stone_vec_fold(StoneVal v, StoneVal init, StoneVal fn) {
    if (!stone_is_any_vec(v.tag)) return init;
    size_t _sc = stone_scope_top;
    StoneVal acc = stone_retain_val(init);
    STONE_SCOPE(acc);
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal args[2] = { acc, stone_any_vec_get_val(v, i) };
        StoneVal next = stone_closure_call(fn, args, 2);
        stone_assign(&acc, next);
        stone_tmp_flush(_tp);
    }
    StoneVal out = stone_retain_val(acc);
    stone_scope_drop(_sc);
    stone_tmp_push_val(out);
    return out;
}

STONE_RT_FN void stone_vec_for_each(StoneVal v, StoneVal fn) {
    if (!stone_is_any_vec(v.tag)) return;
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_any_vec_get_val(v, i);
        (void)stone_closure_call(fn, &arg, 1);
        stone_tmp_flush(_tp);
    }
}

STONE_RT_FN bool stone_vec_any(StoneVal v, StoneVal fn) {
    if (!stone_is_any_vec(v.tag)) return false;
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_any_vec_get_val(v, i);
        bool hit = stone_as_bool(stone_closure_call(fn, &arg, 1));
        stone_tmp_flush(_tp);
        if (hit) return true;
    }
    return false;
}

STONE_RT_FN bool stone_vec_all(StoneVal v, StoneVal fn) {
    if (!stone_is_any_vec(v.tag)) return true;
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_any_vec_get_val(v, i);
        bool ok = stone_as_bool(stone_closure_call(fn, &arg, 1));
        stone_tmp_flush(_tp);
        if (!ok) return false;
    }
    return true;
}

/* BE-P1-6: longjmp-safe Vec.retain (never leaves half-released/duplicated slots in vec on fail) */
STONE_RT_FN void stone_vec_retain(StoneVal v, StoneVal fn) {
    if (v.tag == SV_F64VEC) {
        StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
        size_t _tp_ret = stone_tmp_top;
        StoneVal kept_v = stone_f64vec_with_cap(vec->len);
        for (size_t i = 0; i < vec->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = stone_float(vec->data[i]);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_f64vec_push(kept_v, vec->data[i]);
        }
        StoneF64Vec *kept = (StoneF64Vec*)kept_v.as.ptr;
        double *old_data = vec->data; size_t old_len = vec->len; size_t old_cap = vec->cap;
        vec->data = kept->data; vec->len = kept->len; vec->cap = kept->cap;
        kept->data = old_data; kept->len = old_len; kept->cap = old_cap;
        stone_gc_adjust_bytes(&vec->hdr, sizeof(double) * old_cap, sizeof(double) * vec->cap);
        stone_gc_adjust_bytes(&kept->hdr, sizeof(double) * vec->cap, sizeof(double) * old_cap);
        stone_tmp_flush(_tp_ret);
        return;
    }
    if (v.tag == SV_I64VEC) {
        StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
        size_t _tp_ret = stone_tmp_top;
        StoneVal kept_v = stone_i64vec_with_cap(vec->len);
        for (size_t i = 0; i < vec->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = stone_int(vec->data[i]);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_i64vec_push(kept_v, vec->data[i]);
        }
        StoneI64Vec *kept = (StoneI64Vec*)kept_v.as.ptr;
        int64_t *old_data = vec->data; size_t old_len = vec->len; size_t old_cap = vec->cap;
        vec->data = kept->data; vec->len = kept->len; vec->cap = kept->cap;
        kept->data = old_data; kept->len = old_len; kept->cap = old_cap;
        stone_gc_adjust_bytes(&vec->hdr, sizeof(int64_t) * old_cap, sizeof(int64_t) * vec->cap);
        stone_gc_adjust_bytes(&kept->hdr, sizeof(int64_t) * vec->cap, sizeof(int64_t) * old_cap);
        stone_tmp_flush(_tp_ret);
        return;
    }
    if (v.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)v.as.ptr;
        size_t _tp_ret = stone_tmp_top;
        StoneVal kept_v = stone_podvec_with_cap(pv->type_name, pv->elem_size, pv->box_elem, pv->unbox_elem, pv->len);
        for (size_t i = 0; i < pv->len; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal arg = pv->box_elem(pv->data + i * pv->elem_size);
            bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
            stone_tmp_flush(_tp);
            if (keep) stone_podvec_push_raw(kept_v, pv->data + i * pv->elem_size);
        }
        StonePodVec *kept = (StonePodVec*)kept_v.as.ptr;
        uint8_t *old_data = pv->data; size_t old_len = pv->len; size_t old_cap = pv->cap;
        pv->data = kept->data; pv->len = kept->len; pv->cap = kept->cap;
        kept->data = old_data; kept->len = old_len; kept->cap = old_cap;
        stone_gc_adjust_bytes(&pv->hdr, pv->elem_size * old_cap, pv->elem_size * pv->cap);
        stone_gc_adjust_bytes(&kept->hdr, pv->elem_size * pv->cap, pv->elem_size * old_cap);
        stone_tmp_flush(_tp_ret);
        return;
    }
    if (v.tag != SV_VEC) return;
    StoneVec *vec = (StoneVec*)v.as.ptr;
    size_t _tp_ret = stone_tmp_top;
    StoneVal kept_v = stone_vec_with_cap(vec->len);
    for (size_t i = 0; i < vec->len; i++) {
        stone_gc_maybe_collect();
        size_t _tp = stone_tmp_top;
        StoneVal arg = vec->data[i];
        bool keep = stone_as_bool(stone_closure_call(fn, &arg, 1));
        stone_tmp_flush(_tp);
        if (keep) {
            stone_vec_push(kept_v, arg);
        }
    }
    StoneVec *kept = (StoneVec*)kept_v.as.ptr;
    StoneVal *old_data = vec->data;
    size_t old_len = vec->len;
    size_t old_cap = vec->cap;
    vec->data = kept->data;
    vec->len = kept->len;
    vec->cap = kept->cap;
    kept->data = old_data;
    kept->len = old_len;
    kept->cap = old_cap;
    stone_gc_adjust_bytes(&vec->hdr, sizeof(StoneVal) * old_cap, sizeof(StoneVal) * vec->cap);
    stone_gc_adjust_bytes(&kept->hdr, sizeof(StoneVal) * vec->cap, sizeof(StoneVal) * old_cap);
    stone_tmp_flush(_tp_ret);
}

STONE_RT_FN StoneVal stone_vec_enumerate(StoneVal v) {
    StoneVal out = stone_vec_new();
    if (!stone_is_any_vec(v.tag)) return out;
    size_t n = stone_any_vec_len(v);
    for (size_t i = 0; i < n; i++) {
        size_t _tp = stone_tmp_top;
        StoneVal pair[2] = { stone_int((int64_t)i), stone_any_vec_get_val(v, i) };
        stone_vec_push(out, stone_tuple(pair, 2));
        stone_tmp_flush(_tp);
    }
    return out;
}

STONE_RT_FN StoneVal stone_vec_zip(StoneVal a, StoneVal b) {
    StoneVal out = stone_vec_new();
    if (!stone_is_any_vec(a.tag) || !stone_is_any_vec(b.tag)) return out;
    size_t na = stone_any_vec_len(a), nb = stone_any_vec_len(b);
    size_t n = na < nb ? na : nb;
    for (size_t i = 0; i < n; i++) {
        size_t _tp = stone_tmp_top;
        StoneVal pair[2] = { stone_any_vec_get_val(a, i), stone_any_vec_get_val(b, i) };
        stone_vec_push(out, stone_tuple(pair, 2));
        stone_tmp_flush(_tp);
    }
    return out;
}

static StoneBytes *stone_bytes_alloc(size_t cap, bool zeroed) {
    if (cap < 1) cap = 1;
    StoneBytes *b = (StoneBytes*)malloc(sizeof(StoneBytes));
    b->len = 0;
    b->cap = cap;
    b->data = zeroed ? (uint8_t*)calloc(cap, 1) : (uint8_t*)malloc(cap);
    b->is_mmap = false;
    stone_gc_register(&b->hdr, GC_BYTES, sizeof(StoneBytes) + cap);
    return b;
}

STONE_RT_FN void stone_bytes_grow(StoneBytes *b, size_t new_cap) {
    size_t old_cap = b->cap;
#ifdef _WIN32
    b->data = (uint8_t*)realloc(b->data, new_cap);
#elif defined(__wasm__)
    b->data = (uint8_t*)realloc(b->data, new_cap);
#else
    if (b->is_mmap) {
        uint8_t *nb = (uint8_t*)malloc(new_cap);
        if (b->len > 0) memcpy(nb, b->data, b->len);
        if (b->data && b->cap > 0) munmap(b->data, b->cap);
        b->data = nb;
        b->is_mmap = false;
    } else {
        b->data = (uint8_t*)realloc(b->data, new_cap);
    }
#endif
    b->cap = new_cap;
    stone_gc_adjust_bytes(&b->hdr, old_cap, b->cap);
}

STONE_RT_FN StoneVal stone_bytes_new(void) {
    StoneBytes *b = stone_bytes_alloc(16, false);
    StoneVal v;
    v.tag = SV_BYTES;
    v.as.ptr = b;
    return v;
}

STONE_RT_FN StoneVal stone_bytes_zeros(int64_t n) {
    size_t len = n > 0 ? (size_t)n : 0;
    StoneBytes *b = stone_bytes_alloc(len > 0 ? len : 16, true);
    b->len = len;
    StoneVal v; v.tag = SV_BYTES; v.as.ptr = b;
    return v;
}

STONE_RT_FN StoneVal stone_bytes_from_array(StoneVal arr) {
    StoneVal out = stone_bytes_new();
    if (!stone_is_any_vec(arr.tag)) return out;
    size_t n = stone_any_vec_len(arr);
    StoneBytes *b = (StoneBytes*)out.as.ptr;
    if (n > b->cap) {
        size_t old_cap = b->cap;
        b->cap = n;
        b->data = (uint8_t*)realloc(b->data, b->cap);
        stone_gc_adjust_bytes(&b->hdr, old_cap, b->cap);
    }
    if (arr.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)arr.as.ptr;
        for (size_t i = 0; i < n; i++) b->data[i] = (uint8_t)(v->data[i] & 0xff);
    } else if (arr.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)arr.as.ptr;
        for (size_t i = 0; i < n; i++) b->data[i] = (uint8_t)(stone_f64_to_i64(v->data[i]) & 0xff);
    } else if (arr.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)arr.as.ptr;
        for (size_t i = 0; i < n; i++) b->data[i] = (uint8_t)(stone_as_i64(v->data[i]) & 0xff);
    }
    b->len = n;
    return out;
}

static inline void stone_bytes_push(StoneVal v, uint8_t byte) {
    StoneBytes *b = (StoneBytes*)v.as.ptr;
    if (b->len >= b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 16;
        stone_bytes_grow(b, nc);
    }
    b->data[b->len++] = byte;
}

STONE_RT_FN void stone_bytes_push_u16_le(StoneVal v, int64_t x) {
    if (v.tag != SV_BYTES) return;
    uint16_t u = (uint16_t)x;
    stone_bytes_push(v, (uint8_t)(u & 0xff));
    stone_bytes_push(v, (uint8_t)((u >> 8) & 0xff));
}

STONE_RT_FN void stone_bytes_push_u32_le(StoneVal v, int64_t x) {
    if (v.tag != SV_BYTES) return;
    uint32_t u = (uint32_t)x;
    stone_bytes_push(v, (uint8_t)(u & 0xff));
    stone_bytes_push(v, (uint8_t)((u >> 8) & 0xff));
    stone_bytes_push(v, (uint8_t)((u >> 16) & 0xff));
    stone_bytes_push(v, (uint8_t)((u >> 24) & 0xff));
}

STONE_RT_FN void stone_bytes_fill(StoneVal v, int64_t val) {
    if (v.tag != SV_BYTES) return;
    StoneBytes *b = (StoneBytes*)v.as.ptr;
    memset(b->data, (uint8_t)(val & 0xff), b->len);
}

STONE_RT_FN StoneVal stone_bytes_to_utf8(StoneVal v) {
    if (v.tag != SV_BYTES) return stone_ok(stone_val_to_str_val(v));
    StoneBytes *b = (StoneBytes*)v.as.ptr;
    return stone_ok(stone_str((const char*)b->data, b->len));
}

STONE_RT_FN StoneVal stone_str_to_bytes(StoneVal s_val) {
    StoneStr *s = stone_val_to_str(s_val);
    StoneBytes *b = stone_bytes_alloc(s->len > 0 ? s->len : 1, false);
    b->len = s->len;
    if (s->len > 0) memcpy(b->data, s->data, s->len);
    StoneVal out;
    out.tag = SV_BYTES;
    out.as.ptr = b;
    return out;
}

static inline bool stone_bytes_extract_raw(StoneVal v, const uint8_t **out_data, size_t *out_len) {
    if (v.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)v.as.ptr;
        *out_data = b->data;
        *out_len = b->len;
        return true;
    }
    if (v.tag == SV_STR) {
        StoneStr *s = (StoneStr*)v.as.ptr;
        *out_data = (const uint8_t*)s->data;
        *out_len = s->len;
        return true;
    }
    return false;
}

static inline uint8_t stone_byte_freq_rank(uint8_t c) {
    /* Lower rank = rarer byte in ASCII/log/source text (preferred memchr anchor). */
    static const uint8_t tbl[256] = {
        /* 0x00..0x0f */ 1,1,1,1,1,1,1,1, 1,120,230,1,1,120,1,1,
        /* 0x10..0x1f */ 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
        /* 0x20..0x2f */ 255,8,60,10,8,12,10,20, 35,35,14,18,140,210,170,130,
        /* 0x30..0x3f */ 220,220,215,205,200,200,195,195, 195,195,205,30,18,210,18,12,
        /* 0x40..0x4f */ 10,52,22,16,32,58,24,22, 18,56,8,12,34,26,50,54,
        /* 0x50..0x5f */ 24,4,52,48,62,15,10,36, 6,14,40,20,12,20,5,6,
        /* 0x60..0x6f */ 5,180,55,95,110,210,65,75, 115,175,18,35,140,105,170,180,
        /* 0x70..0x7f */ 80,10,165,175,190,100,45,60, 22,70,15,40,12,40,4,1,
        /* 0x80..0xff */
        1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1
    };
    return tbl[c];
}

STONE_RT_FN int64_t stone_bytes_find_from(StoneVal hay_v, StoneVal pat_v, int64_t start) {
    const uint8_t *h = NULL, *p = NULL;
    size_t hlen = 0, plen = 0;
    if (!stone_bytes_extract_raw(hay_v, &h, &hlen) || !stone_bytes_extract_raw(pat_v, &p, &plen)) {
        return -1LL;
    }
    size_t s = start > 0 ? (size_t)start : 0;
    if (s > hlen) return -1LL;
    if (plen == 0) return (int64_t)s;
    if (plen > hlen - s) return -1LL;
    if (plen == 1) {
        const uint8_t *hit = (const uint8_t*)memchr(h + s, p[0], hlen - s);
        return hit ? (int64_t)(hit - h) : -1LL;
    }
    size_t rare_idx = 0;
    uint8_t best_rank = stone_byte_freq_rank(p[0]);
    for (size_t i = 1; i < plen; i++) {
        uint8_t r = stone_byte_freq_rank(p[i]);
        if (r < best_rank) {
            best_rank = r;
            rare_idx = i;
        }
    }
    size_t alt_idx = (rare_idx == 0) ? (plen - 1) : 0;
    uint8_t rare_b = p[rare_idx];
    uint8_t alt_b = p[alt_idx];
    const uint8_t *cur = h + s + rare_idx;
    const uint8_t *limit = h + hlen - plen + rare_idx + 1;
    while (cur < limit) {
        const uint8_t *hit = (const uint8_t*)memchr(cur, rare_b, (size_t)(limit - cur));
        if (!hit) return -1LL;
        const uint8_t *cand = hit - rare_idx;
        if (cand[alt_idx] == alt_b && memcmp(cand, p, plen) == 0) {
            return (int64_t)(cand - h);
        }
        cur = hit + 1;
    }
    return -1LL;
}

STONE_RT_FN int64_t stone_bytes_count_lines_containing(StoneVal hay_v, StoneVal pat_v) {
    const uint8_t *h = NULL, *p = NULL;
    size_t hlen = 0, plen = 0;
    if (!stone_bytes_extract_raw(hay_v, &h, &hlen) || !stone_bytes_extract_raw(pat_v, &p, &plen)) {
        return 0LL;
    }
    if (plen == 0 || plen > hlen) return 0LL;
    const uint8_t *end = h + hlen;
    int64_t matches = 0;
    if (plen == 1) {
        uint8_t b0 = p[0];
        const uint8_t *cur = h;
        while (cur < end) {
            const uint8_t *hit = (const uint8_t*)memchr(cur, b0, (size_t)(end - cur));
            if (!hit) break;
            matches += 1;
            const uint8_t *after = hit + 1;
            if (after >= end) break;
            const uint8_t *nl = (const uint8_t*)memchr(after, '\n', (size_t)(end - after));
            if (!nl) break;
            cur = nl + 1;
        }
        return matches;
    }
    size_t rare_idx = 0;
    uint8_t best_rank = stone_byte_freq_rank(p[0]);
    for (size_t i = 1; i < plen; i++) {
        uint8_t r = stone_byte_freq_rank(p[i]);
        if (r < best_rank) {
            best_rank = r;
            rare_idx = i;
        }
    }
    size_t alt_idx = (rare_idx == 0) ? (plen - 1) : 0;
    uint8_t rare_b = p[rare_idx];
    uint8_t alt_b = p[alt_idx];
    const uint8_t *cur = h + rare_idx;
    const uint8_t *limit = end - plen + rare_idx + 1;
    while (cur < limit) {
        const uint8_t *hit = (const uint8_t*)memchr(cur, rare_b, (size_t)(limit - cur));
        if (!hit) break;
        const uint8_t *cand = hit - rare_idx;
        if (cand[alt_idx] == alt_b && memcmp(cand, p, plen) == 0) {
            matches += 1;
            const uint8_t *after = cand + plen;
            if (after >= end) break;
            const uint8_t *nl = (const uint8_t*)memchr(after, '\n', (size_t)(end - after));
            if (!nl) break;
            const uint8_t *next_line = nl + 1;
            if ((size_t)(end - next_line) < plen) break;
            cur = next_line + rare_idx;
        } else {
            cur = hit + 1;
        }
    }
    return matches;
}

/* === Real Keyed SipHash-1-3 for StoneMap / StoneSet === */
#define STONE_ROTL64(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define STONE_SIPROUND do { \
    v0 += v1; v1 = STONE_ROTL64(v1, 13); v1 ^= v0; v0 = STONE_ROTL64(v0, 32); \
    v2 += v3; v3 = STONE_ROTL64(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = STONE_ROTL64(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = STONE_ROTL64(v1, 17); v1 ^= v2; v2 = STONE_ROTL64(v2, 32); \
} while (0)

static uint64_t stone_siphash13(uint64_t k0, uint64_t k1, const uint8_t *in, size_t inlen) {
    uint64_t v0 = 0x736f6d6570736575ULL ^ k0;
    uint64_t v1 = 0x646f72616e646f6dULL ^ k1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ k0;
    uint64_t v3 = 0x7465646279746573ULL ^ k1;
    size_t left = inlen & 7;
    const uint8_t *end = in + inlen - left;
    for (; in != end; in += 8) {
        uint64_t m = ((uint64_t)in[0])
                   | ((uint64_t)in[1] << 8)
                   | ((uint64_t)in[2] << 16)
                   | ((uint64_t)in[3] << 24)
                   | ((uint64_t)in[4] << 32)
                   | ((uint64_t)in[5] << 40)
                   | ((uint64_t)in[6] << 48)
                   | ((uint64_t)in[7] << 56);
        v3 ^= m;
        STONE_SIPROUND;
        v0 ^= m;
    }
    uint64_t b = ((uint64_t)inlen & 0xffULL) << 56;
    switch (left) {
        case 7: b |= ((uint64_t)in[6]) << 48; /* fallthrough */
        case 6: b |= ((uint64_t)in[5]) << 40; /* fallthrough */
        case 5: b |= ((uint64_t)in[4]) << 32; /* fallthrough */
        case 4: b |= ((uint64_t)in[3]) << 24; /* fallthrough */
        case 3: b |= ((uint64_t)in[2]) << 16; /* fallthrough */
        case 2: b |= ((uint64_t)in[1]) << 8;  /* fallthrough */
        case 1: b |= ((uint64_t)in[0]);       /* fallthrough */
        case 0: break;
    }
    v3 ^= b;
    STONE_SIPROUND;
    v0 ^= b;
    v2 ^= 0xff;
    STONE_SIPROUND;
    STONE_SIPROUND;
    STONE_SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

static inline uint64_t stone_hash_mix(uint64_t acc, uint64_t x) {
    acc ^= x + 0x9e3779b97f4a7c15ULL + (acc << 6) + (acc >> 2);
    acc = (acc ^ (acc >> 30)) * 0xbf58476d1ce4e5b9ULL;
    acc = (acc ^ (acc >> 27)) * 0x94d049bb133111ebULL;
    return acc ^ (acc >> 31);
}

/* BE-P1-5: Allocation-free iterative structural hashing for Tuple/Vec/PackedVec/Struct/Enum/Map/Set */
STONE_RT_FN uint64_t stone_val_hash(uint64_t k0, uint64_t k1, StoneVal root) {
    switch (root.tag) {
        case SV_STR: {
            StoneStr *s = (StoneStr*)root.as.ptr;
            return stone_siphash13(k0, k1, (const uint8_t*)s->data, s->len);
        }
        case SV_BYTES: {
            StoneBytes *b = (StoneBytes*)root.as.ptr;
            return stone_siphash13(k0, k1, b->data, b->len);
        }
        case SV_INT:
        case SV_CHAR: {
            uint64_t x = (uint64_t)root.as.i;
            return stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x));
        }
        case SV_UINT: {
            uint64_t x = root.as.u;
            return stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x));
        }
        case SV_FLOAT: {
            double f = (root.as.f == 0.0) ? 0.0 : root.as.f;
            uint64_t x = 0;
            memcpy(&x, &f, sizeof(x));
            return stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x));
        }
        case SV_BOOL: {
            uint8_t b = root.as.b ? 1 : 0;
            return stone_siphash13(k0, k1, &b, 1);
        }
        case SV_UNIT: {
            uint8_t z = 0;
            return stone_siphash13(k0, k1, &z, 1);
        }
        default:
            break;
    }

    StoneVal sbuf[64];
    StoneVal *stk = sbuf;
    size_t cap = 64;
    size_t sp = 0;
    stk[sp++] = root;
    uint8_t root_tag = stone_is_any_vec(root.tag) ? (uint8_t)SV_VEC : root.tag;
    uint64_t acc = stone_siphash13(k0, k1, &root_tag, 1);

    while (sp > 0) {
        StoneVal v = stk[--sp];
        switch (v.tag) {
            case SV_STR: {
                StoneStr *s = (StoneStr*)v.as.ptr;
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)s->data, s->len));
                break;
            }
            case SV_BYTES: {
                StoneBytes *b = (StoneBytes*)v.as.ptr;
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, b->data, b->len));
                break;
            }
            case SV_INT:
            case SV_CHAR: {
                uint64_t x = (uint64_t)v.as.i;
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x)));
                break;
            }
            case SV_UINT: {
                uint64_t x = v.as.u;
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x)));
                break;
            }
            case SV_FLOAT: {
                double f = (v.as.f == 0.0) ? 0.0 : v.as.f;
                uint64_t x = 0;
                memcpy(&x, &f, sizeof(x));
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x)));
                break;
            }
            case SV_BOOL: {
                uint8_t b = v.as.b ? 1 : 0;
                acc = stone_hash_mix(acc, stone_siphash13(k0, k1, &b, 1));
                break;
            }
            case SV_UNIT:
                acc = stone_hash_mix(acc, 0x517cc1b727220a95ULL);
                break;
            case SV_TUPLE: {
                StoneTuple *tp = (StoneTuple*)v.as.ptr;
                acc = stone_hash_mix(acc, ((uint64_t)SV_TUPLE << 56) ^ (uint64_t)tp->len);
                if (sp + tp->len > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + tp->len) ncap *= 2;
                    StoneVal *ns = (StoneVal*)malloc(sizeof(StoneVal) * ncap);
                    memcpy(ns, stk, sizeof(StoneVal) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = tp->len; i > 0; i--) stk[sp++] = tp->items[i - 1];
                break;
            }
            case SV_VEC: {
                StoneVec *vec = (StoneVec*)v.as.ptr;
                acc = stone_hash_mix(acc, ((uint64_t)SV_VEC << 56) ^ (uint64_t)vec->len);
                if (sp + vec->len > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + vec->len) ncap *= 2;
                    StoneVal *ns = (StoneVal*)malloc(sizeof(StoneVal) * ncap);
                    memcpy(ns, stk, sizeof(StoneVal) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = vec->len; i > 0; i--) stk[sp++] = vec->data[i - 1];
                break;
            }
            case SV_I64VEC: {
                StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
                acc = stone_hash_mix(acc, ((uint64_t)SV_VEC << 56) ^ (uint64_t)vec->len);
                for (size_t i = 0; i < vec->len; i++) {
                    uint64_t x = (uint64_t)vec->data[i];
                    acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x)));
                }
                break;
            }
            case SV_F64VEC: {
                StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
                acc = stone_hash_mix(acc, ((uint64_t)SV_VEC << 56) ^ (uint64_t)vec->len);
                for (size_t i = 0; i < vec->len; i++) {
                    double f = (vec->data[i] == 0.0) ? 0.0 : vec->data[i];
                    uint64_t x = 0;
                    memcpy(&x, &f, sizeof(x));
                    acc = stone_hash_mix(acc, stone_siphash13(k0, k1, (const uint8_t*)&x, sizeof(x)));
                }
                break;
            }
            case SV_PODVEC: {
                StonePodVec *pv = (StonePodVec*)v.as.ptr;
                acc = stone_hash_mix(acc, ((uint64_t)SV_VEC << 56) ^ (uint64_t)pv->len);
                for (size_t i = 0; i < pv->len; i++) {
                    size_t _tp = stone_tmp_top;
                    StoneVal ev = pv->box_elem(pv->data + i * pv->elem_size);
                    acc = stone_hash_mix(acc, stone_val_hash(k0, k1, ev));
                    stone_tmp_flush(_tp);
                }
                break;
            }
            case SV_STRUCT: {
                StoneStruct *st = (StoneStruct*)v.as.ptr;
                uint64_t th = stone_siphash13(k0, k1, (const uint8_t*)st->type_name, strlen(st->type_name));
                acc = stone_hash_mix(acc, th ^ (uint64_t)st->field_count);
                if (sp + st->field_count > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + st->field_count) ncap *= 2;
                    StoneVal *ns = (StoneVal*)malloc(sizeof(StoneVal) * ncap);
                    memcpy(ns, stk, sizeof(StoneVal) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = st->field_count; i > 0; i--) stk[sp++] = st->fields[i - 1];
                break;
            }
            case SV_ENUM: {
                StoneEnum *en = (StoneEnum*)v.as.ptr;
                uint64_t vh = stone_siphash13(k0, k1, (const uint8_t*)en->variant_name, strlen(en->variant_name));
                acc = stone_hash_mix(acc, vh ^ (uint64_t)en->arg_count);
                if (sp + en->arg_count > cap) {
                    size_t ncap = cap * 2;
                    while (ncap < sp + en->arg_count) ncap *= 2;
                    StoneVal *ns = (StoneVal*)malloc(sizeof(StoneVal) * ncap);
                    memcpy(ns, stk, sizeof(StoneVal) * sp);
                    if (stk != sbuf) free(stk);
                    stk = ns;
                    cap = ncap;
                }
                for (size_t i = en->arg_count; i > 0; i--) stk[sp++] = en->args[i - 1];
                break;
            }
            case SV_MAP: {
                StoneMap *m = (StoneMap*)v.as.ptr;
                uint64_t mh = 0;
                for (size_t i = 0; i < m->item_len; i++) {
                    if (!m->items[i].alive) continue;
                    uint64_t kh = stone_val_hash(k0, k1, m->items[i].key);
                    uint64_t vh = stone_val_hash(k0 ^ 0x5a5a5a5a5a5a5a5aULL, k1, m->items[i].val);
                    mh ^= stone_hash_mix(kh, vh);
                }
                acc = stone_hash_mix(acc, mh ^ (uint64_t)m->len);
                break;
            }
            case SV_SET: {
                StoneMap *m = (StoneMap*)v.as.ptr;
                uint64_t sh = 0;
                for (size_t i = 0; i < m->item_len; i++) {
                    if (!m->items[i].alive) continue;
                    sh ^= stone_val_hash(k0, k1, m->items[i].key);
                }
                acc = stone_hash_mix(acc, sh ^ (uint64_t)m->len);
                break;
            }
            case SV_RANGE: {
                StoneRange *r = (StoneRange*)v.as.ptr;
                acc = stone_hash_mix(acc, (uint64_t)r->start);
                acc = stone_hash_mix(acc, (uint64_t)r->end ^ (r->inclusive ? 1ULL : 0ULL));
                break;
            }
            default: {
                uintptr_t p = (uintptr_t)v.as.ptr;
                acc = stone_hash_mix(acc, (uint64_t)p);
                break;
            }
        }
    }
    if (stk != sbuf) free(stk);
    return acc;
}

static uint64_t stone_seed_counter = 0x9e3779b97f4a7c15ULL;

STONE_RT_FN uint64_t stone_splitmix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

static bool stone_sip_master_ready = false;
static uint64_t stone_sip_master_k0 = 0;
static uint64_t stone_sip_master_k1 = 0;

static void stone_init_sip_keys(uint64_t *k0, uint64_t *k1) {
    if (!stone_sip_master_ready) {
        uint8_t entropy[16];
        if (stone_random_bytes(entropy, sizeof(entropy))) {
            memcpy(&stone_sip_master_k0, entropy, 8);
            memcpy(&stone_sip_master_k1, entropy + 8, 8);
        } else {
            uint64_t mono = (uint64_t)stone_monotonic_ns();
            stone_sip_master_k0 = mono ^ (mono << 32) ^ (uint64_t)(uintptr_t)&stone_sip_master_k0;
            stone_sip_master_k1 = (uint64_t)stone_getpid() ^ 0xbf58476d1ce4e5b9ULL;
        }
        stone_sip_master_ready = true;
    }
#ifdef STONE_THREADS
#ifdef _WIN32
    uint64_t ctr = (uint64_t)InterlockedIncrement64((volatile LONG64*)&stone_seed_counter);
#elif defined(__GNUC__) || defined(__clang__)
    uint64_t ctr = __atomic_add_fetch(&stone_seed_counter, 1ULL, __ATOMIC_RELAXED);
#else
    uint64_t ctr = ++stone_seed_counter;
#endif
#else
    uint64_t ctr = ++stone_seed_counter;
#endif
    uint64_t s0 = stone_sip_master_k0 ^ (ctr * 0x9e3779b97f4a7c15ULL);
    uint64_t s1 = stone_sip_master_k1 ^ (ctr * 0xbf58476d1ce4e5b9ULL);
    *k0 = stone_siphash13(s0, s1, (const uint8_t*)&s0, sizeof(s0));
    *k1 = stone_siphash13(s1, s0, (const uint8_t*)&s1, sizeof(s1));
}

static StoneMap *stone_map_alloc(size_t cap) {
    StoneMap *m = (StoneMap*)malloc(sizeof(StoneMap));
    size_t bcap = 16;
    while (bcap < cap) bcap *= 2;
    m->bucket_cap = bcap;
    m->buckets = (size_t*)calloc(m->bucket_cap, sizeof(size_t));
    m->item_cap = bcap / 2;
    m->item_len = 0;
    m->items = (StoneMapItem*)malloc(sizeof(StoneMapItem) * m->item_cap);
    m->len = 0;
    m->filled = 0;
    stone_init_sip_keys(&m->k0, &m->k1);
    stone_gc_register(
        &m->hdr,
        GC_MAP,
        sizeof(StoneMap) + sizeof(size_t) * m->bucket_cap + sizeof(StoneMapItem) * m->item_cap
    );
    return m;
}

STONE_RT_FN StoneVal stone_map_new(void) {
    StoneVal v;
    v.tag = SV_MAP;
    v.as.ptr = stone_map_alloc(16);
    return v;
}

STONE_RT_FN StoneVal stone_set_new(void) {
    StoneVal v;
    v.tag = SV_SET;
    v.as.ptr = stone_map_alloc(16);
    return v;
}

/* BE-P1-5: Compact dead (!alive) tombstone slots in-place during rehash */
static void stone_map_rehash(StoneMap *m, size_t new_bcap) {
    size_t w = 0;
    for (size_t i = 0; i < m->item_len; i++) {
        if (m->items[i].alive) {
            if (w != i) m->items[w] = m->items[i];
            w++;
        }
    }
    m->item_len = w;
    if (m->item_cap > 32 && m->item_len * 4 < m->item_cap) {
        size_t shrink_cap = 16;
        while (shrink_cap < m->item_len * 2) shrink_cap *= 2;
        if (shrink_cap < m->item_cap) {
            size_t old_icap = m->item_cap;
            StoneMapItem *ni = (StoneMapItem*)realloc(m->items, sizeof(StoneMapItem) * shrink_cap);
            if (ni) {
                m->items = ni;
                m->item_cap = shrink_cap;
                stone_gc_adjust_bytes(&m->hdr, sizeof(StoneMapItem) * old_icap, sizeof(StoneMapItem) * shrink_cap);
            }
        }
    }
    size_t old_bcap = m->bucket_cap;
    if (new_bcap == old_bcap) {
        memset(m->buckets, 0, sizeof(size_t) * new_bcap);
    } else {
        free(m->buckets);
        m->buckets = (size_t*)calloc(new_bcap, sizeof(size_t));
        m->bucket_cap = new_bcap;
        stone_gc_adjust_bytes(&m->hdr, sizeof(size_t) * old_bcap, sizeof(size_t) * new_bcap);
    }
    m->filled = 0;
    size_t mask = m->bucket_cap - 1;
    for (size_t i = 0; i < m->item_len; i++) {
        size_t idx = (size_t)m->items[i].hash & mask;
        while (m->buckets[idx] != 0) idx = (idx + 1) & mask;
        m->buckets[idx] = i + 1;
        m->filled++;
    }
}

STONE_RT_FN StoneVal stone_map_insert_raw(StoneMap *m, StoneVal key, StoneVal val) {
    if ((m->filled + 1) * 10 >= m->bucket_cap * 7) {
        size_t next_bcap = (m->len * 10 >= m->bucket_cap * 4) ? (m->bucket_cap * 2) : m->bucket_cap;
        stone_map_rehash(m, next_bcap);
    }
    uint64_t h = stone_val_hash(m->k0, m->k1, key);
    size_t mask = m->bucket_cap - 1;
    size_t idx = (size_t)h & mask;
    size_t first_tomb = (size_t)-1;
    for (;;) {
        size_t b = m->buckets[idx];
        if (b == 0) {
            if (m->item_len >= m->item_cap) {
                size_t old_cap = m->item_cap;
                m->item_cap = m->item_cap ? m->item_cap * 2 : 8;
                m->items = (StoneMapItem*)realloc(m->items, sizeof(StoneMapItem) * m->item_cap);
                stone_gc_adjust_bytes(&m->hdr, sizeof(StoneMapItem) * old_cap, sizeof(StoneMapItem) * m->item_cap);
            }
            size_t slot = m->item_len++;
            m->items[slot].alive = true;
            m->items[slot].hash = h;
            m->items[slot].key = stone_retain_val(key);
            m->items[slot].val = stone_retain_val(val);
            size_t target = (first_tomb != (size_t)-1) ? first_tomb : idx;
            if (m->buckets[target] == 0) m->filled++;
            m->buckets[target] = slot + 1;
            m->len++;
            return stone_none();
        }
        if (b == (size_t)-1) {
            if (first_tomb == (size_t)-1) first_tomb = idx;
        } else {
            StoneMapItem *it = &m->items[b - 1];
            if (it->alive && it->hash == h && stone_val_eq(it->key, key)) {
                StoneVal prev = it->val;
                it->val = stone_retain_val(val);
                StoneVal res = stone_some(prev);
                stone_release(prev);
                return res;
            }
        }
        idx = (idx + 1) & mask;
    }
}

STONE_RT_FN StoneMapItem *stone_map_find(StoneMap *m, StoneVal key) {
    uint64_t h = stone_val_hash(m->k0, m->k1, key);
    size_t mask = m->bucket_cap - 1;
    size_t idx = (size_t)h & mask;
    for (size_t probe = 0; probe < m->bucket_cap; probe++) {
        size_t b = m->buckets[idx];
        if (b == 0) return NULL;
        if (b != (size_t)-1) {
            StoneMapItem *it = &m->items[b - 1];
            if (it->alive && it->hash == h && stone_val_eq(it->key, key)) {
                return it;
            }
        }
        idx = (idx + 1) & mask;
    }
    return NULL;
}

static bool stone_map_remove_raw(StoneMap *m, StoneVal key, StoneVal *out_val) {
    uint64_t h = stone_val_hash(m->k0, m->k1, key);
    size_t mask = m->bucket_cap - 1;
    size_t idx = (size_t)h & mask;
    for (size_t probe = 0; probe < m->bucket_cap; probe++) {
        size_t b = m->buckets[idx];
        if (b == 0) return false;
        if (b != (size_t)-1) {
            StoneMapItem *it = &m->items[b - 1];
            if (it->alive && it->hash == h && stone_val_eq(it->key, key)) {
                if (out_val) *out_val = it->val;
                else stone_release(it->val);
                stone_release(it->key);
                it->key = stone_unit();
                it->val = stone_unit();
                it->alive = false;
                m->buckets[idx] = (size_t)-1;
                m->len--;
                return true;
            }
        }
        idx = (idx + 1) & mask;
    }
    return false;
}

STONE_RT_FN StoneVal stone_insert2(StoneVal col, StoneVal key, StoneVal val) {
    if (col.tag == SV_MAP) {
        return stone_map_insert_raw((StoneMap*)col.as.ptr, key, val);
    } else if (col.tag == SV_VEC) {
        int64_t i = stone_as_i64(key);
        StoneVec *vec = (StoneVec*)col.as.ptr;
        if (i < 0 || (size_t)i > vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.insert: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        if (vec->len >= vec->cap) {
            size_t old_cap = vec->cap;
            vec->cap = vec->cap ? vec->cap * 2 : 8;
            vec->data = (StoneVal*)realloc(vec->data, sizeof(StoneVal) * vec->cap);
            stone_gc_adjust_bytes(&vec->hdr, sizeof(StoneVal) * old_cap, sizeof(StoneVal) * vec->cap);
        }
        if ((size_t)i < vec->len) {
            memmove(vec->data + i + 1, vec->data + i, sizeof(StoneVal) * (vec->len - (size_t)i));
        }
        vec->data[i] = stone_retain_val(val);
        vec->len++;
        return stone_unit();
    } else if (col.tag == SV_F64VEC) {
        int64_t i = stone_as_i64(key);
        StoneF64Vec *vec = (StoneF64Vec*)col.as.ptr;
        if (i < 0 || (size_t)i > vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.insert: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        if (vec->len >= vec->cap) stone_f64vec_grow(vec);
        if ((size_t)i < vec->len) {
            memmove(vec->data + i + 1, vec->data + i, sizeof(double) * (vec->len - (size_t)i));
        }
        vec->data[i] = stone_as_f64(val);
        vec->len++;
        return stone_unit();
    } else if (col.tag == SV_I64VEC) {
        int64_t i = stone_as_i64(key);
        StoneI64Vec *vec = (StoneI64Vec*)col.as.ptr;
        if (i < 0 || (size_t)i > vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.insert: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        if (vec->len >= vec->cap) stone_i64vec_grow(vec);
        if ((size_t)i < vec->len) {
            memmove(vec->data + i + 1, vec->data + i, sizeof(int64_t) * (vec->len - (size_t)i));
        }
        vec->data[i] = stone_as_i64(val);
        vec->len++;
        return stone_unit();
    } else if (col.tag == SV_PODVEC) {
        int64_t i = stone_as_i64(key);
        StonePodVec *pv = (StonePodVec*)col.as.ptr;
        if (i < 0 || (size_t)i > pv->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.insert: %" PRId64 " (len %zu)\n", i, pv->len);
            exit(1);
        }
        if (pv->len >= pv->cap) stone_podvec_grow(pv);
        if ((size_t)i < pv->len) {
            memmove(pv->data + ((size_t)i + 1) * pv->elem_size, pv->data + (size_t)i * pv->elem_size, pv->elem_size * (pv->len - (size_t)i));
        }
        pv->unbox_elem(val, pv->data + (size_t)i * pv->elem_size);
        pv->len++;
        return stone_unit();
    }
    return stone_unit();
}

STONE_RT_FN StoneVal stone_set2(StoneVal col, StoneVal key, StoneVal val) {
    if (col.tag == SV_MAP) {
        return stone_map_insert_raw((StoneMap*)col.as.ptr, key, val);
    } else if (col.tag == SV_VEC) {
        int64_t i = stone_as_i64(key);
        StoneVec *vec = (StoneVec*)col.as.ptr;
        if (i < 0 || (size_t)i >= vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.set: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        stone_assign(&vec->data[i], val);
        return stone_unit();
    } else if (col.tag == SV_F64VEC) {
        int64_t i = stone_as_i64(key);
        StoneF64Vec *vec = (StoneF64Vec*)col.as.ptr;
        if (i < 0 || (size_t)i >= vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.set: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        vec->data[i] = stone_as_f64(val);
        return stone_unit();
    } else if (col.tag == SV_I64VEC) {
        int64_t i = stone_as_i64(key);
        StoneI64Vec *vec = (StoneI64Vec*)col.as.ptr;
        if (i < 0 || (size_t)i >= vec->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.set: %" PRId64 " (len %zu)\n", i, vec->len);
            exit(1);
        }
        vec->data[i] = stone_as_i64(val);
        return stone_unit();
    } else if (col.tag == SV_PODVEC) {
        int64_t i = stone_as_i64(key);
        StonePodVec *pv = (StonePodVec*)col.as.ptr;
        if (i < 0 || (size_t)i >= pv->len) {
            fprintf(stderr, "Stone index out of bounds in Vec.set: %" PRId64 " (len %zu)\n", i, pv->len);
            exit(1);
        }
        pv->unbox_elem(val, pv->data + (size_t)i * pv->elem_size);
        return stone_unit();
    } else if (col.tag == SV_BYTES) {
        int64_t i = stone_as_i64(key);
        StoneBytes *b = (StoneBytes*)col.as.ptr;
        if (i < 0 || (size_t)i >= b->len) {
            fprintf(stderr, "Stone index out of bounds in Bytes.set: %" PRId64 "\n", i);
            exit(1);
        }
        b->data[i] = (uint8_t)(stone_as_i64(val) & 0xff);
        return stone_unit();
    }
    return stone_unit();
}

STONE_RT_FN bool stone_set_insert(StoneVal s_val, StoneVal key) {
    size_t _tp = stone_tmp_top;
    StoneMap *m = (StoneMap*)s_val.as.ptr;
    bool existed = stone_map_find(m, key) != NULL;
    (void)stone_map_insert_raw(m, key, stone_bool(true));
    stone_tmp_flush(_tp);
    return !existed;
}

STONE_RT_FN StoneVal stone_map_get_or(StoneVal m_val, StoneVal key, StoneVal fb) {
    if (m_val.tag != SV_MAP) return fb;
    StoneMapItem *e = stone_map_find((StoneMap*)m_val.as.ptr, key);
    return e ? e->val : fb;
}

STONE_RT_FN StoneVal stone_map_keys(StoneVal m_val) {
    StoneVal out = stone_vec_new();
    if (m_val.tag != SV_MAP && m_val.tag != SV_SET) return out;
    StoneMap *m = (StoneMap*)m_val.as.ptr;
    for (size_t i = 0; i < m->item_len; i++) {
        if (m->items[i].alive) stone_vec_push(out, m->items[i].key);
    }
    return out;
}

STONE_RT_FN StoneVal stone_map_values(StoneVal m_val) {
    StoneVal out = stone_vec_new();
    if (m_val.tag == SV_SET) return stone_map_keys(m_val);
    if (m_val.tag != SV_MAP) return out;
    StoneMap *m = (StoneMap*)m_val.as.ptr;
    for (size_t i = 0; i < m->item_len; i++) {
        if (m->items[i].alive) stone_vec_push(out, m->items[i].val);
    }
    return out;
}

STONE_RT_FN StoneVal stone_map_entries(StoneVal m_val) {
    StoneVal out = stone_vec_new();
    if (m_val.tag != SV_MAP) return out;
    StoneMap *m = (StoneMap*)m_val.as.ptr;
    for (size_t i = 0; i < m->item_len; i++) {
        if (m->items[i].alive) {
            size_t _tp = stone_tmp_top;
            StoneVal pair[2] = { m->items[i].key, m->items[i].val };
            stone_vec_push(out, stone_tuple(pair, 2));
            stone_tmp_flush(_tp);
        }
    }
    return out;
}

STONE_RT_FN StoneVal stone_set_union(StoneVal a, StoneVal b) {
    StoneVal out = stone_set_new();
    if (a.tag == SV_SET) {
        StoneMap *ma = (StoneMap*)a.as.ptr;
        for (size_t i = 0; i < ma->item_len; i++) {
            if (ma->items[i].alive) (void)stone_set_insert(out, ma->items[i].key);
        }
    }
    if (b.tag == SV_SET) {
        StoneMap *mb = (StoneMap*)b.as.ptr;
        for (size_t i = 0; i < mb->item_len; i++) {
            if (mb->items[i].alive) (void)stone_set_insert(out, mb->items[i].key);
        }
    }
    return out;
}

STONE_RT_FN StoneVal stone_set_intersection(StoneVal a, StoneVal b) {
    StoneVal out = stone_set_new();
    if (a.tag == SV_SET && b.tag == SV_SET) {
        StoneMap *ma = (StoneMap*)a.as.ptr;
        StoneMap *mb = (StoneMap*)b.as.ptr;
        for (size_t i = 0; i < ma->item_len; i++) {
            if (ma->items[i].alive && stone_map_find(mb, ma->items[i].key) != NULL) {
                (void)stone_set_insert(out, ma->items[i].key);
            }
        }
    }
    return out;
}

STONE_RT_FN StoneVal stone_set_difference(StoneVal a, StoneVal b) {
    StoneVal out = stone_set_new();
    if (a.tag == SV_SET && b.tag == SV_SET) {
        StoneMap *ma = (StoneMap*)a.as.ptr;
        StoneMap *mb = (StoneMap*)b.as.ptr;
        for (size_t i = 0; i < ma->item_len; i++) {
            if (ma->items[i].alive && stone_map_find(mb, ma->items[i].key) == NULL) {
                (void)stone_set_insert(out, ma->items[i].key);
            }
        }
    }
    return out;
}

/* === Unified Collection Helpers === */
static inline int64_t stone_len(StoneVal v) {
    switch (v.tag) {
        case SV_STR: return (int64_t)((StoneStr*)v.as.ptr)->len;
        case SV_VEC: return (int64_t)((StoneVec*)v.as.ptr)->len;
        case SV_F64VEC: return (int64_t)((StoneF64Vec*)v.as.ptr)->len;
        case SV_I64VEC: return (int64_t)((StoneI64Vec*)v.as.ptr)->len;
        case SV_PODVEC: return (int64_t)((StonePodVec*)v.as.ptr)->len;
        case SV_BYTES: return (int64_t)((StoneBytes*)v.as.ptr)->len;
        case SV_MAP:
        case SV_SET: return (int64_t)((StoneMap*)v.as.ptr)->len;
        case SV_TUPLE: return (int64_t)((StoneTuple*)v.as.ptr)->len;
        case SV_RANGE: {
            StoneRange *r = (StoneRange*)v.as.ptr;
            int64_t d = r->end - r->start + (r->inclusive ? 1 : 0);
            return d > 0 ? d : 0;
        }
        default: return 0;
    }
}

static inline int64_t stone_f64vec_len(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_F64VEC)) return (int64_t)((StoneF64Vec*)v.as.ptr)->len;
    return stone_len(v);
}

static inline int64_t stone_i64vec_len(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_I64VEC)) return (int64_t)((StoneI64Vec*)v.as.ptr)->len;
    return stone_len(v);
}

static inline int64_t stone_podvec_len(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_PODVEC)) return (int64_t)((StonePodVec*)v.as.ptr)->len;
    return stone_len(v);
}

static inline void stone_str_append_raw(StoneStr *st, const char *data, size_t n) {
    if (n == 0) return;
    if (STONE_UNLIKELY(st->cap == 0)) {
        stone_invariant_fail("cannot mutate immortal static string literal in place");
    }
    if (st->len + n + 1 > st->cap) {
        size_t old_cap = st->cap;
        size_t nc = st->cap ? st->cap * 2 : 16;
        while (nc < st->len + n + 1) nc *= 2;
        st->cap = nc;
        st->data = (char*)realloc(st->data, st->cap);
        stone_gc_adjust_bytes(&st->hdr, old_cap, st->cap);
    }
    memcpy(st->data + st->len, data, n);
    st->len += n;
    st->data[st->len] = '\0';
}

STONE_RT_FN void stone_push(StoneVal col, StoneVal item) {
    if (stone_is_any_vec(col.tag)) stone_vec_push(col, item);
    else if (col.tag == SV_BYTES) stone_bytes_push(col, (uint8_t)(stone_as_i64(item) & 0xff));
    else if (col.tag == SV_STR) {
        size_t _tp = stone_tmp_top;
        StoneStr *s = stone_val_to_str(item);
        stone_str_append_raw((StoneStr*)col.as.ptr, s->data, s->len);
        stone_tmp_flush(_tp);
    }
}

STONE_RT_FN void stone_push_str(StoneVal col, StoneVal s_val) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(s_val);
    if (col.tag == SV_STR) {
        stone_str_append_raw((StoneStr*)col.as.ptr, s->data, s->len);
    } else if (col.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)col.as.ptr;
        if (b->len + s->len > b->cap) {
            size_t nc = b->cap ? b->cap * 2 : 16;
            while (nc < b->len + s->len) nc *= 2;
            stone_bytes_grow(b, nc);
        }
        if (s->len > 0) memcpy(b->data + b->len, s->data, s->len);
        b->len += s->len;
    }
    stone_tmp_flush(_tp);
}

STONE_RT_FN StoneVal stone_pop(StoneVal col) {
    if (stone_is_any_vec(col.tag)) return stone_vec_pop(col);
    if (col.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)col.as.ptr;
        if (b->len == 0) return stone_none();
        return stone_some(stone_int((int64_t)b->data[--b->len]));
    }
    return stone_none();
}

STONE_RT_FN void stone_clear(StoneVal col) {
    if (col.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)col.as.ptr;
        for (size_t i = 0; i < v->len; i++) stone_release(v->data[i]);
        v->len = 0;
    }
    else if (col.tag == SV_F64VEC) ((StoneF64Vec*)col.as.ptr)->len = 0;
    else if (col.tag == SV_I64VEC) ((StoneI64Vec*)col.as.ptr)->len = 0;
    else if (col.tag == SV_PODVEC) ((StonePodVec*)col.as.ptr)->len = 0;
    else if (col.tag == SV_BYTES) ((StoneBytes*)col.as.ptr)->len = 0;
    else if (col.tag == SV_MAP || col.tag == SV_SET) {
        StoneMap *m = (StoneMap*)col.as.ptr;
        for (size_t i = 0; i < m->item_len; i++) {
            if (m->items[i].alive) {
                stone_release(m->items[i].key);
                stone_release(m->items[i].val);
                m->items[i].alive = false;
            }
        }
        memset(m->buckets, 0, sizeof(size_t) * m->bucket_cap);
        m->item_len = 0;
        m->len = 0;
        m->filled = 0;
    }
}

static inline void stone_i64vec_clear(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_I64VEC)) { ((StoneI64Vec*)v.as.ptr)->len = 0; return; }
    stone_clear(v);
}

static inline void stone_f64vec_clear(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_F64VEC)) { ((StoneF64Vec*)v.as.ptr)->len = 0; return; }
    stone_clear(v);
}

static inline void stone_podvec_clear(StoneVal v) {
    if (STONE_LIKELY(v.tag == SV_PODVEC)) { ((StonePodVec*)v.as.ptr)->len = 0; return; }
    stone_clear(v);
}

STONE_RT_FN StoneVal stone_reverse(StoneVal col) {
    if (stone_is_any_vec(col.tag)) {
        stone_vec_reverse(col);
        return stone_unit();
    }
    if (col.tag == SV_STR) {
        StoneStr *s = (StoneStr*)col.as.ptr;
        StoneVal out = stone_str_with_cap(s->len + 1);
        StoneStr *os = (StoneStr*)out.as.ptr;
        size_t _tp = stone_tmp_top;
        StoneVal chars = stone_vec_new();
        size_t pos = 0;
        while (pos < s->len) {
            uint32_t cp = stone_utf8_decode_next(s->data, s->len, &pos);
            stone_vec_push(chars, stone_char((int64_t)cp));
        }
        StoneVec *cv = (StoneVec*)chars.as.ptr;
        for (size_t i = cv->len; i > 0; i--) {
            char cbuf[4];
            size_t n = stone_utf8_encode((uint32_t)cv->data[i - 1].as.i, cbuf);
            stone_str_append_raw(os, cbuf, n);
        }
        stone_tmp_flush(_tp);
        return out;
    }
    return stone_unit();
}

STONE_RT_FN void stone_extend(StoneVal col, StoneVal other) {
    if (col.tag == SV_F64VEC && other.tag == SV_F64VEC) {
        StoneF64Vec *dst = (StoneF64Vec*)col.as.ptr;
        StoneF64Vec *src = (StoneF64Vec*)other.as.ptr;
        if (src->len == 0) return;
        size_t need = dst->len + src->len;
        if (need > dst->cap) {
            size_t old_cap = dst->cap;
            size_t nc = dst->cap ? dst->cap * 2 : 8;
            while (nc < need) nc *= 2;
            dst->cap = nc;
            dst->data = (double*)realloc(dst->data, sizeof(double) * dst->cap);
            stone_gc_adjust_bytes(&dst->hdr, sizeof(double) * old_cap, sizeof(double) * dst->cap);
        }
        memcpy(dst->data + dst->len, src->data, sizeof(double) * src->len);
        dst->len = need;
        return;
    }
    if (col.tag == SV_I64VEC && other.tag == SV_I64VEC) {
        StoneI64Vec *dst = (StoneI64Vec*)col.as.ptr;
        StoneI64Vec *src = (StoneI64Vec*)other.as.ptr;
        if (src->len == 0) return;
        size_t need = dst->len + src->len;
        if (need > dst->cap) {
            size_t old_cap = dst->cap;
            size_t nc = dst->cap ? dst->cap * 2 : 8;
            while (nc < need) nc *= 2;
            dst->cap = nc;
            dst->data = (int64_t*)realloc(dst->data, sizeof(int64_t) * dst->cap);
            stone_gc_adjust_bytes(&dst->hdr, sizeof(int64_t) * old_cap, sizeof(int64_t) * dst->cap);
        }
        memcpy(dst->data + dst->len, src->data, sizeof(int64_t) * src->len);
        dst->len = need;
        return;
    }
    if (col.tag == SV_PODVEC && other.tag == SV_PODVEC) {
        StonePodVec *dst = (StonePodVec*)col.as.ptr;
        StonePodVec *src = (StonePodVec*)other.as.ptr;
        if (src->len == 0) return;
        if (dst->elem_size == src->elem_size && strcmp(dst->type_name, src->type_name) == 0) {
            size_t need = dst->len + src->len;
            if (need > dst->cap) {
                size_t old_cap = dst->cap;
                size_t nc = dst->cap ? dst->cap * 2 : 8;
                while (nc < need) nc *= 2;
                dst->cap = nc;
                dst->data = (uint8_t*)realloc(dst->data, dst->elem_size * dst->cap);
                stone_gc_adjust_bytes(&dst->hdr, dst->elem_size * old_cap, dst->elem_size * dst->cap);
            }
            memcpy(dst->data + dst->len * dst->elem_size, src->data, dst->elem_size * src->len);
            dst->len = need;
            return;
        }
    }
    if (stone_is_any_vec(col.tag) && stone_is_any_vec(other.tag)) {
        size_t n = stone_any_vec_len(other);
        for (size_t i = 0; i < n; i++) {
            size_t _tp = stone_tmp_top;
            stone_vec_push(col, stone_any_vec_get_val(other, i));
            stone_tmp_flush(_tp);
        }
    } else if (col.tag == SV_BYTES) {
        if (other.tag == SV_BYTES) {
            StoneBytes *ob = (StoneBytes*)other.as.ptr;
            for (size_t i = 0; i < ob->len; i++) stone_bytes_push(col, ob->data[i]);
        } else if (other.tag == SV_I64VEC) {
            StoneI64Vec *ov = (StoneI64Vec*)other.as.ptr;
            for (size_t i = 0; i < ov->len; i++) stone_bytes_push(col, (uint8_t)(ov->data[i] & 0xff));
        } else if (other.tag == SV_VEC) {
            StoneVec *ov = (StoneVec*)other.as.ptr;
            for (size_t i = 0; i < ov->len; i++) stone_bytes_push(col, (uint8_t)(stone_as_i64(ov->data[i]) & 0xff));
        }
    }
}

STONE_RT_FN StoneVal stone_concat(StoneVal a, StoneVal b) {
    if (a.tag == SV_STR) return stone_str_concat(a, b);
    if (stone_is_any_vec(a.tag)) {
        StoneVal out = stone_clone(a);
        stone_extend(out, b);
        return out;
    }
    return a;
}

STONE_RT_FN StoneVal stone_to_array(StoneVal v) {
    if (stone_is_any_vec(v.tag)) return stone_clone(v);
    if (v.tag == SV_SET) return stone_map_keys(v);
    if (v.tag == SV_TUPLE) {
        StoneTuple *tp = (StoneTuple*)v.as.ptr;
        StoneVal out = stone_vec_with_cap(tp->len);
        for (size_t i = 0; i < tp->len; i++) stone_vec_push(out, tp->items[i]);
        return out;
    }
    if (v.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)v.as.ptr;
        StoneVal out = stone_i64vec_with_cap(b->len);
        StoneI64Vec *iv = (StoneI64Vec*)out.as.ptr;
        for (size_t i = 0; i < b->len; i++) iv->data[i] = (int64_t)b->data[i];
        iv->len = b->len;
        return out;
    }
    return stone_vec_new();
}

STONE_RT_FN StoneVal stone_str_char_at(StoneStr *s, int64_t idx) {
    if (idx < 0) {
        fprintf(stderr, "Stone bounds error: str index %" PRId64 "\n", idx);
        exit(1);
    }
    size_t pos = 0;
    int64_t ci = 0;
    while (pos < s->len) {
        uint32_t cp = stone_utf8_decode_next(s->data, s->len, &pos);
        if (ci == idx) return stone_char((int64_t)cp);
        ci++;
    }
    fprintf(stderr, "Stone bounds error: str index %" PRId64 " out of bounds\n", idx);
    exit(1);
}

static inline int64_t stone_bytes_get_checked(StoneVal base, int64_t i) {
    StoneBytes *b = (StoneBytes*)base.as.ptr;
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)b->len)) {
        stone_bounds_fail("Bytes", i, b->len);
    }
    return (int64_t)b->data[(size_t)i];
}

static inline void stone_bytes_set_checked(StoneVal base, int64_t i, int64_t val) {
    StoneBytes *b = (StoneBytes*)base.as.ptr;
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)b->len)) {
        stone_bounds_fail("Bytes", i, b->len);
    }
    b->data[(size_t)i] = (uint8_t)(val & 0xff);
}

static inline StoneVal stone_index_get_proven(StoneVal base, int64_t i);
static inline void stone_index_set_proven(StoneVal base, int64_t i, StoneVal val);
static inline StoneVal stone_vec_get_checked(StoneVal base, StoneVal idx);
static inline void stone_index_set_checked(StoneVal base, StoneVal idx, StoneVal val);
static STONE_COLD StoneVal stone_vec_get_checked_slow(StoneVal base, int64_t i);
STONE_RT_FN STONE_COLD STONE_PURE int64_t stone_int_vec_get_slow(StoneVal base, int64_t i) {
    StoneVec *v = (StoneVec*)base.as.ptr;
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
        stone_bounds_fail("Vec", i, v->len);
    }
    return stone_as_i64(v->data[(size_t)i]);
}
static inline StoneVal stone_vec_ensure_mut_str(StoneVal base, int64_t i) {
    if (STONE_LIKELY(base.tag == SV_VEC)) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        if (STONE_LIKELY((uint64_t)i < (uint64_t)v->len)) {
            stone_ensure_mut_str_slot(&v->data[(size_t)i]);
            return v->data[(size_t)i];
        }
    }
    return stone_vec_get_checked_slow(base, i);
}

static inline int64_t stone_i64vec_get_proven(StoneVal base, int64_t i) {
    if (STONE_LIKELY(base.tag == SV_I64VEC)) {
        return ((StoneI64Vec*)base.as.ptr)->data[(size_t)i];
    }
    return stone_as_i64(stone_index_get_proven(base, i));
}

static inline void stone_i64vec_set_proven(StoneVal base, int64_t i, int64_t val) {
    if (STONE_LIKELY(base.tag == SV_I64VEC)) {
        ((StoneI64Vec*)base.as.ptr)->data[(size_t)i] = val;
        return;
    }
    stone_index_set_proven(base, i, stone_int(val));
}

static inline int64_t stone_pinned_i64_get(const int64_t *d, size_t n, int64_t i) {
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)n)) {
        stone_bounds_fail("Vec<i64>", i, n);
    }
    return d[(size_t)i];
}

static inline double stone_pinned_f64_get(const double *d, size_t n, int64_t i) {
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)n)) {
        stone_bounds_fail("Vec<f64>", i, n);
    }
    return d[(size_t)i];
}

static inline int64_t stone_int_vec_get_checked(StoneVal base, int64_t i) {
    if (STONE_LIKELY(base.tag == SV_I64VEC)) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
            stone_bounds_fail("Vec<i64>", i, v->len);
        }
        return v->data[(size_t)i];
    }
    return stone_int_vec_get_slow(base, i);
}

static inline void stone_int_vec_set_checked(StoneVal base, int64_t i, int64_t val) {
    if (STONE_LIKELY(base.tag == SV_I64VEC)) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
            stone_bounds_fail("Vec<i64>", i, v->len);
        }
        v->data[(size_t)i] = val;
        return;
    }
    StoneVec *v = (StoneVec*)base.as.ptr;
    if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
        stone_bounds_fail("Vec", i, v->len);
    }
    v->data[(size_t)i] = stone_int(val);
}

static inline double stone_f64vec_get_proven(StoneVal base, int64_t i) {
    if (STONE_LIKELY(base.tag == SV_F64VEC)) {
        return ((StoneF64Vec*)base.as.ptr)->data[(size_t)i];
    }
    return stone_as_f64(stone_index_get_proven(base, i));
}

static inline void stone_f64vec_set_proven(StoneVal base, int64_t i, double val) {
    if (STONE_LIKELY(base.tag == SV_F64VEC)) {
        ((StoneF64Vec*)base.as.ptr)->data[(size_t)i] = val;
        return;
    }
    stone_index_set_proven(base, i, stone_float(val));
}

static inline double stone_f64vec_get_checked(StoneVal base, int64_t i) {
    if (STONE_LIKELY(base.tag == SV_F64VEC)) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
            stone_bounds_fail("Vec<f64>", i, v->len);
        }
        return v->data[(size_t)i];
    }
    return stone_as_f64(stone_vec_get_checked_slow(base, i));
}

static inline void stone_f64vec_set_checked(StoneVal base, int64_t i, double val) {
    if (STONE_LIKELY(base.tag == SV_F64VEC)) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        if (STONE_UNLIKELY((uint64_t)i >= (uint64_t)v->len)) {
            stone_bounds_fail("Vec<f64>", i, v->len);
        }
        v->data[(size_t)i] = val;
        return;
    }
    stone_index_set_checked(base, stone_int(i), stone_float(val));
}

static inline StoneVal stone_index_get_proven(StoneVal base, int64_t i) {
    if (base.tag == SV_VEC) return ((StoneVec*)base.as.ptr)->data[i];
    if (base.tag == SV_F64VEC) return stone_float(((StoneF64Vec*)base.as.ptr)->data[i]);
    if (base.tag == SV_I64VEC) return stone_int(((StoneI64Vec*)base.as.ptr)->data[i]);
    if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        return pv->box_elem(pv->data + (size_t)i * pv->elem_size);
    }
    if (base.tag == SV_BYTES) return stone_int((int64_t)((StoneBytes*)base.as.ptr)->data[i]);
    if (base.tag == SV_STR) return stone_str_char_at((StoneStr*)base.as.ptr, i);
    return stone_unit();
}

static inline void stone_index_set_proven(StoneVal base, int64_t i, StoneVal val) {
    if (base.tag == SV_VEC) {
        stone_assign(&((StoneVec*)base.as.ptr)->data[i], val);
    } else if (base.tag == SV_F64VEC) {
        ((StoneF64Vec*)base.as.ptr)->data[i] = stone_as_f64(val);
    } else if (base.tag == SV_I64VEC) {
        ((StoneI64Vec*)base.as.ptr)->data[i] = stone_as_i64(val);
    } else if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        pv->unbox_elem(val, pv->data + (size_t)i * pv->elem_size);
    } else if (base.tag == SV_BYTES) {
        ((StoneBytes*)base.as.ptr)->data[i] = (uint8_t)(stone_as_i64(val) & 0xff);
    }
}

static inline StoneVal stone_vec_get_checked(StoneVal base, StoneVal idx) {
    if (base.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        return v->data[i];
    }
    if (base.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec<f64> index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        return stone_float(v->data[i]);
    }
    if (base.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec<i64> index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        return stone_int(v->data[i]);
    }
    if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= pv->len) {
            fprintf(stderr, "Stone bounds error: Vec<%s> index %" PRId64 " out of bounds for len %zu\n", pv->type_name, i, pv->len);
            exit(1);
        }
        return pv->box_elem(pv->data + (size_t)i * pv->elem_size);
    }
    if (base.tag == SV_MAP) {
        StoneMapItem *e = stone_map_find((StoneMap*)base.as.ptr, idx);
        if (!e) {
            fprintf(stderr, "Stone runtime error: missing Map key\n");
            exit(1);
        }
        return e->val;
    }
    if (base.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= b->len) {
            fprintf(stderr, "Stone bounds error: Bytes index %" PRId64 " out of bounds for len %zu\n", i, b->len);
            exit(1);
        }
        return stone_int((int64_t)b->data[i]);
    }
    if (base.tag == SV_STR) {
        return stone_str_char_at((StoneStr*)base.as.ptr, stone_as_i64(idx));
    }
    if (base.tag == SV_STRUCT) {
        bool handled = false;
        StoneVal res = stone_dispatch_struct_index(base, idx, &handled);
        if (handled) return res;
    }
    return stone_unit();
}

static STONE_COLD StoneVal stone_vec_get_checked_slow(StoneVal base, int64_t i) {
    return stone_vec_get_checked(base, stone_int(i));
}

static inline void stone_index_set_checked(StoneVal base, StoneVal idx, StoneVal val) {
    if (base.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        stone_assign(&v->data[i], val);
    } else if (base.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec<f64> index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        v->data[i] = stone_as_f64(val);
    } else if (base.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error: Vec<i64> index %" PRId64 " out of bounds for len %zu\n", i, v->len);
            exit(1);
        }
        v->data[i] = stone_as_i64(val);
    } else if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= pv->len) {
            fprintf(stderr, "Stone bounds error: Vec<%s> index %" PRId64 " out of bounds for len %zu\n", pv->type_name, i, pv->len);
            exit(1);
        }
        pv->unbox_elem(val, pv->data + (size_t)i * pv->elem_size);
    } else if (base.tag == SV_MAP) {
        size_t _tp = stone_tmp_top;
        (void)stone_map_insert_raw((StoneMap*)base.as.ptr, idx, val);
        stone_tmp_flush(_tp);
    } else if (base.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)base.as.ptr;
        int64_t i = stone_as_i64(idx);
        if (i < 0 || (size_t)i >= b->len) {
            fprintf(stderr, "Stone bounds error: Bytes index %" PRId64 " out of bounds\n", i);
            exit(1);
        }
        b->data[i] = (uint8_t)(stone_as_i64(val) & 0xff);
    }
}

STONE_RT_FN StoneVal stone_get(StoneVal base, StoneVal key) {
    if (base.tag == SV_MAP) {
        StoneMapItem *e = stone_map_find((StoneMap*)base.as.ptr, key);
        return e ? stone_some(e->val) : stone_none();
    }
    if (stone_is_any_vec(base.tag)) {
        int64_t i = stone_as_i64(key);
        size_t n = stone_any_vec_len(base);
        if (i >= 0 && (size_t)i < n) {
            size_t _tp = stone_tmp_top;
            StoneVal ev = stone_any_vec_get_val(base, (size_t)i);
            StoneVal res = stone_retain_val(stone_some(ev));
            stone_tmp_flush(_tp);
            stone_tmp_push_val(res);
            return res;
        }
        return stone_none();
    }
    if (base.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)base.as.ptr;
        int64_t i = stone_as_i64(key);
        if (i >= 0 && (size_t)i < b->len) return stone_some(stone_int((int64_t)b->data[i]));
        return stone_none();
    }
    return stone_none();
}

STONE_RT_FN bool stone_contains(StoneVal base, StoneVal needle) {
    if (base.tag == SV_MAP || base.tag == SV_SET) {
        return stone_map_find((StoneMap*)base.as.ptr, needle) != NULL;
    }
    if (base.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        if (needle.tag == SV_INT || needle.tag == SV_CHAR) {
            int64_t x = needle.as.i;
            for (size_t i = 0; i < v->len; i++) if (v->data[i] == x) return true;
            return false;
        }
        for (size_t i = 0; i < v->len; i++) if (stone_val_eq(stone_int(v->data[i]), needle)) return true;
        return false;
    }
    if (base.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        double x = stone_as_f64(needle);
        if (needle.tag == SV_FLOAT || needle.tag == SV_INT || needle.tag == SV_UINT) {
            for (size_t i = 0; i < v->len; i++) if (v->data[i] == x) return true;
        }
        return false;
    }
    if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        for (size_t i = 0; i < pv->len; i++) {
            size_t _tp = stone_tmp_top;
            bool ok = stone_val_eq(pv->box_elem(pv->data + i * pv->elem_size), needle);
            stone_tmp_flush(_tp);
            if (ok) return true;
        }
        return false;
    }
    if (base.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        for (size_t i = 0; i < v->len; i++) {
            if (stone_val_eq(v->data[i], needle)) return true;
        }
        return false;
    }
    if (base.tag == SV_STR) {
        size_t _tp = stone_tmp_top;
        StoneStr *hay = (StoneStr*)base.as.ptr;
        StoneStr *ndl = stone_val_to_str(needle);
        bool ok = strstr(hay->data, ndl->data) != NULL;
        stone_tmp_flush(_tp);
        return ok;
    }
    return false;
}

STONE_RT_FN StoneVal stone_remove(StoneVal base, StoneVal key) {
    if (base.tag == SV_MAP) {
        StoneVal old = stone_unit();
        if (stone_map_remove_raw((StoneMap*)base.as.ptr, key, &old)) {
            StoneVal res = stone_some(old);
            stone_release(old);
            return res;
        }
        return stone_none();
    }
    if (base.tag == SV_SET) {
        return stone_bool(stone_map_remove_raw((StoneMap*)base.as.ptr, key, NULL));
    }
    if (base.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        int64_t i = stone_as_i64(key);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error in Vec.remove: %" PRId64 "\n", i);
            exit(1);
        }
        StoneVal removed = v->data[i];
        if ((size_t)i + 1 < v->len) {
            memmove(v->data + i, v->data + i + 1, sizeof(StoneVal) * (v->len - (size_t)i - 1));
        }
        v->len--;
        stone_tmp_push_val(removed);
        return removed;
    }
    if (base.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(key);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error in Vec.remove: %" PRId64 "\n", i);
            exit(1);
        }
        double removed = v->data[i];
        if ((size_t)i + 1 < v->len) {
            memmove(v->data + i, v->data + i + 1, sizeof(double) * (v->len - (size_t)i - 1));
        }
        v->len--;
        return stone_float(removed);
    }
    if (base.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        int64_t i = stone_as_i64(key);
        if (i < 0 || (size_t)i >= v->len) {
            fprintf(stderr, "Stone bounds error in Vec.remove: %" PRId64 "\n", i);
            exit(1);
        }
        int64_t removed = v->data[i];
        if ((size_t)i + 1 < v->len) {
            memmove(v->data + i, v->data + i + 1, sizeof(int64_t) * (v->len - (size_t)i - 1));
        }
        v->len--;
        return stone_int(removed);
    }
    if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        int64_t i = stone_as_i64(key);
        if (i < 0 || (size_t)i >= pv->len) {
            fprintf(stderr, "Stone bounds error in Vec.remove: %" PRId64 "\n", i);
            exit(1);
        }
        StoneVal removed = pv->box_elem(pv->data + (size_t)i * pv->elem_size);
        if ((size_t)i + 1 < pv->len) {
            memmove(pv->data + (size_t)i * pv->elem_size, pv->data + ((size_t)i + 1) * pv->elem_size, pv->elem_size * (pv->len - (size_t)i - 1));
        }
        pv->len--;
        return removed;
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_find(StoneVal base, StoneVal arg) {
    if (base.tag == SV_STR) {
        size_t _tp = stone_tmp_top;
        StoneStr *hay = (StoneStr*)base.as.ptr;
        StoneStr *ndl = stone_val_to_str(arg);
        const char *p = strstr(hay->data, ndl->data);
        int64_t off = p ? (int64_t)(p - hay->data) : -1;
        stone_tmp_flush(_tp);
        return (off >= 0) ? stone_some(stone_int(off)) : stone_none();
    }
    if (stone_is_any_vec(base.tag)) {
        size_t n = stone_any_vec_len(base);
        for (size_t i = 0; i < n; i++) {
            stone_gc_maybe_collect();
            size_t _tp = stone_tmp_top;
            StoneVal el = stone_any_vec_get_val(base, i);
            bool ok = stone_as_bool(stone_closure_call(arg, &el, 1));
            if (ok) {
                StoneVal res = stone_retain_val(stone_some(el));
                stone_tmp_flush(_tp);
                stone_tmp_push_val(res);
                return res;
            }
            stone_tmp_flush(_tp);
        }
        return stone_none();
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_index_of(StoneVal base, StoneVal needle) {
    if (base.tag == SV_STR) return stone_find(base, needle);
    if (stone_is_any_vec(base.tag)) {
        size_t n = stone_any_vec_len(base);
        for (size_t i = 0; i < n; i++) {
            size_t _tp = stone_tmp_top;
            bool ok = stone_val_eq(stone_any_vec_get_val(base, i), needle);
            stone_tmp_flush(_tp);
            if (ok) return stone_some(stone_int((int64_t)i));
        }
        return stone_none();
    }
    return stone_none();
}

typedef struct StoneCloneTask {
    uint8_t kind; /* 0 = clone src into *dst_slot, 1 = finalize map/set from kv_vec */
    StoneVal src;
    StoneVal *dst_slot;
    StoneVal target;
    StoneVal kv_vec;
} StoneCloneTask;

/* BE-18: Iterative heap-worklist deep clone (survives 50,000-deep SExpr without SIGSEGV!) */
STONE_RT_FN StoneVal stone_clone(StoneVal root) {
    if (root.tag < SV_STR || root.tag == SV_CLOSURE || root.tag == SV_RANGE) return root;
    if (root.tag == SV_STR) {
        StoneStr *s = (StoneStr*)root.as.ptr;
        return stone_str(s->data, s->len);
    }
    if (root.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)root.as.ptr;
        StoneBytes *nb = stone_bytes_alloc(b->len > 0 ? b->len : 16, false);
        nb->len = b->len;
        if (b->len > 0) memcpy(nb->data, b->data, b->len);
        StoneVal out; out.tag = SV_BYTES; out.as.ptr = nb;
        return out;
    }
    if (root.tag == SV_F64VEC) {
        StoneF64Vec *s = (StoneF64Vec*)root.as.ptr;
        StoneVal out = stone_f64vec_with_cap(s->len);
        StoneF64Vec *d = (StoneF64Vec*)out.as.ptr;
        if (s->len > 0) memcpy(d->data, s->data, sizeof(double) * s->len);
        d->len = s->len;
        return out;
    }
    if (root.tag == SV_I64VEC) {
        StoneI64Vec *s = (StoneI64Vec*)root.as.ptr;
        StoneVal out = stone_i64vec_with_cap(s->len);
        StoneI64Vec *d = (StoneI64Vec*)out.as.ptr;
        if (s->len > 0) memcpy(d->data, s->data, sizeof(int64_t) * s->len);
        d->len = s->len;
        return out;
    }
    if (root.tag == SV_PODVEC) {
        StonePodVec *s = (StonePodVec*)root.as.ptr;
        StoneVal out = stone_podvec_with_cap(s->type_name, s->elem_size, s->box_elem, s->unbox_elem, s->len);
        StonePodVec *d = (StonePodVec*)out.as.ptr;
        if (s->len > 0) memcpy(d->data, s->data, s->elem_size * s->len);
        d->len = s->len;
        return out;
    }

    StoneCloneTask sbuf[64];
    StoneCloneTask *stk = sbuf;
    size_t cap = 64;
    size_t sp = 0;
    StoneVal root_out = stone_unit();

    stk[sp].kind = 0;
    stk[sp].src = root;
    stk[sp].dst_slot = &root_out;
    stk[sp].target = stone_unit();
    stk[sp].kv_vec = stone_unit();
    sp++;

    while (sp > 0) {
        StoneCloneTask t = stk[--sp];
        if (t.kind == 1) {
            StoneVec *kv = (StoneVec*)t.kv_vec.as.ptr;
            size_t _tp = stone_tmp_top;
            if (t.target.tag == SV_MAP) {
                StoneMap *dm = (StoneMap*)t.target.as.ptr;
                for (size_t i = 0; i + 1 < kv->len; i += 2) {
                    (void)stone_map_insert_raw(dm, kv->data[i], kv->data[i + 1]);
                }
            } else if (t.target.tag == SV_SET) {
                for (size_t i = 0; i < kv->len; i++) {
                    (void)stone_set_insert(t.target, kv->data[i]);
                }
            }
            stone_tmp_flush(_tp);
            stone_release(t.kv_vec);
            continue;
        }

        StoneVal v = t.src;
        bool is_root = (t.dst_slot == &root_out);
        size_t _tp = stone_tmp_top;
        StoneVal cloned = v;

        switch (v.tag) {
            case SV_STR: {
                StoneStr *s = (StoneStr*)v.as.ptr;
                cloned = stone_str(s->data, s->len);
                break;
            }
            case SV_BYTES: {
                StoneBytes *b = (StoneBytes*)v.as.ptr;
                StoneBytes *nb = stone_bytes_alloc(b->len > 0 ? b->len : 16, false);
                nb->len = b->len;
                if (b->len > 0) memcpy(nb->data, b->data, b->len);
                cloned.tag = SV_BYTES;
                cloned.as.ptr = nb;
                break;
            }
            case SV_F64VEC: {
                StoneF64Vec *s = (StoneF64Vec*)v.as.ptr;
                cloned = stone_f64vec_with_cap(s->len);
                StoneF64Vec *d = (StoneF64Vec*)cloned.as.ptr;
                if (s->len > 0) memcpy(d->data, s->data, sizeof(double) * s->len);
                d->len = s->len;
                break;
            }
            case SV_I64VEC: {
                StoneI64Vec *s = (StoneI64Vec*)v.as.ptr;
                cloned = stone_i64vec_with_cap(s->len);
                StoneI64Vec *d = (StoneI64Vec*)cloned.as.ptr;
                if (s->len > 0) memcpy(d->data, s->data, sizeof(int64_t) * s->len);
                d->len = s->len;
                break;
            }
            case SV_PODVEC: {
                StonePodVec *s = (StonePodVec*)v.as.ptr;
                cloned = stone_podvec_with_cap(s->type_name, s->elem_size, s->box_elem, s->unbox_elem, s->len);
                StonePodVec *d = (StonePodVec*)cloned.as.ptr;
                if (s->len > 0) memcpy(d->data, s->data, s->elem_size * s->len);
                d->len = s->len;
                break;
            }
            case SV_VEC: {
                StoneVec *src = (StoneVec*)v.as.ptr;
                cloned = stone_vec_with_cap(src->len);
                StoneVec *dv = (StoneVec*)cloned.as.ptr;
                for (size_t i = 0; i < src->len; i++) dv->data[i] = stone_unit();
                dv->len = src->len;
                if (src->len > 0) {
                    if (sp + src->len > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + src->len) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    for (size_t i = src->len; i > 0; i--) {
                        size_t idx = i - 1;
                        stk[sp].kind = 0;
                        stk[sp].src = src->data[idx];
                        stk[sp].dst_slot = &dv->data[idx];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            case SV_TUPLE: {
                StoneTuple *tp = (StoneTuple*)v.as.ptr;
                cloned = stone_tuple(NULL, tp->len);
                StoneTuple *dt = (StoneTuple*)cloned.as.ptr;
                if (tp->len > 0) {
                    if (sp + tp->len > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + tp->len) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    for (size_t i = tp->len; i > 0; i--) {
                        size_t idx = i - 1;
                        stk[sp].kind = 0;
                        stk[sp].src = tp->items[idx];
                        stk[sp].dst_slot = &dt->items[idx];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            case SV_STRUCT: {
                StoneStruct *st = (StoneStruct*)v.as.ptr;
                if ((st->flags & 1ULL) == 0ULL) {
                    cloned = stone_struct_new_static(st->type_name, st->field_names, NULL, st->field_count);
                } else {
                    cloned = stone_struct_new(st->type_name, (const char**)(void*)st->field_names, NULL, st->field_count);
                }
                StoneStruct *dst = (StoneStruct*)cloned.as.ptr;
                if (st->field_count > 0) {
                    if (sp + st->field_count > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + st->field_count) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    for (size_t i = st->field_count; i > 0; i--) {
                        size_t idx = i - 1;
                        stk[sp].kind = 0;
                        stk[sp].src = st->fields[idx];
                        stk[sp].dst_slot = &dst->fields[idx];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            case SV_ENUM: {
                StoneEnum *en = (StoneEnum*)v.as.ptr;
                cloned = stone_enum(en->enum_name, en->variant_name, en->field_names, NULL, en->arg_count);
                StoneEnum *de = (StoneEnum*)cloned.as.ptr;
                if (en->arg_count > 0) {
                    if (sp + en->arg_count > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + en->arg_count) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    for (size_t i = en->arg_count; i > 0; i--) {
                        size_t idx = i - 1;
                        stk[sp].kind = 0;
                        stk[sp].src = en->args[idx];
                        stk[sp].dst_slot = &de->args[idx];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            case SV_MAP: {
                StoneMap *m = (StoneMap*)v.as.ptr;
                cloned = stone_map_new();
                if (m->len > 0) {
                    size_t slots = m->len * 2;
                    StoneVal kv_v = stone_vec_with_cap(slots);
                    stone_retain(kv_v);
                    StoneVec *kv = (StoneVec*)kv_v.as.ptr;
                    for (size_t i = 0; i < slots; i++) kv->data[i] = stone_unit();
                    kv->len = slots;
                    if (sp + slots + 1 > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + slots + 1) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    stk[sp].kind = 1;
                    stk[sp].src = stone_unit();
                    stk[sp].dst_slot = NULL;
                    stk[sp].target = cloned;
                    stk[sp].kv_vec = kv_v;
                    sp++;
                    size_t wi = 0;
                    for (size_t i = 0; i < m->item_len && wi + 1 < slots; i++) {
                        if (!m->items[i].alive) continue;
                        stk[sp].kind = 0;
                        stk[sp].src = m->items[i].key;
                        stk[sp].dst_slot = &kv->data[wi++];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                        stk[sp].kind = 0;
                        stk[sp].src = m->items[i].val;
                        stk[sp].dst_slot = &kv->data[wi++];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            case SV_SET: {
                StoneMap *m = (StoneMap*)v.as.ptr;
                cloned = stone_set_new();
                if (m->len > 0) {
                    size_t slots = m->len;
                    StoneVal kv_v = stone_vec_with_cap(slots);
                    stone_retain(kv_v);
                    StoneVec *kv = (StoneVec*)kv_v.as.ptr;
                    for (size_t i = 0; i < slots; i++) kv->data[i] = stone_unit();
                    kv->len = slots;
                    if (sp + slots + 1 > cap) {
                        size_t ncap = cap * 2;
                        while (ncap < sp + slots + 1) ncap *= 2;
                        StoneCloneTask *ns = (StoneCloneTask*)malloc(sizeof(StoneCloneTask) * ncap);
                        memcpy(ns, stk, sizeof(StoneCloneTask) * sp);
                        if (stk != sbuf) free(stk);
                        stk = ns;
                        cap = ncap;
                    }
                    stk[sp].kind = 1;
                    stk[sp].src = stone_unit();
                    stk[sp].dst_slot = NULL;
                    stk[sp].target = cloned;
                    stk[sp].kv_vec = kv_v;
                    sp++;
                    size_t wi = 0;
                    for (size_t i = 0; i < m->item_len && wi < slots; i++) {
                        if (!m->items[i].alive) continue;
                        stk[sp].kind = 0;
                        stk[sp].src = m->items[i].key;
                        stk[sp].dst_slot = &kv->data[wi++];
                        stk[sp].target = stone_unit();
                        stk[sp].kv_vec = stone_unit();
                        sp++;
                    }
                }
                break;
            }
            default:
                cloned = v;
                break;
        }

        if (is_root) {
            root_out = cloned;
        } else {
            *t.dst_slot = stone_retain_val(cloned);
            stone_tmp_flush(_tp);
        }
    }

    if (stk != sbuf) free(stk);
    return root_out;
}

/* BE-4: Deep-copy all mutable aggregate places on assignment/binding (preserves value semantics) */
static inline StoneVal stone_copy_place(StoneVal v) {
    if (v.tag == SV_STRUCT || v.tag == SV_TUPLE || v.tag == SV_VEC ||
        v.tag == SV_F64VEC || v.tag == SV_I64VEC || v.tag == SV_PODVEC ||
        v.tag == SV_BYTES || v.tag == SV_MAP || v.tag == SV_SET || v.tag == SV_ENUM) {
        return stone_clone(v);
    }
    return v;
}

/* KiCad Enabler: O(end_byte) direct UTF-8 str.slice (zero StoneVec allocation!) */
STONE_RT_FN StoneVal stone_slice(StoneVal base, int64_t start, int64_t end) {
    if (base.tag == SV_STR) {
        StoneStr *s = (StoneStr*)base.as.ptr;
        if (start < 0) start = 0;
        if (end >= 0 && start >= end) return stone_str("", 0);
        size_t pos = 0;
        int64_t ch_idx = 0;
        size_t start_b = s->len;
        size_t end_b = s->len;
        bool found_start = (start == 0);
        if (found_start) start_b = 0;
        while (pos < s->len) {
            if (end >= 0 && ch_idx == end) {
                end_b = pos;
                break;
            }
            if (!found_start && ch_idx == start) {
                start_b = pos;
                found_start = true;
            }
            unsigned char b0 = (unsigned char)s->data[pos];
            size_t step = 1;
            if (b0 < 0x80) step = 1;
            else if ((b0 & 0xE0) == 0xC0) step = 2;
            else if ((b0 & 0xF0) == 0xE0) step = 3;
            else if ((b0 & 0xF8) == 0xF0) step = 4;
            if (pos + step > s->len) step = s->len - pos;
            pos += step;
            ch_idx++;
        }
        if (!found_start) {
            if (ch_idx == start) start_b = pos;
            else return stone_str("", 0);
        }
        if (end >= 0 && ch_idx == end) end_b = pos;
        if (start_b >= end_b) return stone_str("", 0);
        return stone_str(s->data + start_b, end_b - start_b);
    }
    int64_t n = stone_len(base);
    if (start < 0) start = 0;
    if (end < 0 || end > n) end = n;
    if (start > end) start = end;
    size_t len = (size_t)(end - start);
    if (base.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)base.as.ptr;
        StoneVal out = stone_vec_with_cap(len);
        StoneVec *ov = (StoneVec*)out.as.ptr;
        for (size_t i = 0; i < len; i++) {
            ov->data[i] = stone_retain_val(v->data[start + (int64_t)i]);
        }
        ov->len = len;
        return out;
    }
    if (base.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)base.as.ptr;
        StoneVal out = stone_f64vec_with_cap(len);
        StoneF64Vec *ov = (StoneF64Vec*)out.as.ptr;
        if (len > 0) memcpy(ov->data, v->data + start, sizeof(double) * len);
        ov->len = len;
        return out;
    }
    if (base.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)base.as.ptr;
        StoneVal out = stone_i64vec_with_cap(len);
        StoneI64Vec *ov = (StoneI64Vec*)out.as.ptr;
        if (len > 0) memcpy(ov->data, v->data + start, sizeof(int64_t) * len);
        ov->len = len;
        return out;
    }
    if (base.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)base.as.ptr;
        StoneVal out = stone_podvec_with_cap(pv->type_name, pv->elem_size, pv->box_elem, pv->unbox_elem, len);
        StonePodVec *ov = (StonePodVec*)out.as.ptr;
        if (len > 0) memcpy(ov->data, pv->data + (size_t)start * pv->elem_size, pv->elem_size * len);
        ov->len = len;
        return out;
    }
    if (base.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)base.as.ptr;
        StoneBytes *nb = stone_bytes_alloc(len > 0 ? len : 16, false);
        nb->len = len;
        if (len > 0) memcpy(nb->data, b->data + start, len);
        StoneVal out; out.tag = SV_BYTES; out.as.ptr = nb;
        return out;
    }
    return stone_unit();
}

/* KiCad Enabler: O(end - start) direct byte-indexed UTF-8-validated str.slice_bytes */
STONE_RT_FN StoneVal stone_str_slice_bytes(StoneVal base, int64_t start, int64_t end) {
    if (base.tag != SV_STR) return stone_slice(base, start, end);
    StoneStr *s = (StoneStr*)base.as.ptr;
    int64_t n = (int64_t)s->len;
    if (start < 0) start = 0;
    if (start > n) start = n;
    if (end < 0 || end > n) end = n;
    if (start > end) start = end;
    size_t a = (size_t)start, b = (size_t)end;
    if ((a < s->len && (((unsigned char)s->data[a] & 0xC0) == 0x80)) ||
        (b < s->len && (((unsigned char)s->data[b] & 0xC0) == 0x80))) {
        fprintf(stderr, "Stone runtime error: bounds_check: slice_bytes not on UTF-8 boundary\n");
        exit(1);
    }
    return stone_str(s->data + a, b - a);
}

STONE_RT_FN void stone_push_slice_bytes(StoneVal col, StoneVal base, int64_t start, int64_t end) {
    if (STONE_LIKELY(base.tag == SV_STR)) {
        StoneStr *s = (StoneStr*)base.as.ptr;
        int64_t n = (int64_t)s->len;
        if (start < 0) start = 0;
        if (start > n) start = n;
        if (end < 0 || end > n) end = n;
        if (start > end) start = end;
        size_t a = (size_t)start, b = (size_t)end;
        if ((a < s->len && (((unsigned char)s->data[a] & 0xC0) == 0x80)) ||
            (b < s->len && (((unsigned char)s->data[b] & 0xC0) == 0x80))) {
            fprintf(stderr, "Stone runtime error: bounds_check: slice_bytes not on UTF-8 boundary\n");
            exit(1);
        }
        size_t len = b - a;
        if (len == 0) return;
        if (col.tag == SV_STR) {
            stone_str_append_raw((StoneStr*)col.as.ptr, s->data + a, len);
            return;
        } else if (col.tag == SV_BYTES) {
            StoneBytes *dst = (StoneBytes*)col.as.ptr;
            if (dst->len + len > dst->cap) {
                size_t nc = dst->cap ? dst->cap * 2 : 16;
                while (nc < dst->len + len) nc *= 2;
                stone_bytes_grow(dst, nc);
            }
            memcpy(dst->data + dst->len, s->data + a, len);
            dst->len += len;
            return;
        }
    }
    size_t _tp = stone_tmp_top;
    stone_push_str(col, stone_str_slice_bytes(base, start, end));
    stone_tmp_flush(_tp);
}

STONE_RT_FN int64_t stone_str_char_count(StoneVal v) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(v);
    size_t pos = 0;
    int64_t count = 0;
    while (pos < s->len) {
        (void)stone_utf8_decode_next(s->data, s->len, &pos);
        count++;
    }
    stone_tmp_flush(_tp);
    return count;
}

/* KiCad Enabler: O(1) cursor iterator for Vec/Set/Map/str/Bytes/Tuple/Range */
typedef struct StoneIter {
    StoneVal col;
    size_t pos;
    int64_t rcur;
    int64_t rend;
    bool rincl;
    bool done;
} StoneIter;

static inline StoneIter stone_iter_begin(StoneVal col) {
    StoneIter it;
    it.col = col;
    it.pos = 0;
    it.rcur = 0;
    it.rend = 0;
    it.rincl = false;
    it.done = false;
    if (col.tag == SV_RANGE) {
        StoneRange *r = (StoneRange*)col.as.ptr;
        it.rcur = r->start;
        it.rend = r->end;
        it.rincl = r->inclusive;
        if (r->inclusive ? (r->start > r->end) : (r->start >= r->end)) it.done = true;
    }
    return it;
}

static inline bool stone_iter_next(StoneIter *it, StoneVal *out) {
    if (it->done) return false;
    switch (it->col.tag) {
        case SV_VEC: {
            StoneVec *v = (StoneVec*)it->col.as.ptr;
            if (it->pos >= v->len) { it->done = true; return false; }
            *out = v->data[it->pos++];
            return true;
        }
        case SV_F64VEC: {
            StoneF64Vec *v = (StoneF64Vec*)it->col.as.ptr;
            if (it->pos >= v->len) { it->done = true; return false; }
            *out = stone_float(v->data[it->pos++]);
            return true;
        }
        case SV_I64VEC: {
            StoneI64Vec *v = (StoneI64Vec*)it->col.as.ptr;
            if (it->pos >= v->len) { it->done = true; return false; }
            *out = stone_int(v->data[it->pos++]);
            return true;
        }
        case SV_PODVEC: {
            StonePodVec *v = (StonePodVec*)it->col.as.ptr;
            if (it->pos >= v->len) { it->done = true; return false; }
            *out = v->box_elem(v->data + (it->pos++) * v->elem_size);
            return true;
        }
        case SV_BYTES: {
            StoneBytes *b = (StoneBytes*)it->col.as.ptr;
            if (it->pos >= b->len) { it->done = true; return false; }
            *out = stone_int((int64_t)b->data[it->pos++]);
            return true;
        }
        case SV_TUPLE: {
            StoneTuple *t = (StoneTuple*)it->col.as.ptr;
            if (it->pos >= t->len) { it->done = true; return false; }
            *out = t->items[it->pos++];
            return true;
        }
        case SV_STR: {
            StoneStr *s = (StoneStr*)it->col.as.ptr;
            if (it->pos >= s->len) { it->done = true; return false; }
            uint32_t cp = stone_utf8_decode_next(s->data, s->len, &it->pos);
            *out = stone_char((int64_t)cp);
            return true;
        }
        case SV_SET: {
            StoneMap *m = (StoneMap*)it->col.as.ptr;
            while (it->pos < m->item_len) {
                StoneMapItem *e = &m->items[it->pos++];
                if (e->alive) {
                    *out = e->key;
                    return true;
                }
            }
            it->done = true;
            return false;
        }
        case SV_MAP: {
            StoneMap *m = (StoneMap*)it->col.as.ptr;
            while (it->pos < m->item_len) {
                StoneMapItem *e = &m->items[it->pos++];
                if (e->alive) {
                    StoneVal pair[2] = { e->key, e->val };
                    *out = stone_tuple(pair, 2);
                    return true;
                }
            }
            it->done = true;
            return false;
        }
        case SV_RANGE: {
            if (it->rincl) {
                *out = stone_int(it->rcur);
                if (it->rcur == it->rend) it->done = true;
                else it->rcur = (int64_t)((uint64_t)it->rcur + 1ULL);
                return true;
            } else {
                if (it->rcur >= it->rend) { it->done = true; return false; }
                *out = stone_int(it->rcur);
                it->rcur = (int64_t)((uint64_t)it->rcur + 1ULL);
                return true;
            }
        }
        default:
            it->done = true;
            return false;
    }
}

STONE_RT_FN int64_t stone_iter_len(StoneVal col) {
    if (col.tag == SV_STR) return stone_str_char_count(col);
    return stone_len(col);
}

STONE_RT_FN StoneVal stone_iter_get(StoneVal col, int64_t idx) {
    if (col.tag == SV_VEC) return ((StoneVec*)col.as.ptr)->data[idx];
    if (col.tag == SV_F64VEC) return stone_float(((StoneF64Vec*)col.as.ptr)->data[idx]);
    if (col.tag == SV_I64VEC) return stone_int(((StoneI64Vec*)col.as.ptr)->data[idx]);
    if (col.tag == SV_PODVEC) {
        StonePodVec *pv = (StonePodVec*)col.as.ptr;
        return pv->box_elem(pv->data + (size_t)idx * pv->elem_size);
    }
    if (col.tag == SV_RANGE) return stone_int(((StoneRange*)col.as.ptr)->start + idx);
    if (col.tag == SV_STR) return stone_str_char_at((StoneStr*)col.as.ptr, idx);
    if (col.tag == SV_BYTES) return stone_int((int64_t)((StoneBytes*)col.as.ptr)->data[idx]);
    if (col.tag == SV_TUPLE) return stone_tuple_get(col, (size_t)idx);
    if (col.tag == SV_SET) {
        StoneMap *m = (StoneMap*)col.as.ptr;
        int64_t seen = 0;
        for (size_t i = 0; i < m->item_len; i++) {
            if (m->items[i].alive) {
                if (seen == idx) return m->items[i].key;
                seen++;
            }
        }
    }
    if (col.tag == SV_MAP) {
        StoneMap *m = (StoneMap*)col.as.ptr;
        int64_t seen = 0;
        for (size_t i = 0; i < m->item_len; i++) {
            if (m->items[i].alive) {
                if (seen == idx) {
                    StoneVal pair[2] = { m->items[i].key, m->items[i].val };
                    return stone_tuple(pair, 2);
                }
                seen++;
            }
        }
    }
    return stone_unit();
}

/* === String Utility Methods === */
STONE_RT_FN bool stone_str_starts_with(StoneVal a, StoneVal b) {
    size_t _tp = stone_tmp_top;
    StoneStr *sa = stone_val_to_str(a), *sb = stone_val_to_str(b);
    bool ok = sa->len >= sb->len && memcmp(sa->data, sb->data, sb->len) == 0;
    stone_tmp_flush(_tp);
    return ok;
}

STONE_RT_FN bool stone_str_ends_with(StoneVal a, StoneVal b) {
    size_t _tp = stone_tmp_top;
    StoneStr *sa = stone_val_to_str(a), *sb = stone_val_to_str(b);
    bool ok = sa->len >= sb->len && memcmp(sa->data + sa->len - sb->len, sb->data, sb->len) == 0;
    stone_tmp_flush(_tp);
    return ok;
}

STONE_RT_FN StoneVal stone_str_trim(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    size_t start = 0, end = s->len;
    while (start < end && isspace((unsigned char)s->data[start])) start++;
    while (end > start && isspace((unsigned char)s->data[end - 1])) end--;
    return stone_str(s->data + start, end - start);
}

STONE_RT_FN StoneVal stone_str_trim_start(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    size_t start = 0;
    while (start < s->len && isspace((unsigned char)s->data[start])) start++;
    return stone_str(s->data + start, s->len - start);
}

STONE_RT_FN StoneVal stone_str_trim_end(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    size_t end = s->len;
    while (end > 0 && isspace((unsigned char)s->data[end - 1])) end--;
    return stone_str(s->data, end);
}

STONE_RT_FN StoneVal stone_str_to_upper(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    StoneVal out = stone_str(s->data, s->len);
    StoneStr *o = (StoneStr*)out.as.ptr;
    for (size_t i = 0; i < o->len; i++) o->data[i] = (char)toupper((unsigned char)o->data[i]);
    return out;
}

STONE_RT_FN StoneVal stone_str_to_lower(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    StoneVal out = stone_str(s->data, s->len);
    StoneStr *o = (StoneStr*)out.as.ptr;
    for (size_t i = 0; i < o->len; i++) o->data[i] = (char)tolower((unsigned char)o->data[i]);
    return out;
}

STONE_RT_FN StoneVal stone_str_split(StoneVal a, StoneVal sep) {
    StoneVal out = stone_vec_new();
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(a);
    StoneStr *sp = stone_val_to_str(sep);
    if (sp->len == 0) {
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str(s->data, s->len));
        stone_tmp_flush(_tpi);
        stone_tmp_flush(_tp);
        return out;
    }
    const char *p = s->data;
    const char *found;
    while ((found = strstr(p, sp->data)) != NULL) {
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str(p, (size_t)(found - p)));
        stone_tmp_flush(_tpi);
        p = found + sp->len;
    }
    {
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str(p, (size_t)(s->data + s->len - p)));
        stone_tmp_flush(_tpi);
    }
    stone_tmp_flush(_tp);
    return out;
}

STONE_RT_FN StoneVal stone_str_lines(StoneVal a) {
    StoneVal out = stone_vec_new();
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(a);
    if (s->len == 0) { stone_tmp_flush(_tp); return out; }
    size_t start = 0;
    for (size_t i = 0; i < s->len; i++) {
        if (s->data[i] == '\n') {
            size_t end = (i > start && s->data[i - 1] == '\r') ? i - 1 : i;
            size_t _tpi = stone_tmp_top;
            stone_vec_push(out, stone_str(s->data + start, end - start));
            stone_tmp_flush(_tpi);
            start = i + 1;
        }
    }
    if (start < s->len) {
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str(s->data + start, s->len - start));
        stone_tmp_flush(_tpi);
    }
    stone_tmp_flush(_tp);
    return out;
}

STONE_RT_FN StoneVal stone_str_chars(StoneVal a) {
    StoneVal out = stone_vec_new();
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(a);
    size_t pos = 0;
    while (pos < s->len) {
        uint32_t cp = stone_utf8_decode_next(s->data, s->len, &pos);
        stone_vec_push(out, stone_char((int64_t)cp));
    }
    stone_tmp_flush(_tp);
    return out;
}

STONE_RT_FN STONE_COLD int64_t stone_str_byte_slow(StoneVal a, int64_t idx) {
    size_t _tp = stone_tmp_top;
    StoneStr *s = stone_val_to_str(a);
    if (STONE_UNLIKELY((uint64_t)idx >= (uint64_t)s->len)) {
        stone_bounds_fail("str.byte", idx, s->len);
    }
    int64_t b = (int64_t)(unsigned char)s->data[idx];
    stone_tmp_flush(_tp);
    return b;
}

static inline int64_t stone_str_byte(StoneVal a, int64_t idx) {
    if (STONE_LIKELY(a.tag == SV_STR)) {
        StoneStr *s = (StoneStr*)a.as.ptr;
        if (STONE_UNLIKELY((uint64_t)idx >= (uint64_t)s->len)) {
            stone_bounds_fail("str.byte", idx, s->len);
        }
        return (int64_t)(unsigned char)s->data[(size_t)idx];
    }
    return stone_str_byte_slow(a, idx);
}

STONE_RT_FN StoneVal stone_str_replace(StoneVal a, StoneVal from, StoneVal to) {
    size_t _tp = stone_tmp_top;
    StoneVal parts = stone_str_split(a, from);
    StoneVal out = stone_retain_val(stone_vec_join(parts, to));
    stone_tmp_flush(_tp);
    stone_tmp_push_val(out);
    return out;
}

STONE_RT_FN StoneVal stone_str_repeat(StoneVal a, int64_t n) {
    if (n <= 0) return stone_str("", 0);
    StoneStr *s = stone_val_to_str(a);
    size_t total = s->len * (size_t)n;
    StoneStr *r = stone_str_alloc(total + 1);
    r->len = total;
    for (int64_t i = 0; i < n; i++) {
        if (s->len > 0) memcpy(r->data + (size_t)i * s->len, s->data, s->len);
    }
    r->data[total] = '\0';
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

STONE_RT_FN StoneVal stone_parse_i64(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    const char *p = s->data;
    while (*p && isspace((unsigned char)*p)) p++;
    char *end = NULL;
    errno = 0;
    long long val = strtoll(p, &end, 10);
    while (end && *end && isspace((unsigned char)*end)) end++;
    if (errno == 0 && end != p && *end == '\0') return stone_ok(stone_int((int64_t)val));
    return stone_err(stone_str_cstr("invalid integer"));
}

STONE_RT_FN StoneVal stone_parse_f64(StoneVal a) {
    StoneStr *s = stone_val_to_str(a);
    const char *p = s->data;
    while (*p && isspace((unsigned char)*p)) p++;
    char *end = NULL;
    errno = 0;
    double val = strtod(p, &end);
    while (end && *end && isspace((unsigned char)*end)) end++;
    if (errno == 0 && end != p && *end == '\0') return stone_ok(stone_float(val));
    return stone_err(stone_str_cstr("invalid float"));
}

/* === Offices: Stdio, Clock, Env, Fs, Random, Tape, Net, Media, JSON === */
STONE_RT_FN StoneVal stone_stdio_read_line(void) {
    StoneStr *r = stone_str_alloc(256);
    char chunk[4096];
    bool got_any = false;
    while (fgets(chunk, sizeof(chunk), stdin) != NULL) {
        got_any = true;
        size_t n = strlen(chunk);
        bool has_nl = (n > 0 && chunk[n - 1] == '\n');
        stone_str_append_raw(r, chunk, n);
        if (has_nl) break;
    }
    if (got_any) {
        while (r->len > 0 && (r->data[r->len - 1] == '\n' || r->data[r->len - 1] == '\r')) {
            r->len--;
        }
        r->data[r->len] = '\0';
    }
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

#define STONE_FIXED_CLOCK_MAX_DEPTH 32

static STONE_TLS int64_t stone_fixed_clock_ms[STONE_FIXED_CLOCK_MAX_DEPTH];
static STONE_TLS int stone_fixed_clock_depth = 0;

static inline int64_t stone_fixed_clock_current_ms(void) {
    int idx = stone_fixed_clock_depth - 1;
    if (idx < 0) return 0LL;
    if (idx >= STONE_FIXED_CLOCK_MAX_DEPTH) idx = STONE_FIXED_CLOCK_MAX_DEPTH - 1;
    return stone_fixed_clock_ms[idx];
}

STONE_RT_FN void stone_clock_push_fixed(int64_t ms) {
    int slot = stone_fixed_clock_depth;
    stone_fixed_clock_depth++;
    if (slot >= 0 && slot < STONE_FIXED_CLOCK_MAX_DEPTH) {
        stone_fixed_clock_ms[slot] = ms;
    }
}

STONE_RT_FN void stone_clock_pop_fixed(void) {
    if (stone_fixed_clock_depth > 0) {
        stone_fixed_clock_depth--;
    }
}

STONE_RT_FN void stone_clock_advance_ms(int64_t delta_ms) {
    if (stone_fixed_clock_depth <= 0) return;
    int idx = stone_fixed_clock_depth - 1;
    if (idx >= STONE_FIXED_CLOCK_MAX_DEPTH) idx = STONE_FIXED_CLOCK_MAX_DEPTH - 1;
    int64_t cur = stone_fixed_clock_ms[idx];
    if (delta_ms > 0 && cur > INT64_MAX - delta_ms) {
        stone_fixed_clock_ms[idx] = INT64_MAX;
    } else if (delta_ms < 0 && cur < INT64_MIN - delta_ms) {
        stone_fixed_clock_ms[idx] = INT64_MIN;
    } else {
        stone_fixed_clock_ms[idx] = cur + delta_ms;
    }
}

STONE_RT_FN int64_t stone_clock_now_ns(void) {
    if (stone_fixed_clock_depth > 0) {
        int64_t ms = stone_fixed_clock_current_ms();
        if (ms > INT64_MAX / 1000000LL) return INT64_MAX;
        if (ms < INT64_MIN / 1000000LL) return INT64_MIN;
        return ms * 1000000LL;
    }
#ifdef _WIN32
    FILETIME ft;
    ULARGE_INTEGER uli;
    GetSystemTimeAsFileTime(&ft);
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    const uint64_t epoch_diff_100ns = 116444736000000000ULL;
    if (uli.QuadPart < epoch_diff_100ns) return 0LL;
    return (int64_t)((uli.QuadPart - epoch_diff_100ns) * 100ULL);
#elif defined(__wasm__)
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
        return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
    }
    return 0LL;
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
#endif
}
STONE_RT_FN int64_t stone_clock_monotonic_ns(void) {
    if (stone_fixed_clock_depth > 0) {
        int64_t ms = stone_fixed_clock_current_ms();
        if (ms > INT64_MAX / 1000000LL) return INT64_MAX;
        if (ms < INT64_MIN / 1000000LL) return INT64_MIN;
        return ms * 1000000LL;
    }
    int64_t ns = stone_monotonic_ns();
    return ns > 0 ? ns : 0LL;
}
STONE_RT_FN int64_t stone_clock_now_us(void) {
    if (stone_fixed_clock_depth > 0) {
        int64_t ms = stone_fixed_clock_current_ms();
        if (ms > INT64_MAX / 1000LL) return INT64_MAX;
        if (ms < INT64_MIN / 1000LL) return INT64_MIN;
        return ms * 1000LL;
    }
    return stone_clock_now_ns() / 1000LL;
}
STONE_RT_FN int64_t stone_clock_now_ms(void) {
    if (stone_fixed_clock_depth > 0) {
        return stone_fixed_clock_current_ms();
    }
    return stone_clock_now_ns() / 1000000LL;
}
STONE_RT_FN int64_t stone_clock_unix_secs(void) {
    if (stone_fixed_clock_depth > 0) {
        return stone_fixed_clock_current_ms() / 1000LL;
    }
    return (int64_t)time(NULL);
}
STONE_RT_FN void stone_clock_sleep_ms(int64_t ms) {
    if (stone_fixed_clock_depth > 0) {
        if (ms > 0) {
            stone_clock_advance_ms(ms);
        }
        return;
    }
    if (ms <= 0) return;
#ifdef _WIN32
    while (ms > 0) {
        DWORD chunk = (ms > 0x7fffffffLL) ? 0x7fffffffUL : (DWORD)ms;
        Sleep(chunk);
        ms -= (int64_t)chunk;
    }
#elif defined(__wasm__)
    (void)ms;
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

STONE_RT_FN StoneVal stone_env_args(void) {
    StoneVal v = stone_vec_with_cap((size_t)(stone_argc > 0 ? stone_argc : 1));
    for (int i = 0; i < stone_argc; i++) {
        size_t _tp = stone_tmp_top;
        stone_vec_push(v, stone_str_cstr(stone_argv[i]));
        stone_tmp_flush(_tp);
    }
    return v;
}

STONE_RT_FN StoneVal stone_env_arg(int64_t idx) {
    if (idx >= 0 && idx < (int64_t)stone_argc) {
        return stone_some(stone_str_cstr(stone_argv[idx]));
    }
    return stone_none();
}

STONE_RT_FN StoneVal stone_env_get(StoneVal k) {
    StoneStr *ks = stone_val_to_str(k);
    const char *val = getenv(ks->data);
    return val ? stone_some(stone_str_cstr(val)) : stone_none();
}

STONE_RT_FN void stone_env_set(StoneVal k, StoneVal v) {
    StoneStr *ks = stone_val_to_str(k);
    StoneStr *vs = stone_val_to_str(v);
#ifdef _WIN32
    (void)_putenv_s(ks->data, vs->data);
#elif defined(__wasm__)
    (void)ks; (void)vs;
#else
    setenv(ks->data, vs->data, 1);
#endif
}

STONE_RT_FN StoneVal stone_env_cwd(void) {
    char buf[4096];
    if (stone_getcwd(buf, sizeof(buf))) return stone_str_cstr(buf);
    return stone_str("", 0);
}

static bool stone_fs_mkdir_all_cstr(const char *path) {
    if (!path || path[0] == '\0') return true;
    size_t len = strlen(path);
    char *tmp = (char*)malloc(len + 1);
    memcpy(tmp, path, len + 1);
    for (size_t i = 1; i < len; i++) {
#ifdef _WIN32
        if (tmp[i] == '/' || tmp[i] == '\\') {
            if (i == 2 && tmp[1] == ':') continue;
            char saved = tmp[i];
            tmp[i] = '\0';
            if (tmp[0] != '\0') (void)stone_mkdir_raw(tmp);
            tmp[i] = saved;
        }
#else
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            if (tmp[0] != '\0') (void)stone_mkdir_raw(tmp);
            tmp[i] = '/';
        }
#endif
    }
    bool ok = (stone_mkdir_raw(tmp) == 0 || errno == EEXIST);
    free(tmp);
    return ok;
}

#define STONE_MEMFS_MAX_DEPTH 32
#define STONE_MEMFS_ROOT_CAP 512

static STONE_TLS char stone_memfs_roots[STONE_MEMFS_MAX_DEPTH][STONE_MEMFS_ROOT_CAP];
static STONE_TLS int stone_memfs_depth = 0;

static inline bool stone_memfs_is_sep(char c) {
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

STONE_RT_FN void stone_memfs_push(const char *root) {
    int slot = stone_memfs_depth;
    stone_memfs_depth++;
    if (slot < 0 || slot >= STONE_MEMFS_MAX_DEPTH) return;
    if (!root || root[0] == '\0') {
        if (slot > 0) {
            memcpy(stone_memfs_roots[slot], stone_memfs_roots[slot - 1], STONE_MEMFS_ROOT_CAP);
        } else {
            stone_memfs_roots[slot][0] = '\0';
        }
        return;
    }
    size_t len = strlen(root);
    while (len > 1 && stone_memfs_is_sep(root[len - 1])) {
#ifdef _WIN32
        if (len == 3 && root[1] == ':') break;
#endif
        len--;
    }
    if (len >= STONE_MEMFS_ROOT_CAP) {
        len = STONE_MEMFS_ROOT_CAP - 1;
    }
    memcpy(stone_memfs_roots[slot], root, len);
    stone_memfs_roots[slot][len] = '\0';
    (void)stone_fs_mkdir_all_cstr(stone_memfs_roots[slot]);
}

STONE_RT_FN void stone_memfs_pop(void) {
    if (stone_memfs_depth > 0) {
        stone_memfs_depth--;
        if (stone_memfs_depth < STONE_MEMFS_MAX_DEPTH) {
            stone_memfs_roots[stone_memfs_depth][0] = '\0';
        }
    }
}

static const char *stone_memfs_resolve(const char *path, char *out, size_t cap) {
    if (stone_memfs_depth <= 0 || !path || !out || cap == 0) return path;
    int top_idx = stone_memfs_depth - 1;
    if (top_idx >= STONE_MEMFS_MAX_DEPTH) top_idx = STONE_MEMFS_MAX_DEPTH - 1;
    const char *root = stone_memfs_roots[top_idx];
    if (root[0] == '\0') return path;

    size_t root_len = strlen(root);
    if (root_len >= cap) {
        memcpy(out, root, cap - 1);
        out[cap - 1] = '\0';
        return out;
    }
    memcpy(out, root, root_len);
    size_t base_pos = root_len;
    size_t pos = root_len;

    const char *p = path;
#ifdef _WIN32
    if (isalpha((unsigned char)p[0]) && p[1] == ':') {
        p += 2;
    }
#endif
    while (*p != '\0') {
        while (stone_memfs_is_sep(*p)) p++;
        if (*p == '\0') break;
        const char *seg = p;
        while (*p != '\0' && !stone_memfs_is_sep(*p)) p++;
        size_t slen = (size_t)(p - seg);
        if (slen == 1 && seg[0] == '.') {
            continue;
        }
        if (slen == 2 && seg[0] == '.' && seg[1] == '.') {
            if (pos > base_pos) {
                while (pos > base_pos && !stone_memfs_is_sep(out[pos - 1])) {
                    pos--;
                }
                if (pos > base_pos && stone_memfs_is_sep(out[pos - 1])) {
                    pos--;
                }
            }
            continue;
        }
        bool need_sep = (pos > 0 && !stone_memfs_is_sep(out[pos - 1]));
        size_t add_len = slen + (need_sep ? 1 : 0);
        if (pos + add_len >= cap) {
            break;
        }
        if (need_sep) {
            out[pos++] = '/';
        }
        memcpy(out + pos, seg, slen);
        pos += slen;
    }
    out[pos] = '\0';
    return out;
}

static void stone_fs_ensure_parent(const char *path) {
    if (!path) return;
    const char *slash = strrchr(path, '/');
#ifdef _WIN32
    const char *bslash = strrchr(path, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
#endif
    if (slash && slash > path) {
        size_t plen = (size_t)(slash - path);
        char *dir = (char*)malloc(plen + 1);
        memcpy(dir, path, plen);
        dir[plen] = '\0';
        (void)stone_fs_mkdir_all_cstr(dir);
        free(dir);
    }
}

STONE_RT_FN StoneVal stone_fs_read_text(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    FILE *f = fopen(rp, "rb");
    if (!f) stone_fail(stone_str_cstr("Fs.read_text: unable to open file"));
    stone_stat_t st;
    if (stone_fstat_file(f, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 0) {
        size_t len = (size_t)st.st_size;
        StoneStr *s = stone_str_alloc(len + 1);
        size_t got = 0;
        while (got < len) {
            size_t r = fread(s->data + got, 1, len - got, f);
            if (r == 0) break;
            got += r;
        }
        s->len = got;
        s->data[got] = '\0';
        fclose(f);
        StoneVal out;
        out.tag = SV_STR;
        out.as.ptr = s;
        return out;
    }
    StoneStr *s = stone_str_alloc(4096);
    char chunk[4096];
    size_t r;
    while ((r = fread(chunk, 1, sizeof(chunk), f)) > 0) {
        stone_str_append_raw(s, chunk, r);
    }
    fclose(f);
    StoneVal out;
    out.tag = SV_STR;
    out.as.ptr = s;
    return out;
}

STONE_RT_FN bool stone_fs_write_text(StoneVal path, StoneVal content) {
    StoneStr *ps = stone_val_to_str(path);
    StoneStr *cs = stone_val_to_str(content);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_fs_ensure_parent(rp);
    FILE *f = fopen(rp, "wb");
    if (!f) return false;
    size_t wr = fwrite(cs->data, 1, cs->len, f);
    fclose(f);
    return wr == cs->len;
}

STONE_RT_FN bool stone_fs_append_text(StoneVal path, StoneVal content) {
    StoneStr *ps = stone_val_to_str(path);
    StoneStr *cs = stone_val_to_str(content);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_fs_ensure_parent(rp);
    FILE *f = fopen(rp, "ab");
    if (!f) return false;
    size_t wr = fwrite(cs->data, 1, cs->len, f);
    fclose(f);
    return wr == cs->len;
}

static StoneVal stone_fs_read_bytes_stdio(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) stone_fail(stone_str_cstr("Fs.read_bytes: unable to open file"));
    stone_stat_t st;
    if (stone_fstat_file(f, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 0) {
        size_t len = (size_t)st.st_size;
        StoneBytes *b = stone_bytes_alloc(len > 0 ? len : 1, false);
        size_t got = 0;
        while (got < len) {
            size_t r = fread(b->data + got, 1, len - got, f);
            if (r == 0) break;
            got += r;
        }
        b->len = got;
        fclose(f);
        StoneVal out;
        out.tag = SV_BYTES;
        out.as.ptr = b;
        return out;
    }
    StoneBytes *b = stone_bytes_alloc(4096, false);
    uint8_t chunk[4096];
    size_t r;
    while ((r = fread(chunk, 1, sizeof(chunk), f)) > 0) {
        if (b->len + r > b->cap) {
            size_t nc = b->cap ? b->cap * 2 : 4096;
            while (nc < b->len + r) nc *= 2;
            stone_bytes_grow(b, nc);
        }
        memcpy(b->data + b->len, chunk, r);
        b->len += r;
    }
    fclose(f);
    StoneVal out;
    out.tag = SV_BYTES;
    out.as.ptr = b;
    return out;
}

STONE_RT_FN StoneVal stone_fs_read_bytes(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
#ifdef _WIN32
    return stone_fs_read_bytes_stdio(rp);
#elif defined(__wasm__)
    return stone_fs_read_bytes_stdio(rp);
#else
    (void)stone_fs_read_bytes_stdio;
    int fd = open(rp, O_RDONLY);
    if (fd < 0) stone_fail(stone_str_cstr("Fs.read_bytes: unable to open file"));
    struct stat st;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 0) {
        size_t len = (size_t)st.st_size;
        if (len >= 65536) {
            void *mapped = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
            if (mapped != MAP_FAILED) {
                close(fd);
                StoneBytes *b = (StoneBytes*)malloc(sizeof(StoneBytes));
                b->len = len;
                b->cap = len;
                b->data = (uint8_t*)mapped;
                b->is_mmap = true;
                stone_gc_register(&b->hdr, GC_BYTES, sizeof(StoneBytes) + len);
                StoneVal out;
                out.tag = SV_BYTES;
                out.as.ptr = b;
                return out;
            }
        }
        StoneBytes *b = stone_bytes_alloc(len > 0 ? len : 1, false);
        size_t got = 0;
        while (got < len) {
            ssize_t r = read(fd, b->data + got, len - got);
            if (r <= 0) break;
            got += (size_t)r;
        }
        b->len = got;
        close(fd);
        StoneVal out;
        out.tag = SV_BYTES;
        out.as.ptr = b;
        return out;
    }
    StoneBytes *b = stone_bytes_alloc(4096, false);
    uint8_t chunk[4096];
    ssize_t r;
    while ((r = read(fd, chunk, sizeof(chunk))) > 0) {
        size_t nr = (size_t)r;
        if (b->len + nr > b->cap) {
            size_t nc = b->cap ? b->cap * 2 : 4096;
            while (nc < b->len + nr) nc *= 2;
            stone_bytes_grow(b, nc);
        }
        memcpy(b->data + b->len, chunk, nr);
        b->len += nr;
    }
    close(fd);
    StoneVal out;
    out.tag = SV_BYTES;
    out.as.ptr = b;
    return out;
#endif
}

STONE_RT_FN bool stone_fs_write_bytes(StoneVal path, StoneVal bytes) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_fs_ensure_parent(rp);
    FILE *f = fopen(rp, "wb");
    if (!f) return false;
    bool ok = false;
    if (bytes.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)bytes.as.ptr;
        ok = fwrite(b->data, 1, b->len, f) == b->len;
    } else if (bytes.tag == SV_STR) {
        StoneStr *s = (StoneStr*)bytes.as.ptr;
        ok = fwrite(s->data, 1, s->len, f) == s->len;
    } else if (bytes.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)bytes.as.ptr;
        ok = true;
        for (size_t i = 0; i < v->len; i++) {
            uint8_t byte = (uint8_t)(v->data[i] & 0xff);
            if (fwrite(&byte, 1, 1, f) != 1) { ok = false; break; }
        }
    } else if (bytes.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)bytes.as.ptr;
        ok = true;
        for (size_t i = 0; i < v->len; i++) {
            uint8_t byte = (uint8_t)(stone_as_i64(v->data[i]) & 0xff);
            if (fwrite(&byte, 1, 1, f) != 1) { ok = false; break; }
        }
    }
    fclose(f);
    return ok;
}

STONE_RT_FN bool stone_fs_exists(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_stat_t st;
    return stone_stat_path(rp, &st) == 0;
}

STONE_RT_FN bool stone_fs_is_dir(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_stat_t st;
    return stone_stat_path(rp, &st) == 0 && S_ISDIR(st.st_mode);
}

STONE_RT_FN bool stone_fs_is_file(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_stat_t st;
    return stone_stat_path(rp, &st) == 0 && S_ISREG(st.st_mode);
}

STONE_RT_FN bool stone_fs_mkdir(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    return stone_mkdir_raw(rp) == 0 || errno == EEXIST;
}

STONE_RT_FN bool stone_fs_mkdir_all(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    return stone_fs_mkdir_all_cstr(rp);
}

STONE_RT_FN bool stone_fs_remove(StoneVal path) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    return remove(rp) == 0;
}

STONE_RT_FN bool stone_fs_rename(StoneVal old_path, StoneVal new_path) {
    size_t _tp = stone_tmp_top;
    StoneStr *op = stone_val_to_str(old_path);
    StoneStr *np = stone_val_to_str(new_path);
    char obuf[4096];
    char nbuf[4096];
    const char *rop = stone_memfs_resolve(op->data, obuf, sizeof(obuf));
    const char *rnp = stone_memfs_resolve(np->data, nbuf, sizeof(nbuf));
    stone_fs_ensure_parent(rnp);
#if defined(_WIN32) && defined(MOVEFILE_REPLACE_EXISTING)
    bool ok = (MoveFileExA(rop, rnp, MOVEFILE_REPLACE_EXISTING) != 0);
#elif defined(_WIN32)
    (void)remove(rnp);
    bool ok = (rename(rop, rnp) == 0);
#else
    bool ok = (rename(rop, rnp) == 0);
#endif
    stone_tmp_flush(_tp);
    return ok;
}

STONE_RT_FN StoneVal stone_fs_list_dir(StoneVal path) {
    StoneVal out = stone_vec_new();
    size_t _tp = stone_tmp_top;
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
#ifdef _WIN32
    size_t plen = strlen(rp);
    char *pattern = (char*)malloc(plen + 3);
    if (!pattern) { stone_tmp_flush(_tp); return out; }
    memcpy(pattern, rp, plen);
    if (plen > 0 && pattern[plen - 1] != '/' && pattern[plen - 1] != '\\') {
        pattern[plen++] = '\\';
    }
    pattern[plen++] = '*';
    pattern[plen] = '\0';
    stone_tmp_flush(_tp);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str_cstr(fd.cFileName));
        stone_tmp_flush(_tpi);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(rp);
    stone_tmp_flush(_tp);
    if (!d) return out;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        size_t _tpi = stone_tmp_top;
        stone_vec_push(out, stone_str_cstr(ent->d_name));
        stone_tmp_flush(_tpi);
    }
    closedir(d);
#endif
    stone_vec_sort(out);
    return out;
}

STONE_RT_TLS_VAR uint64_t stone_rng_state = 0x243f6a8885a308d3ULL;
STONE_RT_FN int64_t stone_rand_i64(void) {
    uint64_t z = (stone_rng_state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return (int64_t)(z ^ (z >> 31));
}
STONE_RT_FN double stone_rand_f64(void) {
    uint64_t r = (uint64_t)stone_rand_i64();
    return (double)(r >> 11) * (1.0 / 9007199254740992.0);
}
STONE_RT_FN int64_t stone_rand_range(int64_t lo, int64_t hi) {
    if (hi <= lo) return lo;
    uint64_t span = (uint64_t)hi - (uint64_t)lo;
    return (int64_t)((uint64_t)lo + ((uint64_t)stone_rand_i64() % span));
}

/* TOOL-P1-7: Deterministic Tape PRNG runtime (unblocks pkg/csv & canon/verify native builds) */
STONE_RT_FN StoneVal stone_tape_new(uint64_t seed) {
    static const char *const fnames[2] = { "state", "seed" };
    StoneVal fvals[2] = { stone_uint(seed ? seed : 0x243f6a8885a308d3ULL), stone_uint(seed) };
    return stone_struct_new_static("Tape", fnames, fvals, 2);
}

STONE_RT_FN uint64_t stone_tape_next_u64(StoneVal tape) {
    if (tape.tag == SV_STRUCT) {
        StoneStruct *st = (StoneStruct*)tape.as.ptr;
        if (st->field_count >= 1) {
            uint64_t s = stone_as_u64(st->fields[0]) + 0x9e3779b97f4a7c15ULL;
            st->fields[0] = stone_uint(s);
            uint64_t z = s;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return z ^ (z >> 31);
        }
    }
    return (uint64_t)stone_rand_i64();
}

STONE_RT_FN double stone_tape_next_f64(StoneVal tape) {
    uint64_t r = stone_tape_next_u64(tape);
    return (double)(r >> 11) * (1.0 / 9007199254740992.0);
}

STONE_RT_FN int64_t stone_tape_range_i64(StoneVal tape, int64_t lo, int64_t hi) {
    if (hi <= lo) return lo;
    uint64_t span = (uint64_t)hi - (uint64_t)lo;
    return (int64_t)((uint64_t)lo + (stone_tape_next_u64(tape) % span));
}

STONE_RT_FN int64_t stone_tape_range_inclusive(StoneVal tape, int64_t lo, int64_t hi) {
    if (hi <= lo) return lo;
    uint64_t diff = (uint64_t)hi - (uint64_t)lo;
    if (diff == UINT64_MAX) return (int64_t)stone_tape_next_u64(tape);
    return (int64_t)((uint64_t)lo + (stone_tape_next_u64(tape) % (diff + 1ULL)));
}

STONE_RT_FN uint64_t stone_tape_range_u64(StoneVal tape, uint64_t lo, uint64_t hi) {
    if (hi <= lo) return lo;
    uint64_t span = hi - lo;
    return lo + (stone_tape_next_u64(tape) % span);
}

STONE_RT_FN int64_t stone_tape_choose_index(StoneVal tape, int64_t n) {
    if (n <= 1) return 0LL;
    return (int64_t)(stone_tape_next_u64(tape) % (uint64_t)n);
}

STONE_RT_FN StoneVal stone_tape_choose(StoneVal tape, StoneVal arr) {
    if (!stone_is_any_vec(arr.tag)) {
        fprintf(stderr, "Stone runtime error: bounds_check: Tape.choose on non-array\n");
        exit(1);
    }
    size_t len = stone_any_vec_len(arr);
    if (len == 0) {
        fprintf(stderr, "Stone runtime error: bounds_check: Tape.choose on empty array\n");
        exit(1);
    }
    size_t idx = (size_t)(stone_tape_next_u64(tape) % (uint64_t)len);
    return stone_any_vec_get_val(arr, idx);
}

STONE_RT_FN int64_t stone_tape_seed(StoneVal tape) {
    if (tape.tag == SV_STRUCT) {
        StoneStruct *st = (StoneStruct*)tape.as.ptr;
        if (st->field_count >= 2) return (int64_t)stone_as_u64(st->fields[1]);
    }
    return 0LL;
}

STONE_RT_FN StoneVal stone_tape_bytes(StoneVal tape, int64_t n) {
    size_t len = n > 0 ? (size_t)n : 0;
    StoneBytes *b = stone_bytes_alloc(len > 0 ? len : 16, false);
    for (size_t i = 0; i < len; i++) {
        b->data[i] = (uint8_t)(stone_tape_next_u64(tape) & 0xffULL);
    }
    b->len = len;
    StoneVal out; out.tag = SV_BYTES; out.as.ptr = b;
    return out;
}

STONE_RT_FN StoneVal stone_tape_str(StoneVal tape, int64_t max_len) {
    size_t cap = max_len > 0 ? (size_t)max_len : 0;
    size_t len = cap > 0 ? (size_t)(stone_tape_next_u64(tape) % (uint64_t)(cap + 1)) : 0;
    StoneStr *s = stone_str_alloc(len + 1);
    static const char alpha[] = "abcdefghijklmnopqrstuvwxyz0123456789_-";
    const size_t alen = sizeof(alpha) - 1;
    for (size_t i = 0; i < len; i++) {
        s->data[i] = alpha[stone_tape_next_u64(tape) % alen];
    }
    s->data[len] = '\0';
    s->len = len;
    StoneVal out; out.tag = SV_STR; out.as.ptr = s;
    return out;
}

/* === Cross-Platform TCP & HTTP Net Office (POSIX + Winsock2 + WASI Stubs) === */
#ifdef __wasm__
STONE_RT_FN int64_t stone_net_tcp_connect(StoneVal host, int64_t port) { (void)host; (void)port; return -1LL; }
STONE_RT_FN int64_t stone_net_tcp_connect_addr(StoneVal addr_val) { (void)addr_val; return -1LL; }
STONE_RT_FN int64_t stone_net_tcp_listen(StoneVal host, int64_t port) { (void)host; (void)port; return -1LL; }
STONE_RT_FN int64_t stone_net_tcp_listen_addr(StoneVal addr_val) { (void)addr_val; return -1LL; }
STONE_RT_FN int64_t stone_net_tcp_accept(int64_t fd) { (void)fd; return -1LL; }
STONE_RT_FN int64_t stone_net_tcp_send(int64_t fd, StoneVal data) { (void)fd; (void)data; return -1LL; }
STONE_RT_FN StoneVal stone_net_tcp_recv(int64_t fd, int64_t max_bytes) { (void)fd; (void)max_bytes; return stone_str("", 0); }
STONE_RT_FN void stone_net_tcp_close(int64_t fd) { (void)fd; }
STONE_RT_FN StoneVal stone_net_http_get(StoneVal host, int64_t port, StoneVal path) {
    (void)host; (void)port; (void)path;
    stone_fail(stone_str_cstr("Net.http_get: unavailable on wasm32"));
    return stone_str("", 0);
}
STONE_RT_FN StoneVal stone_net_http_get_url(StoneVal url_val) {
    (void)url_val;
    stone_fail(stone_str_cstr("Net.http_get: unavailable on wasm32"));
    return stone_str("", 0);
}
#else
STONE_RT_FN int64_t stone_net_tcp_connect(StoneVal host, int64_t port) {
    stone_net_init();
    StoneStr *hs = stone_val_to_str(host);
    char port_s[24];
    snprintf(port_s, sizeof(port_s), "%" PRId64, port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(hs->data, port_s, &hints, &res) != 0 || !res) return -1;
    stone_sock_t fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd == STONE_INVALID_SOCK) { freeaddrinfo(res); return -1; }
    if (connect(fd, res->ai_addr, (socklen_t)res->ai_addrlen) != 0) {
        stone_close_socket(fd);
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);
    return (int64_t)fd;
}

STONE_RT_FN int64_t stone_net_tcp_connect_addr(StoneVal addr_val) {
    StoneStr *a = stone_val_to_str(addr_val);
    const char *colon = strrchr(a->data, ':');
    if (!colon) return -1;
    StoneVal host = stone_str(a->data, (size_t)(colon - a->data));
    int64_t port = strtoll(colon + 1, NULL, 10);
    return stone_net_tcp_connect(host, port);
}

STONE_RT_FN int64_t stone_net_tcp_listen(StoneVal host, int64_t port) {
    stone_net_init();
    StoneStr *hs = stone_val_to_str(host);
    stone_sock_t fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == STONE_INVALID_SOCK) return -1;
    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, (socklen_t)sizeof(opt));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (hs->len == 0 || strcmp(hs->data, "0.0.0.0") == 0) addr.sin_addr.s_addr = INADDR_ANY;
    else inet_pton(AF_INET, hs->data, &addr.sin_addr);
    if (bind(fd, (struct sockaddr*)&addr, (socklen_t)sizeof(addr)) != 0 || listen(fd, 16) != 0) {
        stone_close_socket(fd);
        return -1;
    }
    return (int64_t)fd;
}

STONE_RT_FN int64_t stone_net_tcp_listen_addr(StoneVal addr_val) {
    StoneStr *a = stone_val_to_str(addr_val);
    const char *colon = strrchr(a->data, ':');
    if (!colon) return -1;
    StoneVal host = stone_str(a->data, (size_t)(colon - a->data));
    int64_t port = strtoll(colon + 1, NULL, 10);
    return stone_net_tcp_listen(host, port);
}

STONE_RT_FN int64_t stone_net_tcp_accept(int64_t fd) {
    if (fd < 0) return -1;
    stone_sock_t cfd = accept((stone_sock_t)fd, NULL, NULL);
    return (cfd == STONE_INVALID_SOCK) ? -1LL : (int64_t)cfd;
}

STONE_RT_FN int64_t stone_net_tcp_send(int64_t fd, StoneVal data) {
    const char *ptr = NULL;
    size_t len = 0;
    if (data.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)data.as.ptr;
        ptr = (const char*)b->data;
        len = b->len;
    } else {
        StoneStr *s = stone_val_to_str(data);
        ptr = s->data;
        len = s->len;
    }
#ifdef _WIN32
    int chunk = (len > 0x7fffffffULL) ? 0x7fffffff : (int)len;
    return (int64_t)send((stone_sock_t)fd, ptr, chunk, 0);
#else
    return (int64_t)send((stone_sock_t)fd, ptr, len, 0);
#endif
}

STONE_RT_FN StoneVal stone_net_tcp_recv(int64_t fd, int64_t max_bytes) {
    size_t n = max_bytes > 0 ? (size_t)max_bytes : 4096;
    char *buf = (char*)malloc(n + 1);
#ifdef _WIN32
    int chunk = (n > 0x7fffffffULL) ? 0x7fffffff : (int)n;
    ssize_t got = (ssize_t)recv((stone_sock_t)fd, buf, chunk, 0);
#else
    ssize_t got = recv((stone_sock_t)fd, buf, n, 0);
#endif
    if (got <= 0) { free(buf); return stone_str("", 0); }
    StoneVal out = stone_str(buf, (size_t)got);
    free(buf);
    return out;
}

STONE_RT_FN void stone_net_tcp_close(int64_t fd) {
    if (fd >= 0) stone_close_socket((stone_sock_t)fd);
}

STONE_RT_FN StoneVal stone_net_http_get(StoneVal host, int64_t port, StoneVal path) {
    int64_t fd = stone_net_tcp_connect(host, port);
    if (fd < 0) stone_fail(stone_str_cstr("Net.http_get: connection failed"));
    StoneStr *hs = stone_val_to_str(host);
    StoneStr *ps = stone_val_to_str(path);
    char req[2048];
    int rn = snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", ps->data, hs->data);
    if (rn > 0) {
#ifdef _WIN32
        send((stone_sock_t)fd, req, rn, 0);
#else
        send((stone_sock_t)fd, req, (size_t)rn, 0);
#endif
    }
    StoneVal resp = stone_str("", 0);
    StoneStr *resp_s = (StoneStr*)resp.as.ptr;
    char chunk[4096];
    ssize_t r;
    for (;;) {
#ifdef _WIN32
        r = (ssize_t)recv((stone_sock_t)fd, chunk, (int)sizeof(chunk), 0);
#else
        r = recv((stone_sock_t)fd, chunk, sizeof(chunk), 0);
#endif
        if (r <= 0) break;
        stone_str_append_raw(resp_s, chunk, (size_t)r);
    }
    stone_close_socket((stone_sock_t)fd);
    return resp;
}

STONE_RT_FN StoneVal stone_net_http_get_url(StoneVal url_val) {
    StoneStr *u = stone_val_to_str(url_val);
    const char *p = u->data;
    if (strncmp(p, "http://", 7) == 0) p += 7;
    const char *slash = strchr(p, '/');
    const char *host_end = slash ? slash : (p + strlen(p));
    const char *colon = memchr(p, ':', (size_t)(host_end - p));
    StoneVal host = stone_str(p, (size_t)((colon ? colon : host_end) - p));
    int64_t port = colon ? strtoll(colon + 1, NULL, 10) : 80LL;
    StoneVal path = slash ? stone_str_cstr(slash) : stone_str("/", 1);
    return stone_net_http_get(host, port, path);
}
#endif

/* === Media Output Helpers: PPM (P6) and WAV (16-bit PCM Mono) === */
STONE_RT_FN bool stone_write_ppm(StoneVal path, int64_t width, int64_t height, StoneVal pixels) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_fs_ensure_parent(rp);
    FILE *f = fopen(rp, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%" PRId64 " %" PRId64 "\n255\n", width, height);
    if (pixels.tag == SV_BYTES) {
        StoneBytes *b = (StoneBytes*)pixels.as.ptr;
        fwrite(b->data, 1, b->len, f);
    } else if (pixels.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)pixels.as.ptr;
        for (size_t i = 0; i < v->len; i++) {
            int64_t c = v->data[i];
            if (c < 0) c = 0;
            if (c > 255) c = 255;
            uint8_t byte = (uint8_t)c;
            fwrite(&byte, 1, 1, f);
        }
    } else if (pixels.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)pixels.as.ptr;
        for (size_t i = 0; i < v->len; i++) {
            int64_t c = stone_as_i64(v->data[i]);
            if (c < 0) c = 0;
            if (c > 255) c = 255;
            uint8_t byte = (uint8_t)c;
            fwrite(&byte, 1, 1, f);
        }
    }
    fclose(f);
    return true;
}

STONE_RT_FN bool stone_write_wav(StoneVal path, int64_t sample_rate, StoneVal samples) {
    StoneStr *ps = stone_val_to_str(path);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(ps->data, rbuf, sizeof(rbuf));
    stone_fs_ensure_parent(rp);
    FILE *f = fopen(rp, "wb");
    if (!f) return false;
    size_t n = stone_is_any_vec(samples.tag) ? stone_any_vec_len(samples) : 0;
    uint32_t data_bytes = (uint32_t)(n * 2);
    uint32_t riff_size = 36 + data_bytes;
    uint32_t sr = (uint32_t)(sample_rate > 0 ? sample_rate : 44100);
    uint32_t byte_rate = sr * 2;
    uint16_t pcm = 1, channels = 1, block_align = 2, bits = 16;
    uint32_t fmt_size = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff_size, 4, 1, f); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); fwrite(&fmt_size, 4, 1, f); fwrite(&pcm, 2, 1, f);
    fwrite(&channels, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&byte_rate, 4, 1, f);
    fwrite(&block_align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data_bytes, 4, 1, f);
    if (samples.tag == SV_F64VEC) {
        StoneF64Vec *v = (StoneF64Vec*)samples.as.ptr;
        for (size_t i = 0; i < n; i++) {
            double x = v->data[i];
            if (x > 1.0) x = 1.0;
            if (x < -1.0) x = -1.0;
            int16_t s16 = (int16_t)round(x * 32767.0);
            fwrite(&s16, 2, 1, f);
        }
    } else if (samples.tag == SV_I64VEC) {
        StoneI64Vec *v = (StoneI64Vec*)samples.as.ptr;
        for (size_t i = 0; i < n; i++) {
            int64_t x = v->data[i];
            if (x > 32767) x = 32767;
            if (x < -32768) x = -32768;
            int16_t s16 = (int16_t)x;
            fwrite(&s16, 2, 1, f);
        }
    } else if (samples.tag == SV_VEC) {
        StoneVec *v = (StoneVec*)samples.as.ptr;
        for (size_t i = 0; i < n; i++) {
            int16_t s16;
            if (v->data[i].tag == SV_FLOAT) {
                double x = v->data[i].as.f;
                if (x > 1.0) x = 1.0;
                if (x < -1.0) x = -1.0;
                s16 = (int16_t)round(x * 32767.0);
            } else {
                int64_t x = stone_as_i64(v->data[i]);
                if (x > 32767) x = 32767;
                if (x < -32768) x = -32768;
                s16 = (int16_t)x;
            }
            fwrite(&s16, 2, 1, f);
        }
    }
    fclose(f);
    return true;
}

/* === Compact JSON Encoder / Decoder === */
static void stone_json_encode_into(StoneStr *r, StoneVal v) {
    char buf[128];
    switch (v.tag) {
        case SV_UNIT: stone_str_append_raw(r, "null", 4); break;
        case SV_BOOL: stone_str_append_bool(r, v.as.b); break;
        case SV_INT: stone_str_append_i64(r, v.as.i); break;
        case SV_UINT: stone_str_append_u64(r, v.as.u); break;
        case SV_FLOAT: {
            if (!isfinite(v.as.f)) { stone_str_append_raw(r, "null", 4); break; }
            size_t _tp = stone_tmp_top;
            StoneStr *s = stone_val_to_str(v);
            stone_str_append_raw(r, s->data, s->len);
            stone_tmp_flush(_tp);
            break;
        }
        case SV_STR: {
            size_t _tp = stone_tmp_top;
            StoneVal esc = stone_escape_json_str((StoneStr*)v.as.ptr);
            StoneStr *es = (StoneStr*)esc.as.ptr;
            stone_str_append_raw(r, "\"", 1);
            stone_str_append_raw(r, es->data, es->len);
            stone_str_append_raw(r, "\"", 1);
            stone_tmp_flush(_tp);
            break;
        }
        case SV_VEC: {
            StoneVec *vec = (StoneVec*)v.as.ptr;
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ",", 1);
                stone_json_encode_into(r, vec->data[i]);
            }
            stone_str_append_raw(r, "]", 1);
            break;
        }
        case SV_F64VEC: {
            StoneF64Vec *vec = (StoneF64Vec*)v.as.ptr;
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ",", 1);
                stone_json_encode_into(r, stone_float(vec->data[i]));
            }
            stone_str_append_raw(r, "]", 1);
            break;
        }
        case SV_I64VEC: {
            StoneI64Vec *vec = (StoneI64Vec*)v.as.ptr;
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ",", 1);
                stone_str_append_i64(r, vec->data[i]);
            }
            stone_str_append_raw(r, "]", 1);
            break;
        }
        case SV_PODVEC: {
            StonePodVec *vec = (StonePodVec*)v.as.ptr;
            stone_str_append_raw(r, "[", 1);
            for (size_t i = 0; i < vec->len; i++) {
                if (i > 0) stone_str_append_raw(r, ",", 1);
                size_t _tp = stone_tmp_top;
                StoneVal elem = vec->box_elem(vec->data + i * vec->elem_size);
                stone_json_encode_into(r, elem);
                stone_tmp_flush(_tp);
            }
            stone_str_append_raw(r, "]", 1);
            break;
        }
        case SV_MAP: {
            StoneMap *m = (StoneMap*)v.as.ptr;
            stone_str_append_raw(r, "{", 1);
            bool first = true;
            for (size_t i = 0; i < m->item_len; i++) {
                if (!m->items[i].alive) continue;
                if (!first) stone_str_append_raw(r, ",", 1);
                first = false;
                size_t _tp = stone_tmp_top;
                StoneStr *ks = stone_val_to_str(m->items[i].key);
                StoneVal esc = stone_escape_json_str(ks);
                StoneStr *es = (StoneStr*)esc.as.ptr;
                stone_str_append_raw(r, "\"", 1);
                stone_str_append_raw(r, es->data, es->len);
                stone_str_append_raw(r, "\":", 2);
                stone_tmp_flush(_tp);
                stone_json_encode_into(r, m->items[i].val);
            }
            stone_str_append_raw(r, "}", 1);
            break;
        }
        case SV_STRUCT: {
            StoneStruct *st = (StoneStruct*)v.as.ptr;
            stone_str_append_raw(r, "{", 1);
            for (size_t i = 0; i < st->field_count; i++) {
                if (i > 0) stone_str_append_raw(r, ",", 1);
                stone_str_append_raw(r, "\"", 1);
                stone_str_append_raw(r, st->field_names[i], strlen(st->field_names[i]));
                stone_str_append_raw(r, "\":", 2);
                stone_json_encode_into(r, st->fields[i]);
            }
            stone_str_append_raw(r, "}", 1);
            break;
        }
        default: {
            size_t _tp = stone_tmp_top;
            StoneVal esc = stone_escape_json_str(stone_val_to_str(v));
            StoneStr *es = (StoneStr*)esc.as.ptr;
            stone_str_append_raw(r, "\"", 1);
            stone_str_append_raw(r, es->data, es->len);
            stone_str_append_raw(r, "\"", 1);
            stone_tmp_flush(_tp);
            break;
        }
    }
    (void)buf;
}

STONE_RT_FN StoneVal stone_json_encode(StoneVal v) {
    StoneStr *r = stone_str_alloc(32);
    stone_json_encode_into(r, v);
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

static StoneVal stone_json_parse_val(const char **pp);

static void stone_json_skip_ws(const char **pp) {
    while (**pp && isspace((unsigned char)**pp)) (*pp)++;
}

static StoneVal stone_json_parse_str(const char **pp) {
    if (**pp != '"') stone_fail(stone_str_cstr("JsonError: expected string"));
    (*pp)++;
    StoneVal out = stone_str("", 0);
    StoneStr *os = (StoneStr*)out.as.ptr;
    while (**pp && **pp != '"') {
        char c = *(*pp)++;
        if (c == '\\' && **pp) {
            char e = *(*pp)++;
            if (e == 'n') c = '\n';
            else if (e == 'r') c = '\r';
            else if (e == 't') c = '\t';
            else c = e;
        }
        stone_str_append_raw(os, &c, 1);
    }
    if (**pp == '"') (*pp)++;
    return out;
}

static StoneVal stone_json_parse_val(const char **pp) {
    stone_json_skip_ws(pp);
    char c = **pp;
    if (c == '"') return stone_json_parse_str(pp);
    if (c == '[') {
        (*pp)++;
        StoneVal arr = stone_vec_new();
        stone_json_skip_ws(pp);
        if (**pp == ']') { (*pp)++; return arr; }
        for (;;) {
            size_t _tp = stone_tmp_top;
            stone_vec_push(arr, stone_json_parse_val(pp));
            stone_tmp_flush(_tp);
            stone_json_skip_ws(pp);
            if (**pp == ',') { (*pp)++; continue; }
            if (**pp == ']') { (*pp)++; break; }
            stone_fail(stone_str_cstr("JsonError: expected , or ]"));
        }
        return arr;
    }
    if (c == '{') {
        (*pp)++;
        StoneVal obj = stone_map_new();
        stone_json_skip_ws(pp);
        if (**pp == '}') { (*pp)++; return obj; }
        for (;;) {
            size_t _tp = stone_tmp_top;
            stone_json_skip_ws(pp);
            StoneVal key = stone_json_parse_str(pp);
            stone_json_skip_ws(pp);
            if (**pp != ':') stone_fail(stone_str_cstr("JsonError: expected :"));
            (*pp)++;
            StoneVal val = stone_json_parse_val(pp);
            (void)stone_map_insert_raw((StoneMap*)obj.as.ptr, key, val);
            stone_tmp_flush(_tp);
            stone_json_skip_ws(pp);
            if (**pp == ',') { (*pp)++; continue; }
            if (**pp == '}') { (*pp)++; break; }
            stone_fail(stone_str_cstr("JsonError: expected , or }"));
        }
        return obj;
    }
    if (strncmp(*pp, "true", 4) == 0) { (*pp) += 4; return stone_bool(true); }
    if (strncmp(*pp, "false", 5) == 0) { (*pp) += 5; return stone_bool(false); }
    if (strncmp(*pp, "null", 4) == 0) { (*pp) += 4; return stone_unit(); }
    if (c == '-' || isdigit((unsigned char)c)) {
        const char *start = *pp;
        bool is_f = false;
        if (**pp == '-') (*pp)++;
        while (isdigit((unsigned char)**pp)) (*pp)++;
        if (**pp == '.') { is_f = true; (*pp)++; while (isdigit((unsigned char)**pp)) (*pp)++; }
        if (**pp == 'e' || **pp == 'E') { is_f = true; (*pp)++; if (**pp == '+' || **pp == '-') (*pp)++; while (isdigit((unsigned char)**pp)) (*pp)++; }
        if (is_f) return stone_float(strtod(start, NULL));
        return stone_int((int64_t)strtoll(start, NULL, 10));
    }
    stone_fail(stone_str_cstr("JsonError: unexpected token"));
    return stone_unit();
}

STONE_RT_FN StoneVal stone_json_decode(StoneVal s_val) {
    StoneStr *s = stone_val_to_str(s_val);
    const char *p = s->data;
    return stone_json_parse_val(&p);
}

/* === KiCad P1-5b: @sanctuary Multi-Core Parallel Runtime === */
#ifdef STONE_THREADS
static void stone_tls_cleanup(void) {
    if (stone_scopes && stone_scopes != stone_scopes_static) {
        free(stone_scopes);
    }
    stone_scopes = NULL;
    stone_scope_top = 0;
    stone_scope_cap = 0;
    if (stone_tmps && stone_tmps != stone_tmps_static) {
        free(stone_tmps);
    }
    stone_tmps = NULL;
    stone_tmp_top = 0;
    stone_tmp_cap = 0;
    if (stone_drop_queue) {
        free(stone_drop_queue);
        stone_drop_queue = NULL;
        stone_drop_q_len = 0;
        stone_drop_q_cap = 0;
    }
}

STONE_RT_FN int64_t stone_parallel_num_threads(void) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int64_t n = (int64_t)si.dwNumberOfProcessors;
    return n > 0 ? n : 1LL;
#elif defined(__wasm__)
    return 1LL;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int64_t)n : 1LL;
#endif
}

typedef struct StoneParReduceI64Task {
    StoneClosure *cl;
    int64_t lo;
    uint64_t count;
    int64_t acc;
    size_t det_drops;
} StoneParReduceI64Task;

static void stone_par_exec_reduce_i64(StoneParReduceI64Task *t) {
    int64_t sum = 0;
    StoneClosure *cl = t->cl;
    for (uint64_t k = 0; k < t->count; k++) {
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_int((int64_t)((uint64_t)t->lo + k));
        StoneVal res = cl->fn(cl->env, &arg, 1);
        sum += stone_as_i64(res);
        stone_tmp_flush(_tp);
    }
    t->acc = sum;
}

typedef struct StoneParReduceF64Task {
    StoneClosure *cl;
    int64_t lo;
    uint64_t count;
    double acc;
    size_t det_drops;
} StoneParReduceF64Task;

static void stone_par_exec_reduce_f64(StoneParReduceF64Task *t) {
    double sum = 0.0;
    StoneClosure *cl = t->cl;
    for (uint64_t k = 0; k < t->count; k++) {
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_int((int64_t)((uint64_t)t->lo + k));
        StoneVal res = cl->fn(cl->env, &arg, 1);
        sum += stone_as_f64(res);
        stone_tmp_flush(_tp);
    }
    t->acc = sum;
}

typedef struct StoneParChunkTask {
    StoneClosure *cl;
    int64_t total;
    size_t total_chunks;
    size_t *next_chunk;
    bool use_atomic;
    StoneVal *results;
    size_t det_drops;
} StoneParChunkTask;

static inline size_t stone_par_claim_chunk(StoneParChunkTask *t) {
    if (!t->use_atomic) {
        size_t c = *(t->next_chunk);
        *(t->next_chunk) = c + 1;
        return c;
    }
#ifdef _WIN32
    return (size_t)InterlockedIncrement64((volatile LONGLONG*)t->next_chunk) - 1;
#elif defined(__GNUC__) || defined(__clang__)
    return __atomic_fetch_add(t->next_chunk, 1, __ATOMIC_RELAXED);
#else
    size_t c = *(t->next_chunk);
    *(t->next_chunk) = c + 1;
    return c;
#endif
}

static void stone_par_exec_chunks(StoneParChunkTask *t) {
    StoneClosure *cl = t->cl;
    uint64_t q = (uint64_t)t->total / (uint64_t)t->total_chunks;
    uint64_t r = (uint64_t)t->total % (uint64_t)t->total_chunks;
    for (;;) {
        size_t c = stone_par_claim_chunk(t);
        if (c >= t->total_chunks) break;
        uint64_t lo = (uint64_t)c * q + ((uint64_t)c < r ? (uint64_t)c : r);
        uint64_t hi = lo + q + ((uint64_t)c < r ? 1ULL : 0ULL);
        size_t _tp = stone_tmp_top;
        StoneVal args[2] = { stone_int((int64_t)lo), stone_int((int64_t)hi) };
        StoneVal res = cl->fn(cl->env, args, 2);
        stone_retain(res);
        stone_tmp_flush(_tp);
        t->results[c] = res;
    }
}

#ifdef _WIN32
static DWORD WINAPI stone_par_win_reduce_i64(LPVOID raw) {
    StoneParReduceI64Task *t = (StoneParReduceI64Task*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_reduce_i64(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return 0;
}
static DWORD WINAPI stone_par_win_reduce_f64(LPVOID raw) {
    StoneParReduceF64Task *t = (StoneParReduceF64Task*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_reduce_f64(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return 0;
}
static DWORD WINAPI stone_par_win_chunks(LPVOID raw) {
    StoneParChunkTask *t = (StoneParChunkTask*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_chunks(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return 0;
}
#elif defined(__wasm__)
#else
static void *stone_par_posix_reduce_i64(void *raw) {
    StoneParReduceI64Task *t = (StoneParReduceI64Task*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_reduce_i64(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return NULL;
}
static void *stone_par_posix_reduce_f64(void *raw) {
    StoneParReduceF64Task *t = (StoneParReduceF64Task*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_reduce_f64(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return NULL;
}
static void *stone_par_posix_chunks(void *raw) {
    StoneParChunkTask *t = (StoneParChunkTask*)raw;
    stone_in_worker_thread = true;
    stone_tls_det_drops = 0;
    stone_par_exec_chunks(t);
    t->det_drops = stone_tls_det_drops;
    stone_tls_det_drops = 0;
    stone_tls_cleanup();
    stone_in_worker_thread = false;
    return NULL;
}
#endif

STONE_RT_FN int64_t stone_parallel_reduce_i64(int64_t start, int64_t end, StoneVal fn) {
    if (end <= start || fn.tag != SV_CLOSURE) return 0LL;
    uint64_t total = (uint64_t)end - (uint64_t)start;
    StoneClosure *cl = (StoneClosure*)fn.as.ptr;
    size_t nthreads = (size_t)stone_parallel_num_threads();
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 64) nthreads = 64;
    if ((uint64_t)nthreads > total) nthreads = (size_t)total;
    if (nthreads <= 1) {
        StoneParReduceI64Task t;
        t.cl = cl; t.lo = start; t.count = total; t.acc = 0; t.det_drops = 0;
        stone_par_exec_reduce_i64(&t);
        return t.acc;
    }
    { uint64_t _sk0, _sk1; stone_init_sip_keys(&_sk0, &_sk1); }
    StoneParReduceI64Task tasks[64];
    uint64_t q = total / (uint64_t)nthreads;
    uint64_t r = total % (uint64_t)nthreads;
    uint64_t cur = (uint64_t)start;
    for (size_t i = 0; i < nthreads; i++) {
        uint64_t sz = q + (i < (size_t)r ? 1ULL : 0ULL);
        tasks[i].cl = cl;
        tasks[i].lo = (int64_t)cur;
        tasks[i].count = sz;
        tasks[i].acc = 0;
        tasks[i].det_drops = 0;
        cur += sz;
    }
#ifdef _WIN32
    HANDLE handles[64];
    bool spawned[64];
    bool prev_worker = stone_in_worker_thread;
    stone_in_worker_thread = true;
    for (size_t i = 1; i < nthreads; i++) {
        handles[i] = CreateThread(NULL, 0, stone_par_win_reduce_i64, &tasks[i], 0, NULL);
        spawned[i] = (handles[i] != NULL);
    }
    stone_par_exec_reduce_i64(&tasks[0]);
    for (size_t i = 1; i < nthreads; i++) {
        if (!spawned[i]) stone_par_exec_reduce_i64(&tasks[i]);
    }
    for (size_t i = 1; i < nthreads; i++) {
        if (spawned[i]) {
            WaitForSingleObject(handles[i], INFINITE);
            CloseHandle(handles[i]);
        }
    }
    stone_in_worker_thread = prev_worker;
#elif defined(__wasm__)
    for (size_t i = 0; i < nthreads; i++) stone_par_exec_reduce_i64(&tasks[i]);
#else
    pthread_t tids[64];
    bool spawned[64];
    bool prev_worker = stone_in_worker_thread;
    stone_in_worker_thread = true;
    for (size_t i = 1; i < nthreads; i++) {
        spawned[i] = (pthread_create(&tids[i], NULL, stone_par_posix_reduce_i64, &tasks[i]) == 0);
    }
    stone_par_exec_reduce_i64(&tasks[0]);
    for (size_t i = 1; i < nthreads; i++) {
        if (!spawned[i]) stone_par_exec_reduce_i64(&tasks[i]);
    }
    for (size_t i = 1; i < nthreads; i++) {
        if (spawned[i]) pthread_join(tids[i], NULL);
    }
    stone_in_worker_thread = prev_worker;
#endif
    int64_t total_acc = 0;
    for (size_t i = 0; i < nthreads; i++) {
        total_acc += tasks[i].acc;
        stone_det_drops += tasks[i].det_drops;
    }
    stone_det_drops += stone_tls_det_drops;
    stone_tls_det_drops = 0;
    return total_acc;
}

STONE_RT_FN double stone_parallel_reduce_f64(int64_t start, int64_t end, StoneVal fn) {
    if (end <= start || fn.tag != SV_CLOSURE) return 0.0;
    uint64_t total = (uint64_t)end - (uint64_t)start;
    StoneClosure *cl = (StoneClosure*)fn.as.ptr;
    size_t nthreads = (size_t)stone_parallel_num_threads();
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 64) nthreads = 64;
    if ((uint64_t)nthreads > total) nthreads = (size_t)total;
    if (nthreads <= 1) {
        StoneParReduceF64Task t;
        t.cl = cl; t.lo = start; t.count = total; t.acc = 0.0; t.det_drops = 0;
        stone_par_exec_reduce_f64(&t);
        return t.acc;
    }
    { uint64_t _sk0, _sk1; stone_init_sip_keys(&_sk0, &_sk1); }
    StoneParReduceF64Task tasks[64];
    uint64_t q = total / (uint64_t)nthreads;
    uint64_t r = total % (uint64_t)nthreads;
    uint64_t cur = (uint64_t)start;
    for (size_t i = 0; i < nthreads; i++) {
        uint64_t sz = q + (i < (size_t)r ? 1ULL : 0ULL);
        tasks[i].cl = cl;
        tasks[i].lo = (int64_t)cur;
        tasks[i].count = sz;
        tasks[i].acc = 0.0;
        tasks[i].det_drops = 0;
        cur += sz;
    }
#ifdef _WIN32
    HANDLE handles[64];
    bool spawned[64];
    bool prev_worker = stone_in_worker_thread;
    stone_in_worker_thread = true;
    for (size_t i = 1; i < nthreads; i++) {
        handles[i] = CreateThread(NULL, 0, stone_par_win_reduce_f64, &tasks[i], 0, NULL);
        spawned[i] = (handles[i] != NULL);
    }
    stone_par_exec_reduce_f64(&tasks[0]);
    for (size_t i = 1; i < nthreads; i++) {
        if (!spawned[i]) stone_par_exec_reduce_f64(&tasks[i]);
    }
    for (size_t i = 1; i < nthreads; i++) {
        if (spawned[i]) {
            WaitForSingleObject(handles[i], INFINITE);
            CloseHandle(handles[i]);
        }
    }
    stone_in_worker_thread = prev_worker;
#elif defined(__wasm__)
    for (size_t i = 0; i < nthreads; i++) stone_par_exec_reduce_f64(&tasks[i]);
#else
    pthread_t tids[64];
    bool spawned[64];
    bool prev_worker = stone_in_worker_thread;
    stone_in_worker_thread = true;
    for (size_t i = 1; i < nthreads; i++) {
        spawned[i] = (pthread_create(&tids[i], NULL, stone_par_posix_reduce_f64, &tasks[i]) == 0);
    }
    stone_par_exec_reduce_f64(&tasks[0]);
    for (size_t i = 1; i < nthreads; i++) {
        if (!spawned[i]) stone_par_exec_reduce_f64(&tasks[i]);
    }
    for (size_t i = 1; i < nthreads; i++) {
        if (spawned[i]) pthread_join(tids[i], NULL);
    }
    stone_in_worker_thread = prev_worker;
#endif
    double total_acc = 0.0;
    for (size_t i = 0; i < nthreads; i++) {
        total_acc += tasks[i].acc;
        stone_det_drops += tasks[i].det_drops;
    }
    stone_det_drops += stone_tls_det_drops;
    stone_tls_det_drops = 0;
    return total_acc;
}

STONE_RT_FN StoneVal stone_parallel_chunk_collect(int64_t total, int64_t chunks, StoneVal fn) {
    if (total <= 0 || fn.tag != SV_CLOSURE) return stone_vec_new();
    int64_t actual_chunks = chunks > 0 ? chunks : stone_parallel_num_threads();
    if (actual_chunks > total) actual_chunks = total;
    if (actual_chunks < 1) actual_chunks = 1;
    size_t nc = (size_t)actual_chunks;
    StoneClosure *cl = (StoneClosure*)fn.as.ptr;
    StoneVal *results = (StoneVal*)calloc(nc, sizeof(StoneVal));
    if (!results) return stone_vec_new();
    size_t nthreads = (size_t)stone_parallel_num_threads();
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 64) nthreads = 64;
    if (nthreads > nc) nthreads = nc;
    { uint64_t _sk0, _sk1; stone_init_sip_keys(&_sk0, &_sk1); }
    StoneParChunkTask tasks[64];
    size_t next_chunk = 0;
    bool use_atomic = (nthreads > 1);
    for (size_t i = 0; i < nthreads; i++) {
        tasks[i].cl = cl;
        tasks[i].total = total;
        tasks[i].total_chunks = nc;
        tasks[i].next_chunk = &next_chunk;
        tasks[i].use_atomic = use_atomic;
        tasks[i].results = results;
        tasks[i].det_drops = 0;
    }
    if (nthreads <= 1) {
        stone_par_exec_chunks(&tasks[0]);
    } else {
#ifdef _WIN32
        HANDLE handles[64];
        bool spawned[64];
        bool prev_worker = stone_in_worker_thread;
        stone_in_worker_thread = true;
        for (size_t i = 1; i < nthreads; i++) {
            handles[i] = CreateThread(NULL, 0, stone_par_win_chunks, &tasks[i], 0, NULL);
            spawned[i] = (handles[i] != NULL);
        }
        stone_par_exec_chunks(&tasks[0]);
        for (size_t i = 1; i < nthreads; i++) {
            if (!spawned[i]) stone_par_exec_chunks(&tasks[i]);
        }
        for (size_t i = 1; i < nthreads; i++) {
            if (spawned[i]) {
                WaitForSingleObject(handles[i], INFINITE);
                CloseHandle(handles[i]);
            }
        }
        stone_in_worker_thread = prev_worker;
#elif defined(__wasm__)
        for (size_t i = 0; i < nthreads; i++) stone_par_exec_chunks(&tasks[i]);
#else
        pthread_t tids[64];
        bool spawned[64];
        bool prev_worker = stone_in_worker_thread;
        stone_in_worker_thread = true;
        for (size_t i = 1; i < nthreads; i++) {
            spawned[i] = (pthread_create(&tids[i], NULL, stone_par_posix_chunks, &tasks[i]) == 0);
        }
        stone_par_exec_chunks(&tasks[0]);
        for (size_t i = 1; i < nthreads; i++) {
            if (!spawned[i]) stone_par_exec_chunks(&tasks[i]);
        }
        for (size_t i = 1; i < nthreads; i++) {
            if (spawned[i]) pthread_join(tids[i], NULL);
        }
        stone_in_worker_thread = prev_worker;
#endif
    }
    for (size_t i = 0; i < nthreads; i++) {
        stone_det_drops += tasks[i].det_drops;
    }
    stone_det_drops += stone_tls_det_drops;
    stone_tls_det_drops = 0;

    bool all_f64 = true;
    bool all_i64 = true;
    bool all_pod = true;
    StonePodVec *pod_proto = NULL;
    size_t total_elems = 0;
    for (size_t c = 0; c < nc; c++) {
        StoneVal cv = results[c];
        if (cv.tag == SV_F64VEC) {
            all_i64 = false; all_pod = false;
            total_elems += ((StoneF64Vec*)cv.as.ptr)->len;
        } else if (cv.tag == SV_I64VEC) {
            all_f64 = false; all_pod = false;
            total_elems += ((StoneI64Vec*)cv.as.ptr)->len;
        } else if (cv.tag == SV_PODVEC) {
            all_f64 = false; all_i64 = false;
            StonePodVec *pv = (StonePodVec*)cv.as.ptr;
            if (!pod_proto) pod_proto = pv;
            else if (pod_proto->elem_size != pv->elem_size || pod_proto->box_elem != pv->box_elem) all_pod = false;
            total_elems += pv->len;
        } else if (cv.tag == SV_VEC) {
            all_f64 = false; all_i64 = false; all_pod = false;
            total_elems += ((StoneVec*)cv.as.ptr)->len;
        } else {
            all_f64 = false; all_i64 = false; all_pod = false;
            total_elems += 1;
        }
    }

    StoneVal out;
    if (all_pod && pod_proto) {
        out = stone_podvec_with_cap(pod_proto->type_name, pod_proto->elem_size, pod_proto->box_elem, pod_proto->unbox_elem, total_elems > 0 ? total_elems : 1);
        StonePodVec *ov = (StonePodVec*)out.as.ptr;
        size_t pos = 0;
        for (size_t c = 0; c < nc; c++) {
            StonePodVec *pv = (StonePodVec*)results[c].as.ptr;
            if (pv->len > 0) {
                memcpy(ov->data + pos * ov->elem_size, pv->data, pv->len * ov->elem_size);
                pos += pv->len;
            }
        }
        ov->len = pos;
    } else if (all_f64) {
        out = stone_f64vec_with_cap(total_elems > 0 ? total_elems : 1);
        StoneF64Vec *ov = (StoneF64Vec*)out.as.ptr;
        size_t pos = 0;
        for (size_t c = 0; c < nc; c++) {
            StoneF64Vec *fv = (StoneF64Vec*)results[c].as.ptr;
            if (fv->len > 0) {
                memcpy(ov->data + pos, fv->data, fv->len * sizeof(double));
                pos += fv->len;
            }
        }
        ov->len = pos;
    } else if (all_i64) {
        out = stone_i64vec_with_cap(total_elems > 0 ? total_elems : 1);
        StoneI64Vec *ov = (StoneI64Vec*)out.as.ptr;
        size_t pos = 0;
        for (size_t c = 0; c < nc; c++) {
            StoneI64Vec *iv = (StoneI64Vec*)results[c].as.ptr;
            if (iv->len > 0) {
                memcpy(ov->data + pos, iv->data, iv->len * sizeof(int64_t));
                pos += iv->len;
            }
        }
        ov->len = pos;
    } else {
        out = stone_vec_with_cap(total_elems > 0 ? total_elems : 1);
        for (size_t c = 0; c < nc; c++) {
            StoneVal cv = results[c];
            if (stone_is_any_vec(cv.tag)) {
                size_t clen = stone_any_vec_len(cv);
                for (size_t j = 0; j < clen; j++) {
                    size_t _tpi = stone_tmp_top;
                    stone_vec_push(out, stone_any_vec_get_val(cv, j));
                    stone_tmp_flush(_tpi);
                }
            } else {
                stone_vec_push(out, cv);
            }
        }
    }
    for (size_t c = 0; c < nc; c++) {
        stone_release(results[c]);
    }
    free(results);
    return out;
}
#endif

#if defined(STONE_USE_PQC) || defined(STONE_USE_COMPRESS)

/* === Hex Encoding / Decoding Helpers for Crypto & Zstd === */
static StoneVal stone_bytes_to_hex_str(const uint8_t *data, size_t len) {
    static const char hex[] = "0123456789abcdef";
    StoneStr *r = stone_str_alloc(len * 2 + 1);
    for (size_t i = 0; i < len; i++) {
        r->data[i * 2]     = hex[(data[i] >> 4) & 0x0f];
        r->data[i * 2 + 1] = hex[data[i] & 0x0f];
    }
    r->len = len * 2;
    r->data[r->len] = '\0';
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

static int stone_hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool stone_hex_decode_raw(const char *s, size_t slen, uint8_t **out_buf, size_t *out_len) {
    if ((slen & 1ULL) != 0) return false;
    size_t n = slen / 2;
    uint8_t *buf = (uint8_t*)malloc(n > 0 ? n : 1);
    if (!buf) return false;
    for (size_t i = 0; i < n; i++) {
        int hi = stone_hex_nibble(s[i * 2]);
        int lo = stone_hex_nibble(s[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            free(buf);
            return false;
        }
        buf[i] = (uint8_t)((hi << 4) | lo);
    }
    *out_buf = buf;
    *out_len = n;
    return true;
}


/* === Constant-Time Helpers & NIST FIPS 202 (Keccak-f[1600], SHA3-256, SHA3-512, SHAKE-128/256) === */
static void stone_secure_zero(void *ptr, size_t len) {
    if (!ptr || len == 0) return;
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    for (size_t i = 0; i < len; i++) {
        p[i] = 0;
    }
}

static bool stone_ct_memeq(const uint8_t *a, const uint8_t *b, size_t len) {
    volatile uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0;
}

static inline uint64_t stone_rotl64(uint64_t x, unsigned int n) {
    return (x << n) | (x >> (64U - n));
}

static void stone_keccak_f1600(uint64_t st[25]) {
    static const uint64_t rc[24] = {
        0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL,
        0x000000000000808bULL, 0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL,
        0x000000000000008aULL, 0x0000000000000088ULL, 0x0000000080008009ULL, 0x000000008000000aULL,
        0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL, 0x8000000000008003ULL,
        0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
        0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL
    };
    static const uint8_t piln[24] = {
        10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4,
        15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1
    };
    static const uint8_t rotc[24] = {
        1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14,
        27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44
    };
    for (int round = 0; round < 24; round++) {
        uint64_t bc[5];
        for (int i = 0; i < 5; i++) {
            bc[i] = st[i] ^ st[i + 5] ^ st[i + 10] ^ st[i + 15] ^ st[i + 20];
        }
        for (int i = 0; i < 5; i++) {
            uint64_t t = bc[(i + 4) % 5] ^ stone_rotl64(bc[(i + 1) % 5], 1U);
            for (int j = 0; j < 25; j += 5) {
                st[j + i] ^= t;
            }
        }
        uint64_t t = st[1];
        for (int i = 0; i < 24; i++) {
            uint8_t j = piln[i];
            uint64_t next = st[j];
            st[j] = stone_rotl64(t, rotc[i]);
            t = next;
        }
        for (int j = 0; j < 25; j += 5) {
            uint64_t b0 = st[j], b1 = st[j + 1], b2 = st[j + 2], b3 = st[j + 3], b4 = st[j + 4];
            st[j]     = b0 ^ ((~b1) & b2);
            st[j + 1] = b1 ^ ((~b2) & b3);
            st[j + 2] = b2 ^ ((~b3) & b4);
            st[j + 3] = b3 ^ ((~b4) & b0);
            st[j + 4] = b4 ^ ((~b0) & b1);
        }
        st[0] ^= rc[round];
    }
}

typedef struct StoneKeccakSponge {
    uint64_t state[25];
    size_t rate;
    size_t pos;
} StoneKeccakSponge;

static void stone_keccak_init(StoneKeccakSponge *sp, size_t rate) {
    memset(sp->state, 0, sizeof(sp->state));
    sp->rate = rate;
    sp->pos = 0;
}

static void stone_keccak_absorb(StoneKeccakSponge *sp, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        size_t lane = sp->pos >> 3;
        unsigned int shift = (unsigned int)((sp->pos & 7U) << 3);
        sp->state[lane] ^= ((uint64_t)data[i]) << shift;
        sp->pos++;
        if (sp->pos == sp->rate) {
            stone_keccak_f1600(sp->state);
            sp->pos = 0;
        }
    }
}

static void stone_keccak_finalize(StoneKeccakSponge *sp, uint8_t domain) {
    size_t lane = sp->pos >> 3;
    unsigned int shift = (unsigned int)((sp->pos & 7U) << 3);
    sp->state[lane] ^= ((uint64_t)domain) << shift;
    size_t last = sp->rate - 1;
    sp->state[last >> 3] ^= 0x80ULL << ((unsigned int)((last & 7U) << 3));
    stone_keccak_f1600(sp->state);
    sp->pos = 0;
}

static void stone_keccak_squeeze(StoneKeccakSponge *sp, uint8_t *out, size_t out_len) {
    for (size_t i = 0; i < out_len; i++) {
        if (sp->pos == sp->rate) {
            stone_keccak_f1600(sp->state);
            sp->pos = 0;
        }
        size_t lane = sp->pos >> 3;
        unsigned int shift = (unsigned int)((sp->pos & 7U) << 3);
        out[i] = (uint8_t)((sp->state[lane] >> shift) & 0xffULL);
        sp->pos++;
    }
}

static void stone_sha3_256_raw(const uint8_t *data, size_t len, uint8_t out[32]) {
    StoneKeccakSponge sp;
    stone_keccak_init(&sp, 136);
    stone_keccak_absorb(&sp, data, len);
    stone_keccak_finalize(&sp, 0x06);
    stone_keccak_squeeze(&sp, out, 32);
    stone_secure_zero(&sp, sizeof(sp));
}

static void stone_sha3_512_raw(const uint8_t *data, size_t len, uint8_t out[64]) {
    StoneKeccakSponge sp;
    stone_keccak_init(&sp, 72);
    stone_keccak_absorb(&sp, data, len);
    stone_keccak_finalize(&sp, 0x06);
    stone_keccak_squeeze(&sp, out, 64);
    stone_secure_zero(&sp, sizeof(sp));
}

static void stone_shake256_raw(const uint8_t *data, size_t len, uint8_t *out, size_t out_len) {
    StoneKeccakSponge sp;
    stone_keccak_init(&sp, 136);
    stone_keccak_absorb(&sp, data, len);
    stone_keccak_finalize(&sp, 0x1f);
    stone_keccak_squeeze(&sp, out, out_len);
    stone_secure_zero(&sp, sizeof(sp));
}

#endif

#ifdef STONE_USE_PQC

/* === Stone Hardware-Accelerated AES-NI + PCLMULQDQ & Portable CT AES-128/256-GCM (NIST SP 800-38D) === */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#define STONE_AESNI_UNUSED __attribute__((unused))
#else
#define STONE_AESNI_UNUSED
#endif

STONE_AESNI_UNUSED static void stone_aesni_secure_zero(void *ptr, size_t len) {
    if (!ptr || len == 0) return;
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    for (size_t i = 0; i < len; i++) {
        p[i] = 0;
    }
}

STONE_AESNI_UNUSED static bool stone_aesni_ct_memeq(const uint8_t *a, const uint8_t *b, size_t len) {
    volatile uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff = (uint8_t)(diff | (uint8_t)(a[i] ^ b[i]));
    }
    return diff == 0;
}

STONE_AESNI_UNUSED static inline uint32_t stone_aesni_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24)
         | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8)
         | (uint32_t)p[3];
}

STONE_AESNI_UNUSED static inline uint64_t stone_aesni_be64(const uint8_t *p) {
    return ((uint64_t)stone_aesni_be32(p) << 32)
         | (uint64_t)stone_aesni_be32(p + 4);
}

STONE_AESNI_UNUSED static inline void stone_aesni_put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

STONE_AESNI_UNUSED static inline void stone_aesni_put_be64(uint8_t *p, uint64_t v) {
    stone_aesni_put_be32(p, (uint32_t)(v >> 32));
    stone_aesni_put_be32(p + 4, (uint32_t)(v & 0xffffffffULL));
}

/* NIST SP 800-38D Section 5.2.1.1 bounds:
 * - IV length >= 1 byte (non-empty) and bit length < 2^64
 * - AAD bit length < 2^64
 * - Plaintext/ciphertext length <= 2^39 - 256 bits = 2^36 - 32 bytes (prevents 32-bit counter wrap)
 */
#define STONE_GCM_MAX_PT_LEN        ((UINT64_C(1) << 36) - UINT64_C(32))
#define STONE_GCM_MAX_LEN_BITS_SAFE (UINT64_MAX >> 3)

STONE_AESNI_UNUSED static inline bool stone_gcm_validate_params(
    const uint8_t *key,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    const uint8_t *out,
    const uint8_t *tag
) {
    if (!key || !iv || !tag) return false;
    if (iv_len == 0) return false;
    if ((uint64_t)iv_len > STONE_GCM_MAX_LEN_BITS_SAFE) return false;
    if ((uint64_t)aad_len > STONE_GCM_MAX_LEN_BITS_SAFE) return false;
    if ((uint64_t)in_len > STONE_GCM_MAX_PT_LEN) return false;
    if (aad_len > 0 && !aad) return false;
    if (in_len > 0 && (!in || !out)) return false;
    return true;
}

#if defined(__x86_64__) && defined(__AES__) && defined(__PCLMUL__)

#include <emmintrin.h>
#include <tmmintrin.h>
#include <wmmintrin.h>

STONE_AESNI_UNUSED static inline const char *stone_aes_hw_backend(void) {
    return "AES-NI+PCLMULQDQ";
}

/* Reverse all 16 bytes of a 128-bit vector (BE <-> reflected LE polynomial order). */
static inline __m128i stone_aesni_bswap128(__m128i v) {
#if defined(__SSSE3__)
    static const uint8_t mask_arr[16] = {
        15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0
    };
    return _mm_shuffle_epi8(v, _mm_loadu_si128((const __m128i *)mask_arr));
#else
    v = _mm_shuffle_epi32(v, 0x1b);
    v = _mm_shufflelo_epi16(v, 0xb1);
    v = _mm_shufflehi_epi16(v, 0xb1);
    return _mm_or_si128(_mm_slli_epi16(v, 8), _mm_srli_epi16(v, 8));
#endif
}

/* Reverse only bytes 12..15 (GCM 32-bit big-endian counter lane). */
static inline __m128i stone_aesni_bswap32_lane3(__m128i v) {
#if defined(__SSSE3__)
    static const uint8_t mask_arr[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12
    };
    return _mm_shuffle_epi8(v, _mm_loadu_si128((const __m128i *)mask_arr));
#else
    uint8_t tmp[16];
    _mm_storeu_si128((__m128i *)tmp, v);
    uint8_t t0 = tmp[12];
    uint8_t t1 = tmp[13];
    tmp[12] = tmp[15];
    tmp[13] = tmp[14];
    tmp[14] = t1;
    tmp[15] = t0;
    return _mm_loadu_si128((const __m128i *)tmp);
#endif
}

/* --- Hardware AES-128 Key Expansion (11 round keys) --- */
static inline __m128i stone_aesni_128_assist(__m128i temp1, __m128i temp2) {
    __m128i temp3;
    temp2 = _mm_shuffle_epi32(temp2, 0xff);
    temp3 = _mm_slli_si128(temp1, 4);
    temp1 = _mm_xor_si128(temp1, temp3);
    temp3 = _mm_slli_si128(temp3, 4);
    temp1 = _mm_xor_si128(temp1, temp3);
    temp3 = _mm_slli_si128(temp3, 4);
    temp1 = _mm_xor_si128(temp1, temp3);
    return _mm_xor_si128(temp1, temp2);
}

static void stone_aesni_128_expand_key(const uint8_t key[16], __m128i rk[11]) {
    rk[0]  = _mm_loadu_si128((const __m128i *)key);
    rk[1]  = stone_aesni_128_assist(rk[0],  _mm_aeskeygenassist_si128(rk[0],  0x01));
    rk[2]  = stone_aesni_128_assist(rk[1],  _mm_aeskeygenassist_si128(rk[1],  0x02));
    rk[3]  = stone_aesni_128_assist(rk[2],  _mm_aeskeygenassist_si128(rk[2],  0x04));
    rk[4]  = stone_aesni_128_assist(rk[3],  _mm_aeskeygenassist_si128(rk[3],  0x08));
    rk[5]  = stone_aesni_128_assist(rk[4],  _mm_aeskeygenassist_si128(rk[4],  0x10));
    rk[6]  = stone_aesni_128_assist(rk[5],  _mm_aeskeygenassist_si128(rk[5],  0x20));
    rk[7]  = stone_aesni_128_assist(rk[6],  _mm_aeskeygenassist_si128(rk[6],  0x40));
    rk[8]  = stone_aesni_128_assist(rk[7],  _mm_aeskeygenassist_si128(rk[7],  0x80));
    rk[9]  = stone_aesni_128_assist(rk[8],  _mm_aeskeygenassist_si128(rk[8],  0x1b));
    rk[10] = stone_aesni_128_assist(rk[9],  _mm_aeskeygenassist_si128(rk[9],  0x36));
}

/* --- Hardware AES-256 Key Expansion (15 round keys) --- */
static inline void stone_aesni_256_assist1(__m128i *temp1, __m128i temp2) {
    __m128i temp4;
    temp2 = _mm_shuffle_epi32(temp2, 0xff);
    temp4 = _mm_slli_si128(*temp1, 4);
    *temp1 = _mm_xor_si128(*temp1, temp4);
    temp4 = _mm_slli_si128(temp4, 4);
    *temp1 = _mm_xor_si128(*temp1, temp4);
    temp4 = _mm_slli_si128(temp4, 4);
    *temp1 = _mm_xor_si128(*temp1, temp4);
    *temp1 = _mm_xor_si128(*temp1, temp2);
}

static inline void stone_aesni_256_assist2(__m128i *temp1, __m128i *temp3) {
    __m128i temp2, temp4;
    temp4 = _mm_aeskeygenassist_si128(*temp1, 0x00);
    temp2 = _mm_shuffle_epi32(temp4, 0xaa);
    temp4 = _mm_slli_si128(*temp3, 4);
    *temp3 = _mm_xor_si128(*temp3, temp4);
    temp4 = _mm_slli_si128(temp4, 4);
    *temp3 = _mm_xor_si128(*temp3, temp4);
    temp4 = _mm_slli_si128(temp4, 4);
    *temp3 = _mm_xor_si128(*temp3, temp4);
    *temp3 = _mm_xor_si128(*temp3, temp2);
}

static void stone_aesni_256_expand_key(const uint8_t key[32], __m128i rk[15]) {
    __m128i temp1 = _mm_loadu_si128((const __m128i *)(key));
    __m128i temp3 = _mm_loadu_si128((const __m128i *)(key + 16));
    rk[0] = temp1;
    rk[1] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x01));
    rk[2] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[3] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x02));
    rk[4] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[5] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x04));
    rk[6] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[7] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x08));
    rk[8] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[9] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x10));
    rk[10] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[11] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x20));
    rk[12] = temp1;
    stone_aesni_256_assist2(&temp1, &temp3);
    rk[13] = temp3;

    stone_aesni_256_assist1(&temp1, _mm_aeskeygenassist_si128(temp3, 0x40));
    rk[14] = temp1;
}

/* --- Hardware AES-128 & AES-256 Single-Block and 4-Block Pipelined Encryption --- */
static inline __m128i stone_aesni_encrypt_block(const __m128i *rk, int nr, __m128i m) {
    m = _mm_xor_si128(m, rk[0]);
    m = _mm_aesenc_si128(m, rk[1]);
    m = _mm_aesenc_si128(m, rk[2]);
    m = _mm_aesenc_si128(m, rk[3]);
    m = _mm_aesenc_si128(m, rk[4]);
    m = _mm_aesenc_si128(m, rk[5]);
    m = _mm_aesenc_si128(m, rk[6]);
    m = _mm_aesenc_si128(m, rk[7]);
    m = _mm_aesenc_si128(m, rk[8]);
    m = _mm_aesenc_si128(m, rk[9]);
    if (nr == 14) {
        m = _mm_aesenc_si128(m, rk[10]);
        m = _mm_aesenc_si128(m, rk[11]);
        m = _mm_aesenc_si128(m, rk[12]);
        m = _mm_aesenc_si128(m, rk[13]);
        return _mm_aesenclast_si128(m, rk[14]);
    }
    return _mm_aesenclast_si128(m, rk[10]);
}

static inline void stone_aesni_encrypt_4blocks(
    const __m128i *rk, int nr,
    __m128i *b0, __m128i *b1, __m128i *b2, __m128i *b3
) {
    __m128i k = rk[0];
    __m128i s0 = _mm_xor_si128(*b0, k);
    __m128i s1 = _mm_xor_si128(*b1, k);
    __m128i s2 = _mm_xor_si128(*b2, k);
    __m128i s3 = _mm_xor_si128(*b3, k);

#define STONE_AESNI_ENC4_ROUND(idx) \
    do { \
        __m128i kr = rk[(idx)]; \
        s0 = _mm_aesenc_si128(s0, kr); \
        s1 = _mm_aesenc_si128(s1, kr); \
        s2 = _mm_aesenc_si128(s2, kr); \
        s3 = _mm_aesenc_si128(s3, kr); \
    } while (0)

    STONE_AESNI_ENC4_ROUND(1);
    STONE_AESNI_ENC4_ROUND(2);
    STONE_AESNI_ENC4_ROUND(3);
    STONE_AESNI_ENC4_ROUND(4);
    STONE_AESNI_ENC4_ROUND(5);
    STONE_AESNI_ENC4_ROUND(6);
    STONE_AESNI_ENC4_ROUND(7);
    STONE_AESNI_ENC4_ROUND(8);
    STONE_AESNI_ENC4_ROUND(9);
    if (nr == 14) {
        STONE_AESNI_ENC4_ROUND(10);
        STONE_AESNI_ENC4_ROUND(11);
        STONE_AESNI_ENC4_ROUND(12);
        STONE_AESNI_ENC4_ROUND(13);
        k = rk[14];
    } else {
        k = rk[10];
    }
#undef STONE_AESNI_ENC4_ROUND

    *b0 = _mm_aesenclast_si128(s0, k);
    *b1 = _mm_aesenclast_si128(s1, k);
    *b2 = _mm_aesenclast_si128(s2, k);
    *b3 = _mm_aesenclast_si128(s3, k);
}

/* --- Hardware PCLMULQDQ GHASH over GF(2^128) (NIST SP 800-38D bit-reflected) ---
 * Polynomial: P(x) = x^128 + x^7 + x^2 + x + 1
 * Reflected:  P_rev(x) = x^128 + x^127 + x^126 + x^121 + 1
 *
 * Pre-multiplying H' by x mod P_rev(x) absorbs the 1-bit reflection shift once per key,
 * allowing 2-PCLMULQDQ Montgomery reduction and 4-block aggregated Karatsuba GHASH.
 */
typedef struct {
    __m128i h1, h2, h3, h4;
    __m128i h1_xor, h2_xor, h3_xor, h4_xor;
} stone_ghash_hw_key;

/* Compute (h * x) mod P_rev(x) in constant time. */
static inline __m128i stone_ghash_shift_mod(__m128i h) {
    static const uint64_t poly_arr[2] = { 1ULL, 0xc200000000000000ULL };
    const __m128i poly = _mm_loadu_si128((const __m128i *)poly_arr);
    __m128i carry = _mm_srli_epi64(h, 63);
    __m128i shl1 = _mm_or_si128(_mm_slli_epi64(h, 1), _mm_slli_si128(carry, 8));
    __m128i mask = _mm_shuffle_epi32(_mm_srai_epi32(h, 31), 0xff);
    return _mm_xor_si128(shl1, _mm_and_si128(mask, poly));
}

/* Two-step bit-reflected Montgomery reduction modulo P_rev(x). */
static inline __m128i stone_ghash_reduce(__m128i d1, __m128i d0) {
    static const uint64_t poly_arr[2] = { 0ULL, 0xc200000000000000ULL };
    const __m128i poly = _mm_loadu_si128((const __m128i *)poly_arr);

    __m128i q0 = _mm_clmulepi64_si128(d0, poly, 0x10);
    __m128i t1 = _mm_xor_si128(_mm_shuffle_epi32(d0, 0x4e), q0);

    __m128i q1 = _mm_clmulepi64_si128(t1, poly, 0x10);
    __m128i t2 = _mm_shuffle_epi32(t1, 0x4e);

    return _mm_xor_si128(d1, _mm_xor_si128(t2, q1));
}

static inline __m128i stone_ghash_xor_halves(__m128i v) {
    return _mm_xor_si128(v, _mm_srli_si128(v, 8));
}

/* Single-block Karatsuba GF(2^128) multiply: a (unshifted) * h_shifted. */
static inline __m128i stone_ghash_mul1(__m128i a, __m128i h, __m128i h_xor) {
    __m128i lo  = _mm_clmulepi64_si128(a, h, 0x00);
    __m128i hi  = _mm_clmulepi64_si128(a, h, 0x11);
    __m128i mid = _mm_clmulepi64_si128(stone_ghash_xor_halves(a), h_xor, 0x00);
    __m128i m   = _mm_xor_si128(mid, _mm_xor_si128(lo, hi));
    __m128i d0  = _mm_xor_si128(lo, _mm_slli_si128(m, 8));
    __m128i d1  = _mm_xor_si128(hi, _mm_srli_si128(m, 8));
    return stone_ghash_reduce(d1, d0);
}

/* 4-block aggregated Karatsuba GHASH with single amortized reduction. */
static inline __m128i stone_ghash_mul4(
    __m128i y,
    __m128i b0, __m128i b1, __m128i b2, __m128i b3,
    const stone_ghash_hw_key *hk
) {
    __m128i x0 = _mm_xor_si128(y, b0);

    __m128i lo0 = _mm_clmulepi64_si128(x0, hk->h4, 0x00);
    __m128i lo1 = _mm_clmulepi64_si128(b1, hk->h3, 0x00);
    __m128i lo2 = _mm_clmulepi64_si128(b2, hk->h2, 0x00);
    __m128i lo3 = _mm_clmulepi64_si128(b3, hk->h1, 0x00);
    __m128i lo  = _mm_xor_si128(_mm_xor_si128(lo0, lo1), _mm_xor_si128(lo2, lo3));

    __m128i hi0 = _mm_clmulepi64_si128(x0, hk->h4, 0x11);
    __m128i hi1 = _mm_clmulepi64_si128(b1, hk->h3, 0x11);
    __m128i hi2 = _mm_clmulepi64_si128(b2, hk->h2, 0x11);
    __m128i hi3 = _mm_clmulepi64_si128(b3, hk->h1, 0x11);
    __m128i hi  = _mm_xor_si128(_mm_xor_si128(hi0, hi1), _mm_xor_si128(hi2, hi3));

    __m128i m0 = _mm_clmulepi64_si128(stone_ghash_xor_halves(x0), hk->h4_xor, 0x00);
    __m128i m1 = _mm_clmulepi64_si128(stone_ghash_xor_halves(b1), hk->h3_xor, 0x00);
    __m128i m2 = _mm_clmulepi64_si128(stone_ghash_xor_halves(b2), hk->h2_xor, 0x00);
    __m128i m3 = _mm_clmulepi64_si128(stone_ghash_xor_halves(b3), hk->h1_xor, 0x00);
    __m128i mid = _mm_xor_si128(_mm_xor_si128(m0, m1), _mm_xor_si128(m2, m3));

    __m128i m  = _mm_xor_si128(mid, _mm_xor_si128(lo, hi));
    __m128i d0 = _mm_xor_si128(lo, _mm_slli_si128(m, 8));
    __m128i d1 = _mm_xor_si128(hi, _mm_srli_si128(m, 8));
    return stone_ghash_reduce(d1, d0);
}

static void stone_ghash_hw_init(stone_ghash_hw_key *hk, __m128i h_be) {
    __m128i h1_raw = stone_aesni_bswap128(h_be);
    hk->h1 = stone_ghash_shift_mod(h1_raw);
    hk->h1_xor = stone_ghash_xor_halves(hk->h1);

    __m128i h2_raw = stone_ghash_mul1(h1_raw, hk->h1, hk->h1_xor);
    hk->h2 = stone_ghash_shift_mod(h2_raw);
    hk->h2_xor = stone_ghash_xor_halves(hk->h2);

    __m128i h3_raw = stone_ghash_mul1(h2_raw, hk->h1, hk->h1_xor);
    hk->h3 = stone_ghash_shift_mod(h3_raw);
    hk->h3_xor = stone_ghash_xor_halves(hk->h3);

    __m128i h4_raw = stone_ghash_mul1(h3_raw, hk->h1, hk->h1_xor);
    hk->h4 = stone_ghash_shift_mod(h4_raw);
    hk->h4_xor = stone_ghash_xor_halves(hk->h4);
}

static void stone_ghash_hw_update(
    const stone_ghash_hw_key *hk,
    __m128i *y_io,
    const uint8_t *data,
    size_t len
) {
    __m128i y = *y_io;
    size_t pos = 0;

    while (pos + 64 <= len) {
        __m128i b0 = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)(data + pos)));
        __m128i b1 = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)(data + pos + 16)));
        __m128i b2 = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)(data + pos + 32)));
        __m128i b3 = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)(data + pos + 48)));
        y = stone_ghash_mul4(y, b0, b1, b2, b3, hk);
        pos += 64;
    }

    while (pos + 16 <= len) {
        __m128i blk = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)(data + pos)));
        y = stone_ghash_mul1(_mm_xor_si128(y, blk), hk->h1, hk->h1_xor);
        pos += 16;
    }

    if (pos < len) {
        uint8_t tail[16];
        memset(tail, 0, sizeof(tail));
        memcpy(tail, data + pos, len - pos);
        __m128i blk = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)tail));
        y = stone_ghash_mul1(_mm_xor_si128(y, blk), hk->h1, hk->h1_xor);
        stone_aesni_secure_zero(tail, sizeof(tail));
    }

    *y_io = y;
}

static __m128i stone_ghash_hw_derive_j0(
    const stone_ghash_hw_key *hk,
    const uint8_t *iv,
    size_t iv_len
) {
    if (iv_len == 12) {
        uint8_t j0_bytes[16];
        memcpy(j0_bytes, iv, 12);
        j0_bytes[12] = 0;
        j0_bytes[13] = 0;
        j0_bytes[14] = 0;
        j0_bytes[15] = 1;
        __m128i j0 = _mm_loadu_si128((const __m128i *)j0_bytes);
        stone_aesni_secure_zero(j0_bytes, sizeof(j0_bytes));
        return j0;
    }
    __m128i y = _mm_setzero_si128();
    if (iv_len > 0) {
        stone_ghash_hw_update(hk, &y, iv, iv_len);
    }
    uint8_t len_blk[16];
    stone_aesni_put_be64(len_blk, 0ULL);
    stone_aesni_put_be64(len_blk + 8, (uint64_t)iv_len * 8ULL);
    __m128i lb = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)len_blk));
    y = stone_ghash_mul1(_mm_xor_si128(y, lb), hk->h1, hk->h1_xor);
    return stone_aesni_bswap128(y);
}

static inline void stone_gcm_hw_encrypt(
    const __m128i *rk, int nr,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    stone_ghash_hw_key hk;
    __m128i h_be = stone_aesni_encrypt_block(rk, nr, _mm_setzero_si128());
    stone_ghash_hw_init(&hk, h_be);

    __m128i j0 = stone_ghash_hw_derive_j0(&hk, iv, iv_len);
    __m128i ej0 = stone_aesni_encrypt_block(rk, nr, j0);

    __m128i y = _mm_setzero_si128();
    if (aad_len > 0) {
        stone_ghash_hw_update(&hk, &y, aad, aad_len);
    }

    /* Counter state kept with lane 3 in little-endian for wrap-exact inc32. */
    const __m128i one = _mm_set_epi32(1, 0, 0, 0);
    __m128i ctr_le = _mm_add_epi32(stone_aesni_bswap32_lane3(j0), one);

    size_t pos = 0;

    /* Stitched 4-block AES-CTR + 4-block aggregated PCLMULQDQ GHASH loop. */
    while (pos + 64 <= pt_len) {
        __m128i c0 = stone_aesni_bswap32_lane3(ctr_le);
        ctr_le = _mm_add_epi32(ctr_le, one);
        __m128i c1 = stone_aesni_bswap32_lane3(ctr_le);
        ctr_le = _mm_add_epi32(ctr_le, one);
        __m128i c2 = stone_aesni_bswap32_lane3(ctr_le);
        ctr_le = _mm_add_epi32(ctr_le, one);
        __m128i c3 = stone_aesni_bswap32_lane3(ctr_le);
        ctr_le = _mm_add_epi32(ctr_le, one);

        stone_aesni_encrypt_4blocks(rk, nr, &c0, &c1, &c2, &c3);

        __m128i ct0 = _mm_xor_si128(c0, _mm_loadu_si128((const __m128i *)(pt + pos)));
        __m128i ct1 = _mm_xor_si128(c1, _mm_loadu_si128((const __m128i *)(pt + pos + 16)));
        __m128i ct2 = _mm_xor_si128(c2, _mm_loadu_si128((const __m128i *)(pt + pos + 32)));
        __m128i ct3 = _mm_xor_si128(c3, _mm_loadu_si128((const __m128i *)(pt + pos + 48)));

        _mm_storeu_si128((__m128i *)(ct + pos), ct0);
        _mm_storeu_si128((__m128i *)(ct + pos + 16), ct1);
        _mm_storeu_si128((__m128i *)(ct + pos + 32), ct2);
        _mm_storeu_si128((__m128i *)(ct + pos + 48), ct3);

        y = stone_ghash_mul4(
            y,
            stone_aesni_bswap128(ct0),
            stone_aesni_bswap128(ct1),
            stone_aesni_bswap128(ct2),
            stone_aesni_bswap128(ct3),
            &hk
        );
        pos += 64;
    }

    while (pos + 16 <= pt_len) {
        __m128i ks = stone_aesni_encrypt_block(rk, nr, stone_aesni_bswap32_lane3(ctr_le));
        ctr_le = _mm_add_epi32(ctr_le, one);
        __m128i ct_blk = _mm_xor_si128(ks, _mm_loadu_si128((const __m128i *)(pt + pos)));
        _mm_storeu_si128((__m128i *)(ct + pos), ct_blk);
        y = stone_ghash_mul1(_mm_xor_si128(y, stone_aesni_bswap128(ct_blk)), hk.h1, hk.h1_xor);
        pos += 16;
    }

    if (pos < pt_len) {
        size_t rem = (pt_len - pos) & 15U;
        uint8_t ks_bytes[16];
        uint8_t tail_ct[16];
        memset(tail_ct, 0, sizeof(tail_ct));
        __m128i ks = stone_aesni_encrypt_block(rk, nr, stone_aesni_bswap32_lane3(ctr_le));
        _mm_storeu_si128((__m128i *)ks_bytes, ks);
        for (size_t i = 0; i < rem; i++) {
            uint8_t c = (uint8_t)(pt[pos + i] ^ ks_bytes[i]);
            ct[pos + i] = c;
            tail_ct[i] = c;
        }
        __m128i ct_blk = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)tail_ct));
        y = stone_ghash_mul1(_mm_xor_si128(y, ct_blk), hk.h1, hk.h1_xor);
        stone_aesni_secure_zero(ks_bytes, sizeof(ks_bytes));
        stone_aesni_secure_zero(tail_ct, sizeof(tail_ct));
    }

    uint8_t len_blk[16];
    stone_aesni_put_be64(len_blk, (uint64_t)aad_len * 8ULL);
    stone_aesni_put_be64(len_blk + 8, (uint64_t)pt_len * 8ULL);
    __m128i lb = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)len_blk));
    y = stone_ghash_mul1(_mm_xor_si128(y, lb), hk.h1, hk.h1_xor);

    __m128i s = stone_aesni_bswap128(y);
    _mm_storeu_si128((__m128i *)tag, _mm_xor_si128(s, ej0));

    stone_aesni_secure_zero(&hk, sizeof(hk));
}

static inline bool stone_gcm_hw_decrypt(
    const __m128i *rk, int nr,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    stone_ghash_hw_key hk;
    __m128i h_be = stone_aesni_encrypt_block(rk, nr, _mm_setzero_si128());
    stone_ghash_hw_init(&hk, h_be);

    __m128i j0 = stone_ghash_hw_derive_j0(&hk, iv, iv_len);
    __m128i ej0 = stone_aesni_encrypt_block(rk, nr, j0);

    __m128i y = _mm_setzero_si128();
    if (aad_len > 0) {
        stone_ghash_hw_update(&hk, &y, aad, aad_len);
    }
    if (ct_len > 0) {
        stone_ghash_hw_update(&hk, &y, ct, ct_len);
    }

    uint8_t len_blk[16];
    stone_aesni_put_be64(len_blk, (uint64_t)aad_len * 8ULL);
    stone_aesni_put_be64(len_blk + 8, (uint64_t)ct_len * 8ULL);
    __m128i lb = stone_aesni_bswap128(_mm_loadu_si128((const __m128i *)len_blk));
    y = stone_ghash_mul1(_mm_xor_si128(y, lb), hk.h1, hk.h1_xor);

    uint8_t expected[16];
    _mm_storeu_si128((__m128i *)expected, _mm_xor_si128(stone_aesni_bswap128(y), ej0));

    bool ok = stone_aesni_ct_memeq(expected, tag, 16);
    stone_aesni_secure_zero(expected, sizeof(expected));
    stone_aesni_secure_zero(&hk, sizeof(hk));

    if (!ok) {
        if (pt && ct_len > 0) {
            stone_aesni_secure_zero(pt, ct_len);
        }
        return false;
    }

    if (ct_len > 0) {
        const __m128i one = _mm_set_epi32(1, 0, 0, 0);
        __m128i ctr_le = _mm_add_epi32(stone_aesni_bswap32_lane3(j0), one);
        size_t pos = 0;

        while (pos + 64 <= ct_len) {
            __m128i c0 = stone_aesni_bswap32_lane3(ctr_le);
            ctr_le = _mm_add_epi32(ctr_le, one);
            __m128i c1 = stone_aesni_bswap32_lane3(ctr_le);
            ctr_le = _mm_add_epi32(ctr_le, one);
            __m128i c2 = stone_aesni_bswap32_lane3(ctr_le);
            ctr_le = _mm_add_epi32(ctr_le, one);
            __m128i c3 = stone_aesni_bswap32_lane3(ctr_le);
            ctr_le = _mm_add_epi32(ctr_le, one);

            stone_aesni_encrypt_4blocks(rk, nr, &c0, &c1, &c2, &c3);

            _mm_storeu_si128((__m128i *)(pt + pos),      _mm_xor_si128(c0, _mm_loadu_si128((const __m128i *)(ct + pos))));
            _mm_storeu_si128((__m128i *)(pt + pos + 16), _mm_xor_si128(c1, _mm_loadu_si128((const __m128i *)(ct + pos + 16))));
            _mm_storeu_si128((__m128i *)(pt + pos + 32), _mm_xor_si128(c2, _mm_loadu_si128((const __m128i *)(ct + pos + 32))));
            _mm_storeu_si128((__m128i *)(pt + pos + 48), _mm_xor_si128(c3, _mm_loadu_si128((const __m128i *)(ct + pos + 48))));
            pos += 64;
        }

        while (pos + 16 <= ct_len) {
            __m128i ks = stone_aesni_encrypt_block(rk, nr, stone_aesni_bswap32_lane3(ctr_le));
            ctr_le = _mm_add_epi32(ctr_le, one);
            _mm_storeu_si128((__m128i *)(pt + pos), _mm_xor_si128(ks, _mm_loadu_si128((const __m128i *)(ct + pos))));
            pos += 16;
        }

        if (pos < ct_len) {
            size_t rem = (ct_len - pos) & 15U;
            uint8_t ks_bytes[16];
            __m128i ks = stone_aesni_encrypt_block(rk, nr, stone_aesni_bswap32_lane3(ctr_le));
            _mm_storeu_si128((__m128i *)ks_bytes, ks);
            for (size_t i = 0; i < rem; i++) {
                pt[pos + i] = (uint8_t)(ct[pos + i] ^ ks_bytes[i]);
            }
            stone_aesni_secure_zero(ks_bytes, sizeof(ks_bytes));
        }
    }

    return true;
}

STONE_AESNI_UNUSED static bool stone_aes256_gcm_encrypt_raw(
    const uint8_t key[32],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag)) {
        if (tag) stone_aesni_secure_zero(tag, 16);
        return false;
    }
    __m128i rk[15];
    stone_aesni_256_expand_key(key, rk);
    stone_gcm_hw_encrypt(rk, 14, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return true;
}

STONE_AESNI_UNUSED static bool stone_aes256_gcm_decrypt_raw(
    const uint8_t key[32],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, ct, ct_len, pt, tag)) {
        if (pt && ct_len > 0 && (uint64_t)ct_len <= STONE_GCM_MAX_PT_LEN) {
            stone_aesni_secure_zero(pt, ct_len);
        }
        return false;
    }
    __m128i rk[15];
    stone_aesni_256_expand_key(key, rk);
    bool ok = stone_gcm_hw_decrypt(rk, 14, iv, iv_len, aad, aad_len, ct, ct_len, tag, pt);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return ok;
}

STONE_AESNI_UNUSED static bool stone_aes128_gcm_encrypt_raw(
    const uint8_t key[16],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag)) {
        if (tag) stone_aesni_secure_zero(tag, 16);
        return false;
    }
    __m128i rk[11];
    stone_aesni_128_expand_key(key, rk);
    stone_gcm_hw_encrypt(rk, 10, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return true;
}

STONE_AESNI_UNUSED static bool stone_aes128_gcm_decrypt_raw(
    const uint8_t key[16],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, ct, ct_len, pt, tag)) {
        if (pt && ct_len > 0 && (uint64_t)ct_len <= STONE_GCM_MAX_PT_LEN) {
            stone_aesni_secure_zero(pt, ct_len);
        }
        return false;
    }
    __m128i rk[11];
    stone_aesni_128_expand_key(key, rk);
    bool ok = stone_gcm_hw_decrypt(rk, 10, iv, iv_len, aad, aad_len, ct, ct_len, tag, pt);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return ok;
}

#else /* Portable Constant-Time Software Fallback (Zero Lookup Tables) */

STONE_AESNI_UNUSED static inline const char *stone_aes_hw_backend(void) {
    return "portable-ct-sw";
}

static inline uint8_t stone_aes_xtime(uint8_t b) {
    uint8_t hi = (uint8_t)(0U - (uint32_t)(b >> 7));
    return (uint8_t)((b << 1) ^ (0x1bU & hi));
}

/* Constant-time branchless GF(2^8) multiplication modulo x^8 + x^4 + x^3 + x + 1 (0x11b). */
static inline uint8_t stone_gf256_mul_ct(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) {
        uint8_t mask = (uint8_t)(0U - (uint32_t)(b & 1U));
        p ^= (uint8_t)(a & mask);
        a = stone_aes_xtime(a);
        b >>= 1;
    }
    return p;
}

static inline uint8_t stone_rotl8(uint8_t x, unsigned int n) {
    return (uint8_t)((x << n) | (x >> (8U - n)));
}

/* Algebraic constant-time AES S-box over GF(2^8) with ZERO lookup tables:
 * computes y = x^254 (multiplicative inverse with 0 -> 0) via an 11-op addition chain,
 * followed by the FIPS 197 GF(2) affine transform.
 */
static uint8_t stone_aes_sbox_ct(uint8_t x) {
    uint8_t x2   = stone_gf256_mul_ct(x, x);
    uint8_t x3   = stone_gf256_mul_ct(x2, x);
    uint8_t x6   = stone_gf256_mul_ct(x3, x3);
    uint8_t x12  = stone_gf256_mul_ct(x6, x6);
    uint8_t x15  = stone_gf256_mul_ct(x12, x3);
    uint8_t x30  = stone_gf256_mul_ct(x15, x15);
    uint8_t x60  = stone_gf256_mul_ct(x30, x30);
    uint8_t x120 = stone_gf256_mul_ct(x60, x60);
    uint8_t x240 = stone_gf256_mul_ct(x120, x120);
    uint8_t x252 = stone_gf256_mul_ct(x240, x12);
    uint8_t y    = stone_gf256_mul_ct(x252, x2);

    return (uint8_t)(
        y
        ^ stone_rotl8(y, 1U)
        ^ stone_rotl8(y, 2U)
        ^ stone_rotl8(y, 3U)
        ^ stone_rotl8(y, 4U)
        ^ 0x63U
    );
}

static inline uint32_t stone_aes_subword_ct(uint32_t v) {
    return ((uint32_t)stone_aes_sbox_ct((uint8_t)(v >> 24)) << 24)
         | ((uint32_t)stone_aes_sbox_ct((uint8_t)(v >> 16)) << 16)
         | ((uint32_t)stone_aes_sbox_ct((uint8_t)(v >> 8)) << 8)
         | (uint32_t)stone_aes_sbox_ct((uint8_t)(v));
}

static void stone_aes128_expand_key_sw(const uint8_t key[16], uint8_t rk[11][16]) {
    static const uint8_t rcon[11] = {
        0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
    };
    uint32_t w[44];
    for (int i = 0; i < 4; i++) {
        w[i] = stone_aesni_be32(key + i * 4);
    }
    for (int i = 4; i < 44; i++) {
        uint32_t temp = w[i - 1];
        if ((i % 4) == 0) {
            temp = (temp << 8) | (temp >> 24);
            temp = stone_aes_subword_ct(temp) ^ ((uint32_t)rcon[i / 4] << 24);
        }
        w[i] = w[i - 4] ^ temp;
    }
    for (int r = 0; r < 11; r++) {
        for (int c = 0; c < 4; c++) {
            stone_aesni_put_be32(rk[r] + c * 4, w[r * 4 + c]);
        }
    }
    stone_aesni_secure_zero(w, sizeof(w));
}

static void stone_aes256_expand_key_sw(const uint8_t key[32], uint8_t rk[15][16]) {
    static const uint8_t rcon[10] = {
        0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b
    };
    uint32_t w[60];
    for (int i = 0; i < 8; i++) {
        w[i] = stone_aesni_be32(key + i * 4);
    }
    for (int i = 8; i < 60; i++) {
        uint32_t temp = w[i - 1];
        if ((i % 8) == 0) {
            temp = (temp << 8) | (temp >> 24);
            temp = stone_aes_subword_ct(temp) ^ ((uint32_t)rcon[i / 8] << 24);
        } else if ((i % 8) == 4) {
            temp = stone_aes_subword_ct(temp);
        }
        w[i] = w[i - 8] ^ temp;
    }
    for (int r = 0; r < 15; r++) {
        for (int c = 0; c < 4; c++) {
            stone_aesni_put_be32(rk[r] + c * 4, w[r * 4 + c]);
        }
    }
    stone_aesni_secure_zero(w, sizeof(w));
}

static void stone_aes_encrypt_block_sw(
    const uint8_t rk[][16], int nr,
    const uint8_t in[16], uint8_t out[16]
) {
    uint8_t st[16];
    for (int i = 0; i < 16; i++) {
        st[i] = (uint8_t)(in[i] ^ rk[0][i]);
    }
    for (int round = 1; round <= nr; round++) {
        for (int i = 0; i < 16; i++) {
            st[i] = stone_aes_sbox_ct(st[i]);
        }
        uint8_t t1 = st[1]; st[1] = st[5]; st[5] = st[9]; st[9] = st[13]; st[13] = t1;
        uint8_t t2 = st[2]; st[2] = st[10]; st[10] = t2;
        t2 = st[6]; st[6] = st[14]; st[14] = t2;
        uint8_t t3 = st[15]; st[15] = st[11]; st[11] = st[7]; st[7] = st[3]; st[3] = t3;
        if (round < nr) {
            for (int c = 0; c < 4; c++) {
                int i = c * 4;
                uint8_t s0 = st[i], s1 = st[i + 1], s2 = st[i + 2], s3 = st[i + 3];
                uint8_t t = (uint8_t)(s0 ^ s1 ^ s2 ^ s3);
                st[i]     = (uint8_t)(s0 ^ t ^ stone_aes_xtime((uint8_t)(s0 ^ s1)));
                st[i + 1] = (uint8_t)(s1 ^ t ^ stone_aes_xtime((uint8_t)(s1 ^ s2)));
                st[i + 2] = (uint8_t)(s2 ^ t ^ stone_aes_xtime((uint8_t)(s2 ^ s3)));
                st[i + 3] = (uint8_t)(s3 ^ t ^ stone_aes_xtime((uint8_t)(s3 ^ s0)));
            }
        }
        for (int i = 0; i < 16; i++) {
            st[i] ^= rk[round][i];
        }
    }
    memcpy(out, st, 16);
    stone_aesni_secure_zero(st, sizeof(st));
}

static void stone_gcm_gf128_mul_sw(
    uint64_t x_hi, uint64_t x_lo,
    uint64_t y_hi, uint64_t y_lo,
    uint64_t *out_hi, uint64_t *out_lo
) {
    uint64_t z_hi = 0, z_lo = 0;
    uint64_t v_hi = y_hi, v_lo = y_lo;
    for (int i = 0; i < 64; i++) {
        uint64_t mask = 0ULL - ((x_hi >> (63 - i)) & 1ULL);
        z_hi ^= v_hi & mask;
        z_lo ^= v_lo & mask;
        uint64_t lsb = 0ULL - (v_lo & 1ULL);
        v_lo = (v_lo >> 1) | (v_hi << 63);
        v_hi = (v_hi >> 1) ^ (0xe100000000000000ULL & lsb);
    }
    for (int i = 0; i < 64; i++) {
        uint64_t mask = 0ULL - ((x_lo >> (63 - i)) & 1ULL);
        z_hi ^= v_hi & mask;
        z_lo ^= v_lo & mask;
        uint64_t lsb = 0ULL - (v_lo & 1ULL);
        v_lo = (v_lo >> 1) | (v_hi << 63);
        v_hi = (v_hi >> 1) ^ (0xe100000000000000ULL & lsb);
    }
    *out_hi = z_hi;
    *out_lo = z_lo;
}

static void stone_gcm_ghash_blocks_sw(
    uint64_t h_hi, uint64_t h_lo,
    uint64_t *y_hi, uint64_t *y_lo,
    const uint8_t *data, size_t len
) {
    size_t pos = 0;
    while (pos + 16 <= len) {
        uint64_t b_hi = stone_aesni_be64(data + pos);
        uint64_t b_lo = stone_aesni_be64(data + pos + 8);
        stone_gcm_gf128_mul_sw(*y_hi ^ b_hi, *y_lo ^ b_lo, h_hi, h_lo, y_hi, y_lo);
        pos += 16;
    }
    if (pos < len) {
        uint8_t blk[16];
        memset(blk, 0, sizeof(blk));
        memcpy(blk, data + pos, len - pos);
        uint64_t b_hi = stone_aesni_be64(blk);
        uint64_t b_lo = stone_aesni_be64(blk + 8);
        stone_gcm_gf128_mul_sw(*y_hi ^ b_hi, *y_lo ^ b_lo, h_hi, h_lo, y_hi, y_lo);
        stone_aesni_secure_zero(blk, sizeof(blk));
    }
}

static void stone_gcm_inc32_sw(uint8_t cb[16]) {
    uint32_t ctr = stone_aesni_be32(cb + 12) + 1U;
    stone_aesni_put_be32(cb + 12, ctr);
}

static void stone_gcm_gctr_sw(
    const uint8_t rk[][16], int nr, const uint8_t icb[16],
    const uint8_t *in, uint8_t *out, size_t len
) {
    uint8_t cb[16], ks[16];
    memcpy(cb, icb, 16);
    size_t pos = 0;
    while (pos < len) {
        stone_aes_encrypt_block_sw(rk, nr, cb, ks);
        size_t chunk = (len - pos < 16) ? (len - pos) : 16;
        for (size_t i = 0; i < chunk; i++) {
            out[pos + i] = (uint8_t)(in[pos + i] ^ ks[i]);
        }
        stone_gcm_inc32_sw(cb);
        pos += chunk;
    }
    stone_aesni_secure_zero(ks, sizeof(ks));
    stone_aesni_secure_zero(cb, sizeof(cb));
}

static void stone_gcm_derive_j0_sw(
    uint64_t h_hi, uint64_t h_lo,
    const uint8_t *iv, size_t iv_len,
    uint8_t j0[16]
) {
    if (iv_len == 12) {
        memcpy(j0, iv, 12);
        j0[12] = 0;
        j0[13] = 0;
        j0[14] = 0;
        j0[15] = 1;
    } else {
        uint64_t y_hi = 0, y_lo = 0;
        if (iv_len > 0) {
            stone_gcm_ghash_blocks_sw(h_hi, h_lo, &y_hi, &y_lo, iv, iv_len);
        }
        uint64_t nbits = (uint64_t)iv_len * 8ULL;
        stone_gcm_gf128_mul_sw(y_hi, y_lo ^ nbits, h_hi, h_lo, &y_hi, &y_lo);
        stone_aesni_put_be64(j0, y_hi);
        stone_aesni_put_be64(j0 + 8, y_lo);
    }
}

static void stone_gcm_compute_tag_sw(
    const uint8_t rk[][16], int nr,
    uint64_t h_hi, uint64_t h_lo,
    const uint8_t j0[16],
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    uint8_t tag[16]
) {
    uint64_t y_hi = 0, y_lo = 0;
    if (aad_len > 0) {
        stone_gcm_ghash_blocks_sw(h_hi, h_lo, &y_hi, &y_lo, aad, aad_len);
    }
    if (ct_len > 0) {
        stone_gcm_ghash_blocks_sw(h_hi, h_lo, &y_hi, &y_lo, ct, ct_len);
    }
    uint64_t aad_bits = (uint64_t)aad_len * 8ULL;
    uint64_t ct_bits = (uint64_t)ct_len * 8ULL;
    stone_gcm_gf128_mul_sw(y_hi ^ aad_bits, y_lo ^ ct_bits, h_hi, h_lo, &y_hi, &y_lo);
    uint8_t s[16], ej0[16];
    stone_aesni_put_be64(s, y_hi);
    stone_aesni_put_be64(s + 8, y_lo);
    stone_aes_encrypt_block_sw(rk, nr, j0, ej0);
    for (int i = 0; i < 16; i++) {
        tag[i] = (uint8_t)(s[i] ^ ej0[i]);
    }
    stone_aesni_secure_zero(ej0, sizeof(ej0));
    stone_aesni_secure_zero(s, sizeof(s));
}

static void stone_gcm_sw_encrypt(
    const uint8_t rk[][16], int nr,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    uint8_t zero[16] = {0};
    uint8_t h_blk[16], j0[16], icb[16];
    stone_aes_encrypt_block_sw(rk, nr, zero, h_blk);
    uint64_t h_hi = stone_aesni_be64(h_blk);
    uint64_t h_lo = stone_aesni_be64(h_blk + 8);
    stone_gcm_derive_j0_sw(h_hi, h_lo, iv, iv_len, j0);
    memcpy(icb, j0, 16);
    stone_gcm_inc32_sw(icb);
    if (pt_len > 0) {
        stone_gcm_gctr_sw(rk, nr, icb, pt, ct, pt_len);
    }
    stone_gcm_compute_tag_sw(rk, nr, h_hi, h_lo, j0, aad, aad_len, ct, pt_len, tag);
    stone_aesni_secure_zero(h_blk, sizeof(h_blk));
    stone_aesni_secure_zero(j0, sizeof(j0));
    stone_aesni_secure_zero(icb, sizeof(icb));
}

static bool stone_gcm_sw_decrypt(
    const uint8_t rk[][16], int nr,
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    uint8_t zero[16] = {0};
    uint8_t h_blk[16], j0[16], expected[16];
    stone_aes_encrypt_block_sw(rk, nr, zero, h_blk);
    uint64_t h_hi = stone_aesni_be64(h_blk);
    uint64_t h_lo = stone_aesni_be64(h_blk + 8);
    stone_gcm_derive_j0_sw(h_hi, h_lo, iv, iv_len, j0);
    stone_gcm_compute_tag_sw(rk, nr, h_hi, h_lo, j0, aad, aad_len, ct, ct_len, expected);
    bool ok = stone_aesni_ct_memeq(expected, tag, 16);
    if (ok) {
        if (ct_len > 0) {
            uint8_t icb[16];
            memcpy(icb, j0, 16);
            stone_gcm_inc32_sw(icb);
            stone_gcm_gctr_sw(rk, nr, icb, ct, pt, ct_len);
            stone_aesni_secure_zero(icb, sizeof(icb));
        }
    } else {
        if (pt && ct_len > 0) {
            stone_aesni_secure_zero(pt, ct_len);
        }
    }
    stone_aesni_secure_zero(h_blk, sizeof(h_blk));
    stone_aesni_secure_zero(j0, sizeof(j0));
    stone_aesni_secure_zero(expected, sizeof(expected));
    return ok;
}

STONE_AESNI_UNUSED static bool stone_aes256_gcm_encrypt_raw(
    const uint8_t key[32],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag)) {
        if (tag) stone_aesni_secure_zero(tag, 16);
        return false;
    }
    uint8_t rk[15][16];
    stone_aes256_expand_key_sw(key, rk);
    stone_gcm_sw_encrypt((const uint8_t (*)[16])rk, 14, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return true;
}

STONE_AESNI_UNUSED static bool stone_aes256_gcm_decrypt_raw(
    const uint8_t key[32],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, ct, ct_len, pt, tag)) {
        if (pt && ct_len > 0 && (uint64_t)ct_len <= STONE_GCM_MAX_PT_LEN) {
            stone_aesni_secure_zero(pt, ct_len);
        }
        return false;
    }
    uint8_t rk[15][16];
    stone_aes256_expand_key_sw(key, rk);
    bool ok = stone_gcm_sw_decrypt((const uint8_t (*)[16])rk, 14, iv, iv_len, aad, aad_len, ct, ct_len, tag, pt);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return ok;
}

STONE_AESNI_UNUSED static bool stone_aes128_gcm_encrypt_raw(
    const uint8_t key[16],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *pt, size_t pt_len,
    uint8_t *ct, uint8_t tag[16]
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag)) {
        if (tag) stone_aesni_secure_zero(tag, 16);
        return false;
    }
    uint8_t rk[11][16];
    stone_aes128_expand_key_sw(key, rk);
    stone_gcm_sw_encrypt((const uint8_t (*)[16])rk, 10, iv, iv_len, aad, aad_len, pt, pt_len, ct, tag);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return true;
}

STONE_AESNI_UNUSED static bool stone_aes128_gcm_decrypt_raw(
    const uint8_t key[16],
    const uint8_t *iv, size_t iv_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *ct, size_t ct_len,
    const uint8_t tag[16],
    uint8_t *pt
) {
    if (!stone_gcm_validate_params(key, iv, iv_len, aad, aad_len, ct, ct_len, pt, tag)) {
        if (pt && ct_len > 0 && (uint64_t)ct_len <= STONE_GCM_MAX_PT_LEN) {
            stone_aesni_secure_zero(pt, ct_len);
        }
        return false;
    }
    uint8_t rk[11][16];
    stone_aes128_expand_key_sw(key, rk);
    bool ok = stone_gcm_sw_decrypt((const uint8_t (*)[16])rk, 10, iv, iv_len, aad, aad_len, ct, ct_len, tag, pt);
    stone_aesni_secure_zero(rk, sizeof(rk));
    return ok;
}

#endif /* __x86_64__ && __AES__ && __PCLMUL__ */


#ifdef STONE_USE_PQC
/* === Self-Contained Zero-Dependency Post-Quantum Crypto & PQ-TLS 1.3 Runtime === */
/* Implements: NIST FIPS 202, NIST FIPS 203 (ML-KEM-768), WOTS+ (SHAKE-256),       */
/* NIST FIPS 180-4 (SHA-256/512), RFC 4231 (HMAC-SHA256), NIST SP 800-38D AES-GCM  */

static bool stone_csprng_fill(uint8_t *buf, size_t len) {
    return stone_random_bytes(buf, len);
}

static inline uint32_t stone_rotr32(uint32_t x, unsigned int n) {
    return (x >> n) | (x << (32U - n));
}

static inline uint64_t stone_rotr64(uint64_t x, unsigned int n) {
    return (x >> n) | (x << (64U - n));
}

static inline uint32_t stone_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline uint64_t stone_be64(const uint8_t *p) {
    return ((uint64_t)stone_be32(p) << 32) | (uint64_t)stone_be32(p + 4);
}

static inline void stone_put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

static inline void stone_put_be64(uint8_t *p, uint64_t v) {
    stone_put_be32(p, (uint32_t)(v >> 32));
    stone_put_be32(p + 4, (uint32_t)(v & 0xffffffffULL));
}

/* --- NIST FIPS 180-4 SHA-256 --- */
static void stone_sha256_compress(uint32_t h[8], const uint8_t block[64]) {
    static const uint32_t k[64] = {
        0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
        0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
        0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
        0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
        0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
        0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
        0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
        0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
    };
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = stone_be32(block + i * 4);
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = stone_rotr32(w[i - 15], 7U) ^ stone_rotr32(w[i - 15], 18U) ^ (w[i - 15] >> 3);
        uint32_t s1 = stone_rotr32(w[i - 2], 17U) ^ stone_rotr32(w[i - 2], 19U) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = stone_rotr32(e, 6U) ^ stone_rotr32(e, 11U) ^ stone_rotr32(e, 25U);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = hh + s1 + ch + k[i] + w[i];
        uint32_t s0 = stone_rotr32(a, 2U) ^ stone_rotr32(a, 13U) ^ stone_rotr32(a, 22U);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    stone_secure_zero(w, sizeof(w));
}

static void stone_sha256_raw(const uint8_t *data, size_t len, uint8_t out[32]) {
    uint32_t h[8] = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
    };
    size_t pos = 0;
    while (pos + 64 <= len) {
        stone_sha256_compress(h, data + pos);
        pos += 64;
    }
    uint8_t tail[128];
    memset(tail, 0, sizeof(tail));
    size_t rem = len - pos;
    if (rem > 0) memcpy(tail, data + pos, rem);
    tail[rem] = 0x80;
    size_t pad_len = (rem < 56) ? 64 : 128;
    stone_put_be64(tail + pad_len - 8, (uint64_t)len * 8ULL);
    stone_sha256_compress(h, tail);
    if (pad_len == 128) stone_sha256_compress(h, tail + 64);
    for (int i = 0; i < 8; i++) stone_put_be32(out + i * 4, h[i]);
    stone_secure_zero(h, sizeof(h));
    stone_secure_zero(tail, sizeof(tail));
}

/* --- NIST FIPS 180-4 SHA-512 --- */
static void stone_sha512_compress(uint64_t h[8], const uint8_t block[128]) {
    static const uint64_t k[80] = {
        0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
        0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
        0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
        0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
        0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
        0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
        0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
        0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
        0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
        0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
        0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
        0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
        0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
        0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
        0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
        0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
        0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
        0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
        0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
        0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
    };
    uint64_t w[80];
    for (int i = 0; i < 16; i++) w[i] = stone_be64(block + i * 8);
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = stone_rotr64(w[i - 15], 1U) ^ stone_rotr64(w[i - 15], 8U) ^ (w[i - 15] >> 7);
        uint64_t s1 = stone_rotr64(w[i - 2], 19U) ^ stone_rotr64(w[i - 2], 61U) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t s1 = stone_rotr64(e, 14U) ^ stone_rotr64(e, 18U) ^ stone_rotr64(e, 41U);
        uint64_t ch = (e & f) ^ ((~e) & g);
        uint64_t t1 = hh + s1 + ch + k[i] + w[i];
        uint64_t s0 = stone_rotr64(a, 28U) ^ stone_rotr64(a, 34U) ^ stone_rotr64(a, 39U);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = s0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    stone_secure_zero(w, sizeof(w));
}

static void stone_sha512_raw(const uint8_t *data, size_t len, uint8_t out[64]) {
    uint64_t h[8] = {
        0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
        0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
    };
    size_t pos = 0;
    while (pos + 128 <= len) {
        stone_sha512_compress(h, data + pos);
        pos += 128;
    }
    uint8_t tail[256];
    memset(tail, 0, sizeof(tail));
    size_t rem = len - pos;
    if (rem > 0) memcpy(tail, data + pos, rem);
    tail[rem] = 0x80;
    size_t pad_len = (rem < 112) ? 128 : 256;
    stone_put_be64(tail + pad_len - 16, (uint64_t)len >> 61);
    stone_put_be64(tail + pad_len - 8, (uint64_t)len * 8ULL);
    stone_sha512_compress(h, tail);
    if (pad_len == 256) stone_sha512_compress(h, tail + 128);
    for (int i = 0; i < 8; i++) stone_put_be64(out + i * 8, h[i]);
    stone_secure_zero(h, sizeof(h));
    stone_secure_zero(tail, sizeof(tail));
}

/* --- RFC 4231 HMAC-SHA256 --- */
static void stone_hmac_sha256_raw(
    const uint8_t *key, size_t key_len,
    const uint8_t *data, size_t data_len,
    uint8_t out[32]
) {
    uint8_t k_block[64];
    memset(k_block, 0, sizeof(k_block));
    if (key_len > 64) {
        stone_sha256_raw(key, key_len, k_block);
    } else if (key_len > 0) {
        memcpy(k_block, key, key_len);
    }
    uint8_t *inner = (uint8_t *)malloc(64 + data_len);
    if (!inner) {
        stone_secure_zero(k_block, sizeof(k_block));
        stone_fail_typed("CryptoError", "HMAC-SHA256: out of memory");
    }
    for (int i = 0; i < 64; i++) inner[i] = (uint8_t)(k_block[i] ^ 0x36);
    if (data_len > 0) memcpy(inner + 64, data, data_len);
    uint8_t inner_hash[32];
    stone_sha256_raw(inner, 64 + data_len, inner_hash);
    stone_secure_zero(inner, 64 + data_len);
    free(inner);

    uint8_t outer[96];
    for (int i = 0; i < 64; i++) outer[i] = (uint8_t)(k_block[i] ^ 0x5c);
    memcpy(outer + 64, inner_hash, 32);
    stone_sha256_raw(outer, 96, out);
    stone_secure_zero(k_block, sizeof(k_block));
    stone_secure_zero(inner_hash, sizeof(inner_hash));
    stone_secure_zero(outer, sizeof(outer));
}

/* AES-128/256-GCM (x86-64 AES-NI + PCLMULQDQ hardware acceleration with portable CT fallback)
 * is provided immediately above by crate::runtime_aesni::C_RUNTIME_AESNI. */

/* --- NIST FIPS 203 ML-KEM-768 (n=256, q=3329, k=3, eta1=2, eta2=2, du=10, dv=4) --- */
static const int16_t STONE_MLKEM_ZETAS[128] = {
       1, 1729, 2580, 3289, 2642,  630, 1897,  848, 1062, 1919,  193,  797, 2786, 3260,  569, 1746,
     296, 2447, 1339, 1476, 3046,   56, 2240, 1333, 1426, 2094,  535, 2882, 2393, 2879, 1974,  821,
     289,  331, 3253, 1756, 1197, 2304, 2277, 2055,  650, 1977, 2513,  632, 2865,   33, 1320, 1915,
    2319, 1435,  807,  452, 1438, 2868, 1534, 2402, 2647, 2617, 1481,  648, 2474, 3110, 1227,  910,
      17, 2761,  583, 2649, 1637,  723, 2288, 1100, 1409, 2662, 3281,  233,  756, 2156, 3015, 3050,
    1703, 1651, 2789, 1789, 1847,  952, 1461, 2687,  939, 2308, 2437, 2388,  733, 2337,  268,  641,
    1584, 2298, 2037, 3220,  375, 2549, 2090, 1645, 1063,  319, 2773,  757, 2099,  561, 2466, 2594,
    2804, 1092,  403, 1026, 1143, 2150, 2775,  886, 1722, 1212, 1874, 1029, 2110, 2935,  885, 2154
};

static inline int16_t stone_fq_reduce_u32(uint32_t a) {
    uint64_t t = ((uint64_t)a * 20158ULL) >> 26;
    int32_t r = (int32_t)(a - (uint32_t)(t * 3329ULL));
    int32_t d = r - 3329;
    uint32_t neg = ((uint32_t)d) >> 31;
    return (int16_t)(d + (int32_t)(3329U & (0U - neg)));
}

static inline int16_t stone_fq_add(int16_t a, int16_t b) {
    int32_t d = (int32_t)a + (int32_t)b - 3329;
    uint32_t neg = ((uint32_t)d) >> 31;
    return (int16_t)(d + (int32_t)(3329U & (0U - neg)));
}

static inline int16_t stone_fq_sub(int16_t a, int16_t b) {
    int32_t d = (int32_t)a - (int32_t)b;
    uint32_t neg = ((uint32_t)d) >> 31;
    return (int16_t)(d + (int32_t)(3329U & (0U - neg)));
}

static inline int16_t stone_fq_mul(int16_t a, int16_t b) {
    return stone_fq_reduce_u32((uint32_t)(uint16_t)a * (uint32_t)(uint16_t)b);
}

static inline uint16_t stone_mlkem_compress(int16_t x, unsigned int d) {
    uint64_t u = (((uint64_t)(uint16_t)x) << (d + 1U)) + 3329ULL;
    uint64_t q = (u * 20642679ULL) >> 37;
    return (uint16_t)(q & ((1ULL << d) - 1ULL));
}

static inline int16_t stone_mlkem_decompress(uint16_t y, unsigned int d) {
    return (int16_t)((((uint32_t)y * 3329U) + (1U << (d - 1U))) >> d);
}

static void stone_mlkem_ntt(int16_t f[256]) {
    size_t idx = 1;
    for (size_t len = 128; len >= 2; len >>= 1) {
        for (size_t start = 0; start < 256; start += 2 * len) {
            int16_t zeta = STONE_MLKEM_ZETAS[idx++];
            for (size_t j = start; j < start + len; j++) {
                int16_t t = stone_fq_mul(zeta, f[j + len]);
                f[j + len] = stone_fq_sub(f[j], t);
                f[j] = stone_fq_add(f[j], t);
            }
        }
    }
}

static void stone_mlkem_inv_ntt(int16_t f[256]) {
    size_t idx = 127;
    for (size_t len = 2; len <= 128; len <<= 1) {
        for (size_t start = 0; start < 256; start += 2 * len) {
            int16_t zeta = STONE_MLKEM_ZETAS[idx--];
            for (size_t j = start; j < start + len; j++) {
                int16_t t = f[j];
                f[j] = stone_fq_add(t, f[j + len]);
                f[j + len] = stone_fq_mul(zeta, stone_fq_sub(f[j + len], t));
            }
        }
    }
    for (size_t j = 0; j < 256; j++) {
        f[j] = stone_fq_mul(f[j], 3303);
    }
}

static void stone_mlkem_basemul_acc(int16_t acc[256], const int16_t a[256], const int16_t b[256]) {
    for (size_t i = 0; i < 128; i++) {
        int16_t z = STONE_MLKEM_ZETAS[64 + (i >> 1)];
        int16_t gamma = ((i & 1U) == 0U) ? z : stone_fq_sub(0, z);
        int16_t a0 = a[2 * i], a1 = a[2 * i + 1];
        int16_t b0 = b[2 * i], b1 = b[2 * i + 1];
        int16_t c0 = stone_fq_add(stone_fq_mul(a0, b0), stone_fq_mul(stone_fq_mul(a1, b1), gamma));
        int16_t c1 = stone_fq_add(stone_fq_mul(a0, b1), stone_fq_mul(a1, b0));
        acc[2 * i] = stone_fq_add(acc[2 * i], c0);
        acc[2 * i + 1] = stone_fq_add(acc[2 * i + 1], c1);
    }
}

static void stone_mlkem_sample_ntt(const uint8_t rho[32], uint8_t j, uint8_t i, int16_t poly[256]) {
    StoneKeccakSponge sp;
    uint8_t seed[34];
    memcpy(seed, rho, 32);
    seed[32] = j;
    seed[33] = i;
    stone_keccak_init(&sp, 168);
    stone_keccak_absorb(&sp, seed, 34);
    stone_keccak_finalize(&sp, 0x1f);
    size_t cnt = 0;
    uint8_t buf[3];
    while (cnt < 256) {
        stone_keccak_squeeze(&sp, buf, 3);
        uint16_t d1 = (uint16_t)buf[0] | ((uint16_t)(buf[1] & 0x0fU) << 8);
        uint16_t d2 = (uint16_t)(buf[1] >> 4) | ((uint16_t)buf[2] << 4);
        if (d1 < 3329U) poly[cnt++] = (int16_t)d1;
        if (d2 < 3329U && cnt < 256) poly[cnt++] = (int16_t)d2;
    }
}

static void stone_mlkem_sample_cbd2(const uint8_t sigma[32], uint8_t nonce, int16_t poly[256]) {
    uint8_t inp[33], buf[128];
    memcpy(inp, sigma, 32);
    inp[32] = nonce;
    stone_shake256_raw(inp, 33, buf, 128);
    for (size_t i = 0; i < 128; i++) {
        uint8_t b = buf[i];
        int16_t x0 = (int16_t)((b & 1U) + ((b >> 1) & 1U));
        int16_t y0 = (int16_t)(((b >> 2) & 1U) + ((b >> 3) & 1U));
        poly[2 * i] = stone_fq_sub(x0, y0);
        int16_t x1 = (int16_t)(((b >> 4) & 1U) + ((b >> 5) & 1U));
        int16_t y1 = (int16_t)(((b >> 6) & 1U) + ((b >> 7) & 1U));
        poly[2 * i + 1] = stone_fq_sub(x1, y1);
    }
    stone_secure_zero(inp, sizeof(inp));
    stone_secure_zero(buf, sizeof(buf));
}

static void stone_mlkem_encode_12(const int16_t poly[256], uint8_t out[384]) {
    for (size_t i = 0; i < 128; i++) {
        uint16_t a = (uint16_t)poly[2 * i];
        uint16_t b = (uint16_t)poly[2 * i + 1];
        out[3 * i]     = (uint8_t)(a & 0xffU);
        out[3 * i + 1] = (uint8_t)(((a >> 8) & 0x0fU) | ((b & 0x0fU) << 4));
        out[3 * i + 2] = (uint8_t)((b >> 4) & 0xffU);
    }
}

static bool stone_mlkem_decode_12_checked(const uint8_t inp[384], int16_t poly[256]) {
    for (size_t i = 0; i < 128; i++) {
        uint16_t a = (uint16_t)inp[3 * i] | ((uint16_t)(inp[3 * i + 1] & 0x0fU) << 8);
        uint16_t b = (uint16_t)(inp[3 * i + 1] >> 4) | ((uint16_t)inp[3 * i + 2] << 4);
        if (a >= 3329U || b >= 3329U) return false;
        poly[2 * i] = (int16_t)a;
        poly[2 * i + 1] = (int16_t)b;
    }
    return true;
}

static void stone_mlkem_encode_10_comp(const int16_t poly[256], uint8_t out[320]) {
    for (size_t i = 0; i < 64; i++) {
        uint16_t a0 = stone_mlkem_compress(poly[4 * i], 10U);
        uint16_t a1 = stone_mlkem_compress(poly[4 * i + 1], 10U);
        uint16_t a2 = stone_mlkem_compress(poly[4 * i + 2], 10U);
        uint16_t a3 = stone_mlkem_compress(poly[4 * i + 3], 10U);
        out[5 * i]     = (uint8_t)(a0 & 0xffU);
        out[5 * i + 1] = (uint8_t)(((a0 >> 8) & 0x03U) | ((a1 & 0x3fU) << 2));
        out[5 * i + 2] = (uint8_t)(((a1 >> 6) & 0x0fU) | ((a2 & 0x0fU) << 4));
        out[5 * i + 3] = (uint8_t)(((a2 >> 4) & 0x3fU) | ((a3 & 0x03U) << 6));
        out[5 * i + 4] = (uint8_t)((a3 >> 2) & 0xffU);
    }
}

static void stone_mlkem_decode_10_decomp(const uint8_t inp[320], int16_t poly[256]) {
    for (size_t i = 0; i < 64; i++) {
        uint16_t b0 = inp[5 * i], b1 = inp[5 * i + 1], b2 = inp[5 * i + 2], b3 = inp[5 * i + 3], b4 = inp[5 * i + 4];
        poly[4 * i]     = stone_mlkem_decompress((uint16_t)((b0 | (b1 << 8)) & 0x3ffU), 10U);
        poly[4 * i + 1] = stone_mlkem_decompress((uint16_t)(((b1 >> 2) | (b2 << 6)) & 0x3ffU), 10U);
        poly[4 * i + 2] = stone_mlkem_decompress((uint16_t)(((b2 >> 4) | (b3 << 4)) & 0x3ffU), 10U);
        poly[4 * i + 3] = stone_mlkem_decompress((uint16_t)(((b3 >> 6) | (b4 << 2)) & 0x3ffU), 10U);
    }
}

static void stone_mlkem_encode_4_comp(const int16_t poly[256], uint8_t out[128]) {
    for (size_t i = 0; i < 128; i++) {
        uint8_t a0 = (uint8_t)stone_mlkem_compress(poly[2 * i], 4U);
        uint8_t a1 = (uint8_t)stone_mlkem_compress(poly[2 * i + 1], 4U);
        out[i] = (uint8_t)((a0 & 0x0fU) | ((a1 & 0x0fU) << 4));
    }
}

static void stone_mlkem_decode_4_decomp(const uint8_t inp[128], int16_t poly[256]) {
    for (size_t i = 0; i < 128; i++) {
        poly[2 * i]     = stone_mlkem_decompress((uint16_t)(inp[i] & 0x0fU), 4U);
        poly[2 * i + 1] = stone_mlkem_decompress((uint16_t)((inp[i] >> 4) & 0x0fU), 4U);
    }
}

static void stone_mlkem_encode_1_comp(const int16_t poly[256], uint8_t out[32]) {
    for (size_t i = 0; i < 32; i++) {
        uint8_t b = 0;
        for (size_t j = 0; j < 8; j++) {
            b |= (uint8_t)((stone_mlkem_compress(poly[8 * i + j], 1U) & 1U) << j);
        }
        out[i] = b;
    }
}

static void stone_mlkem_decode_1_decomp(const uint8_t m[32], int16_t poly[256]) {
    for (size_t i = 0; i < 32; i++) {
        for (size_t j = 0; j < 8; j++) {
            uint16_t bit = (uint16_t)((m[i] >> j) & 1U);
            poly[8 * i + j] = stone_mlkem_decompress(bit, 1U);
        }
    }
}

static void stone_mlkem_kpke_keygen(const uint8_t d[32], uint8_t ek[1184], uint8_t dk_pke[1152]) {
    uint8_t g_in[33], g_out[64];
    memcpy(g_in, d, 32);
    g_in[32] = 3;
    stone_sha3_512_raw(g_in, 33, g_out);
    uint8_t rho[32], sigma[32];
    memcpy(rho, g_out, 32);
    memcpy(sigma, g_out + 32, 32);

    int16_t s_hat[3][256], e_hat[3][256], a_ij[256], t_hat[256];
    uint8_t nonce = 0;
    for (int i = 0; i < 3; i++) {
        stone_mlkem_sample_cbd2(sigma, nonce++, s_hat[i]);
        stone_mlkem_ntt(s_hat[i]);
    }
    for (int i = 0; i < 3; i++) {
        stone_mlkem_sample_cbd2(sigma, nonce++, e_hat[i]);
        stone_mlkem_ntt(e_hat[i]);
    }
    for (int i = 0; i < 3; i++) {
        memset(t_hat, 0, sizeof(t_hat));
        for (int j = 0; j < 3; j++) {
            stone_mlkem_sample_ntt(rho, (uint8_t)j, (uint8_t)i, a_ij);
            stone_mlkem_basemul_acc(t_hat, a_ij, s_hat[j]);
        }
        for (int c = 0; c < 256; c++) t_hat[c] = stone_fq_add(t_hat[c], e_hat[i][c]);
        stone_mlkem_encode_12(t_hat, ek + i * 384);
        stone_mlkem_encode_12(s_hat[i], dk_pke + i * 384);
    }
    memcpy(ek + 1152, rho, 32);
    stone_secure_zero(g_in, sizeof(g_in));
    stone_secure_zero(g_out, sizeof(g_out));
    stone_secure_zero(sigma, sizeof(sigma));
    stone_secure_zero(s_hat, sizeof(s_hat));
    stone_secure_zero(e_hat, sizeof(e_hat));
}

static bool stone_mlkem_kpke_encrypt(const uint8_t ek[1184], const uint8_t m[32], const uint8_t r[32], uint8_t ct[1088]) {
    int16_t t_hat[3][256];
    for (int i = 0; i < 3; i++) {
        if (!stone_mlkem_decode_12_checked(ek + i * 384, t_hat[i])) return false;
    }
    const uint8_t *rho = ek + 1152;
    int16_t y_hat[3][256], e1[3][256], e2[256], a_ji[256], u[256], v[256], mu[256];
    uint8_t nonce = 0;
    for (int i = 0; i < 3; i++) {
        stone_mlkem_sample_cbd2(r, nonce++, y_hat[i]);
        stone_mlkem_ntt(y_hat[i]);
    }
    for (int i = 0; i < 3; i++) stone_mlkem_sample_cbd2(r, nonce++, e1[i]);
    stone_mlkem_sample_cbd2(r, nonce, e2);

    for (int i = 0; i < 3; i++) {
        memset(u, 0, sizeof(u));
        for (int j = 0; j < 3; j++) {
            stone_mlkem_sample_ntt(rho, (uint8_t)i, (uint8_t)j, a_ji);
            stone_mlkem_basemul_acc(u, a_ji, y_hat[j]);
        }
        stone_mlkem_inv_ntt(u);
        for (int c = 0; c < 256; c++) u[c] = stone_fq_add(u[c], e1[i][c]);
        stone_mlkem_encode_10_comp(u, ct + i * 320);
    }

    memset(v, 0, sizeof(v));
    for (int i = 0; i < 3; i++) stone_mlkem_basemul_acc(v, t_hat[i], y_hat[i]);
    stone_mlkem_inv_ntt(v);
    stone_mlkem_decode_1_decomp(m, mu);
    for (int c = 0; c < 256; c++) v[c] = stone_fq_add(stone_fq_add(v[c], e2[c]), mu[c]);
    stone_mlkem_encode_4_comp(v, ct + 960);

    stone_secure_zero(y_hat, sizeof(y_hat));
    stone_secure_zero(e1, sizeof(e1));
    stone_secure_zero(e2, sizeof(e2));
    stone_secure_zero(mu, sizeof(mu));
    return true;
}

static bool stone_mlkem_kpke_decrypt(const uint8_t dk_pke[1152], const uint8_t ct[1088], uint8_t m[32]) {
    int16_t s_hat[3][256], u[256], su[256], v[256], w[256];
    for (int i = 0; i < 3; i++) {
        if (!stone_mlkem_decode_12_checked(dk_pke + i * 384, s_hat[i])) {
            stone_secure_zero(s_hat, sizeof(s_hat));
            return false;
        }
    }
    memset(su, 0, sizeof(su));
    for (int i = 0; i < 3; i++) {
        stone_mlkem_decode_10_decomp(ct + i * 320, u);
        stone_mlkem_ntt(u);
        stone_mlkem_basemul_acc(su, s_hat[i], u);
    }
    stone_mlkem_inv_ntt(su);
    stone_mlkem_decode_4_decomp(ct + 960, v);
    for (int c = 0; c < 256; c++) w[c] = stone_fq_sub(v[c], su[c]);
    stone_mlkem_encode_1_comp(w, m);
    stone_secure_zero(s_hat, sizeof(s_hat));
    stone_secure_zero(w, sizeof(w));
    return true;
}

static void stone_mlkem768_keygen_raw(const uint8_t d[32], const uint8_t z[32], uint8_t ek[1184], uint8_t dk[2400]) {
    stone_mlkem_kpke_keygen(d, ek, dk);
    memcpy(dk + 1152, ek, 1184);
    stone_sha3_256_raw(ek, 1184, dk + 2336);
    memcpy(dk + 2368, z, 32);
}

static bool stone_mlkem768_encaps_raw(const uint8_t ek[1184], const uint8_t m[32], uint8_t ct[1088], uint8_t ss[32]) {
    int16_t chk[256];
    for (int i = 0; i < 3; i++) {
        if (!stone_mlkem_decode_12_checked(ek + i * 384, chk)) return false;
    }
    uint8_t g_in[64], g_out[64];
    memcpy(g_in, m, 32);
    stone_sha3_256_raw(ek, 1184, g_in + 32);
    stone_sha3_512_raw(g_in, 64, g_out);
    memcpy(ss, g_out, 32);
    bool ok = stone_mlkem_kpke_encrypt(ek, m, g_out + 32, ct);
    stone_secure_zero(g_in, sizeof(g_in));
    stone_secure_zero(g_out, sizeof(g_out));
    return ok;
}

static bool stone_mlkem768_decaps_raw(const uint8_t dk[2400], const uint8_t ct[1088], uint8_t ss[32]) {
    const uint8_t *dk_pke = dk;
    const uint8_t *ek = dk + 1152;
    const uint8_t *h = dk + 2336;
    const uint8_t *z = dk + 2368;

    uint8_t h_check[32];
    stone_sha3_256_raw(ek, 1184, h_check);
    if (!stone_ct_memeq(h_check, h, 32)) return false;

    uint8_t m_prime[32], g_in[64], g_out[64], k_bar[32], ct_prime[1088];
    if (!stone_mlkem_kpke_decrypt(dk_pke, ct, m_prime)) return false;

    memcpy(g_in, m_prime, 32);
    memcpy(g_in + 32, h, 32);
    stone_sha3_512_raw(g_in, 64, g_out);

    uint8_t j_in[32 + 1088];
    memcpy(j_in, z, 32);
    memcpy(j_in + 32, ct, 1088);
    stone_shake256_raw(j_in, sizeof(j_in), k_bar, 32);

    bool ok = stone_mlkem_kpke_encrypt(ek, m_prime, g_out + 32, ct_prime);
    if (!ok) {
        stone_secure_zero(m_prime, sizeof(m_prime));
        stone_secure_zero(g_in, sizeof(g_in));
        stone_secure_zero(g_out, sizeof(g_out));
        stone_secure_zero(k_bar, sizeof(k_bar));
        stone_secure_zero(j_in, sizeof(j_in));
        return false;
    }

    /* Constant-time Fujisaki-Okamoto implicit rejection */
    volatile uint8_t diff = 0;
    for (size_t i = 0; i < 1088; i++) diff |= (uint8_t)(ct[i] ^ ct_prime[i]);
    uint8_t d = diff;
    uint8_t mask = (uint8_t)(0U - (((uint32_t)d | (uint32_t)(uint8_t)(0U - d)) >> 7));
    for (size_t i = 0; i < 32; i++) {
        ss[i] = (uint8_t)((g_out[i] & (uint8_t)(~mask)) | (k_bar[i] & mask));
    }

    stone_secure_zero(m_prime, sizeof(m_prime));
    stone_secure_zero(g_in, sizeof(g_in));
    stone_secure_zero(g_out, sizeof(g_out));
    stone_secure_zero(k_bar, sizeof(k_bar));
    stone_secure_zero(j_in, sizeof(j_in));
    return true;
}

/* --- Post-Quantum WOTS+ Signatures over SHAKE-256 (w=16, 67 chains, 256-bit) --- */
#define STONE_WOTS_CHAINS 67

static void stone_wots_chain(const uint8_t pub_seed[32], uint8_t chain_idx, uint8_t val[32], uint8_t start, uint8_t steps) {
    uint8_t inp[14 + 32 + 2 + 32];
    memcpy(inp, "STONE-WOTS+-v1", 14);
    memcpy(inp + 14, pub_seed, 32);
    inp[46] = chain_idx;
    for (uint8_t s = start; s < (uint8_t)(start + steps); s++) {
        inp[47] = s;
        memcpy(inp + 48, val, 32);
        stone_shake256_raw(inp, sizeof(inp), val, 32);
    }
    stone_secure_zero(inp, sizeof(inp));
}

static void stone_wots_sk_elem(const uint8_t sk_seed[32], const uint8_t pub_seed[32], uint8_t chain_idx, uint8_t out[32]) {
    uint8_t inp[14 + 32 + 32 + 1];
    memcpy(inp, "STONE-WOTS+-SK", 14);
    memcpy(inp + 14, sk_seed, 32);
    memcpy(inp + 46, pub_seed, 32);
    inp[78] = chain_idx;
    stone_shake256_raw(inp, sizeof(inp), out, 32);
    stone_secure_zero(inp, sizeof(inp));
}

static void stone_wots_msg_nibbles(const uint8_t *msg, size_t msg_len, uint8_t nibs[STONE_WOTS_CHAINS]) {
    uint8_t digest[32];
    stone_sha3_256_raw(msg, msg_len, digest);
    uint32_t csum = 0;
    for (int i = 0; i < 32; i++) {
        uint8_t hi = (uint8_t)((digest[i] >> 4) & 0x0fU);
        uint8_t lo = (uint8_t)(digest[i] & 0x0fU);
        nibs[2 * i] = hi;
        nibs[2 * i + 1] = lo;
        csum += (15U - hi) + (15U - lo);
    }
    nibs[64] = (uint8_t)((csum >> 8) & 0x0fU);
    nibs[65] = (uint8_t)((csum >> 4) & 0x0fU);
    nibs[66] = (uint8_t)(csum & 0x0fU);
}

static void stone_wots_pk_compress(const uint8_t pub_seed[32], const uint8_t pk_elems[STONE_WOTS_CHAINS * 32], uint8_t root[32]) {
    StoneKeccakSponge sp;
    stone_keccak_init(&sp, 136);
    stone_keccak_absorb(&sp, (const uint8_t *)"STONE-WOTS+-PK", 14);
    stone_keccak_absorb(&sp, pub_seed, 32);
    stone_keccak_absorb(&sp, pk_elems, STONE_WOTS_CHAINS * 32);
    stone_keccak_finalize(&sp, 0x1f);
    stone_keccak_squeeze(&sp, root, 32);
    stone_secure_zero(&sp, sizeof(sp));
}

static void stone_wots_keygen_raw(const uint8_t sk_seed[32], const uint8_t pub_seed[32], uint8_t pk[64], uint8_t sk[64]) {
    uint8_t pk_elems[STONE_WOTS_CHAINS * 32];
    for (int i = 0; i < STONE_WOTS_CHAINS; i++) {
        uint8_t elem[32];
        stone_wots_sk_elem(sk_seed, pub_seed, (uint8_t)i, elem);
        stone_wots_chain(pub_seed, (uint8_t)i, elem, 0, 15);
        memcpy(pk_elems + i * 32, elem, 32);
        stone_secure_zero(elem, sizeof(elem));
    }
    memcpy(pk, pub_seed, 32);
    stone_wots_pk_compress(pub_seed, pk_elems, pk + 32);
    memcpy(sk, sk_seed, 32);
    memcpy(sk + 32, pub_seed, 32);
}

static void stone_wots_sign_raw(const uint8_t sk[64], const uint8_t *msg, size_t msg_len, uint8_t sig[STONE_WOTS_CHAINS * 32]) {
    const uint8_t *sk_seed = sk;
    const uint8_t *pub_seed = sk + 32;
    uint8_t nibs[STONE_WOTS_CHAINS];
    stone_wots_msg_nibbles(msg, msg_len, nibs);
    for (int i = 0; i < STONE_WOTS_CHAINS; i++) {
        uint8_t elem[32];
        stone_wots_sk_elem(sk_seed, pub_seed, (uint8_t)i, elem);
        stone_wots_chain(pub_seed, (uint8_t)i, elem, 0, nibs[i]);
        memcpy(sig + i * 32, elem, 32);
        stone_secure_zero(elem, sizeof(elem));
    }
}

static bool stone_wots_verify_raw(const uint8_t pk[64], const uint8_t *msg, size_t msg_len, const uint8_t sig[STONE_WOTS_CHAINS * 32]) {
    const uint8_t *pub_seed = pk;
    const uint8_t *pk_root = pk + 32;
    uint8_t nibs[STONE_WOTS_CHAINS];
    stone_wots_msg_nibbles(msg, msg_len, nibs);
    uint8_t pk_elems[STONE_WOTS_CHAINS * 32];
    for (int i = 0; i < STONE_WOTS_CHAINS; i++) {
        uint8_t elem[32];
        memcpy(elem, sig + i * 32, 32);
        stone_wots_chain(pub_seed, (uint8_t)i, elem, nibs[i], (uint8_t)(15 - nibs[i]));
        memcpy(pk_elems + i * 32, elem, 32);
    }
    uint8_t cand_root[32];
    stone_wots_pk_compress(pub_seed, pk_elems, cand_root);
    return stone_ct_memeq(cand_root, pk_root, 32);
}

static StoneVal stone_bytes_pair_to_hex_str(const uint8_t *a, size_t alen, const uint8_t *b, size_t blen) {
    static const char hex[] = "0123456789abcdef";
    size_t out_len = alen * 2 + 1 + blen * 2;
    StoneStr *r = stone_str_alloc(out_len + 1);
    for (size_t i = 0; i < alen; i++) {
        r->data[i * 2]     = hex[(a[i] >> 4) & 0x0f];
        r->data[i * 2 + 1] = hex[a[i] & 0x0f];
    }
    r->data[alen * 2] = ':';
    size_t off = alen * 2 + 1;
    for (size_t i = 0; i < blen; i++) {
        r->data[off + i * 2]     = hex[(b[i] >> 4) & 0x0f];
        r->data[off + i * 2 + 1] = hex[b[i] & 0x0f];
    }
    r->len = out_len;
    r->data[out_len] = '\0';
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

/* === Stone Crypto Office Native Entrypoints === */
STONE_RT_FN StoneVal stone_crypto_provider_name(void) {
    return stone_str_cstr("Stone-PQC-1.0 (FIPS-202/203 + WOTS+ + AES-256-GCM, zero-deps)");
}

STONE_RT_FN StoneVal stone_crypto_sha256(StoneVal data_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ds = stone_val_to_str(data_v);
    uint8_t digest[32];
    stone_sha256_raw((const uint8_t *)ds->data, ds->len, digest);
    stone_tmp_flush(_tp);
    return stone_bytes_to_hex_str(digest, 32);
}

STONE_RT_FN StoneVal stone_crypto_sha512(StoneVal data_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ds = stone_val_to_str(data_v);
    uint8_t digest[64];
    stone_sha512_raw((const uint8_t *)ds->data, ds->len, digest);
    stone_tmp_flush(_tp);
    return stone_bytes_to_hex_str(digest, 64);
}

STONE_RT_FN StoneVal stone_crypto_hmac_sha256(StoneVal key_v, StoneVal data_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ks = stone_val_to_str(key_v);
    StoneStr *ds = stone_val_to_str(data_v);
    uint8_t mac[32];
    stone_hmac_sha256_raw((const uint8_t *)ks->data, ks->len, (const uint8_t *)ds->data, ds->len, mac);
    stone_tmp_flush(_tp);
    return stone_bytes_to_hex_str(mac, 32);
}

STONE_RT_FN StoneVal stone_crypto_sha3_256(StoneVal data_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ds = stone_val_to_str(data_v);
    uint8_t digest[32];
    stone_sha3_256_raw((const uint8_t *)ds->data, ds->len, digest);
    stone_tmp_flush(_tp);
    return stone_bytes_to_hex_str(digest, 32);
}

STONE_RT_FN StoneVal stone_crypto_shake256_hex(StoneVal data_v, int64_t out_bytes) {
    if (out_bytes <= 0) return stone_str("", 0);
    size_t n = (size_t)out_bytes;
    size_t _tp = stone_tmp_top;
    StoneStr *ds = stone_val_to_str(data_v);
    uint8_t *buf = (uint8_t *)malloc(n);
    if (!buf) {
        stone_tmp_flush(_tp);
        stone_fail_typed("CryptoError", "SHAKE-256: out of memory");
    }
    stone_shake256_raw((const uint8_t *)ds->data, ds->len, buf, n);
    stone_tmp_flush(_tp);
    StoneVal out = stone_bytes_to_hex_str(buf, n);
    stone_secure_zero(buf, n);
    free(buf);
    return out;
}

STONE_RT_FN StoneVal stone_crypto_mlkem768_keygen(void) {
    uint8_t d[32], z[32];
    if (!stone_csprng_fill(d, 32) || !stone_csprng_fill(z, 32)) {
        stone_secure_zero(d, 32);
        stone_secure_zero(z, 32);
        stone_fail_typed("CryptoError", "ML-KEM-768: OS CSPRNG failed");
    }
    uint8_t ek[1184], dk[2400];
    stone_mlkem768_keygen_raw(d, z, ek, dk);
    stone_secure_zero(d, 32);
    stone_secure_zero(z, 32);
    StoneVal out = stone_bytes_pair_to_hex_str(ek, 1184, dk, 2400);
    stone_secure_zero(dk, sizeof(dk));
    return out;
}

STONE_RT_FN StoneVal stone_crypto_mlkem768_encaps(StoneVal pk_hex_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ps = stone_val_to_str(pk_hex_v);
    uint8_t *pk = NULL; size_t pk_len = 0;
    bool ok_pk = stone_hex_decode_raw(ps->data, ps->len, &pk, &pk_len);
    stone_tmp_flush(_tp);
    if (!ok_pk || pk_len != 1184) {
        free(pk);
        stone_fail_typed("CryptoError", "ML-KEM-768: encapsulation key must be 1184 bytes");
    }
    uint8_t m[32];
    if (!stone_csprng_fill(m, 32)) {
        free(pk);
        stone_fail_typed("CryptoError", "ML-KEM-768: OS CSPRNG failed");
    }
    uint8_t ct[1088], ss[32];
    bool ok = stone_mlkem768_encaps_raw(pk, m, ct, ss);
    free(pk);
    stone_secure_zero(m, 32);
    if (!ok) {
        stone_secure_zero(ss, 32);
        stone_fail_typed("CryptoError", "ML-KEM-768: encapsulation key failed modulus check");
    }
    StoneVal out = stone_bytes_pair_to_hex_str(ct, 1088, ss, 32);
    stone_secure_zero(ss, 32);
    return out;
}

STONE_RT_FN StoneVal stone_crypto_mlkem768_decaps(StoneVal sk_hex_v, StoneVal ct_hex_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *sks = stone_val_to_str(sk_hex_v);
    StoneStr *cts = stone_val_to_str(ct_hex_v);
    uint8_t *sk = NULL; size_t sk_len = 0;
    uint8_t *ct = NULL; size_t ct_len = 0;
    bool ok_sk = stone_hex_decode_raw(sks->data, sks->len, &sk, &sk_len);
    bool ok_ct = stone_hex_decode_raw(cts->data, cts->len, &ct, &ct_len);
    stone_tmp_flush(_tp);
    if (!ok_sk || sk_len != 2400 || !ok_ct || ct_len != 1088) {
        if (sk) { stone_secure_zero(sk, sk_len); free(sk); }
        free(ct);
        stone_fail_typed("CryptoError", "ML-KEM-768: invalid decapsulation key or ciphertext length");
    }
    uint8_t ss[32];
    bool ok = stone_mlkem768_decaps_raw(sk, ct, ss);
    stone_secure_zero(sk, sk_len);
    free(sk);
    free(ct);
    if (!ok) {
        stone_secure_zero(ss, 32);
        stone_fail_typed("CryptoError", "ML-KEM-768: decapsulation key verification failed");
    }
    StoneVal out = stone_bytes_to_hex_str(ss, 32);
    stone_secure_zero(ss, 32);
    return out;
}

STONE_RT_FN StoneVal stone_crypto_pq_sig_keygen(void) {
    uint8_t sk_seed[32], pub_seed[32];
    if (!stone_csprng_fill(sk_seed, 32) || !stone_csprng_fill(pub_seed, 32)) {
        stone_secure_zero(sk_seed, 32);
        stone_secure_zero(pub_seed, 32);
        stone_fail_typed("CryptoError", "WOTS+: OS CSPRNG failed");
    }
    uint8_t pk[64], sk[64];
    stone_wots_keygen_raw(sk_seed, pub_seed, pk, sk);
    stone_secure_zero(sk_seed, 32);
    stone_secure_zero(pub_seed, 32);
    StoneVal out = stone_bytes_pair_to_hex_str(pk, 64, sk, 64);
    stone_secure_zero(sk, sizeof(sk));
    return out;
}

/* SEC-7: Runtime WOTS+ one-time secret key consumption registry (forbids OTS key reuse). */
#define STONE_WOTS_USED_STATIC_CAP 256
static uint8_t stone_wots_used_static[STONE_WOTS_USED_STATIC_CAP][32];
static uint8_t (*stone_wots_used_heap)[32] = NULL;
static size_t stone_wots_used_len = 0;
static size_t stone_wots_used_cap = STONE_WOTS_USED_STATIC_CAP;

STONE_RT_FN void stone_pqc_shutdown(void) {
    if (stone_wots_used_heap) {
        stone_secure_zero(stone_wots_used_heap, stone_wots_used_cap * 32);
        free(stone_wots_used_heap);
        stone_wots_used_heap = NULL;
    }
    stone_secure_zero(stone_wots_used_static, sizeof(stone_wots_used_static));
    stone_wots_used_len = 0;
    stone_wots_used_cap = STONE_WOTS_USED_STATIC_CAP;
}

static bool stone_wots_consume_key(const uint8_t sk[64]) {
    uint8_t kh[32];
    stone_sha3_256_raw(sk, 64, kh);
    uint8_t (*tbl)[32] = stone_wots_used_heap ? stone_wots_used_heap : stone_wots_used_static;
    for (size_t i = 0; i < stone_wots_used_len; i++) {
        if (stone_ct_memeq(tbl[i], kh, 32)) {
            stone_secure_zero(kh, sizeof(kh));
            return false;
        }
    }
    if (stone_wots_used_len >= stone_wots_used_cap) {
        size_t new_cap = stone_wots_used_cap * 2;
        uint8_t (*next)[32] = (uint8_t (*)[32])malloc(new_cap * 32);
        if (!next) {
            stone_secure_zero(kh, sizeof(kh));
            return false;
        }
        memcpy(next, tbl, stone_wots_used_len * 32);
        if (stone_wots_used_heap) {
            stone_secure_zero(stone_wots_used_heap, stone_wots_used_cap * 32);
            free(stone_wots_used_heap);
        }
        stone_wots_used_heap = next;
        stone_wots_used_cap = new_cap;
        tbl = next;
    }
    memcpy(tbl[stone_wots_used_len++], kh, 32);
    stone_secure_zero(kh, sizeof(kh));
    return true;
}

STONE_RT_FN StoneVal stone_crypto_pq_sig_sign(StoneVal sk_hex_v, StoneVal msg_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *sks = stone_val_to_str(sk_hex_v);
    StoneStr *ms = stone_val_to_str(msg_v);
    uint8_t *sk = NULL; size_t sk_len = 0;
    bool ok_sk = stone_hex_decode_raw(sks->data, sks->len, &sk, &sk_len);
    size_t mlen = ms->len;
    uint8_t *mbuf = (uint8_t *)malloc(mlen > 0 ? mlen : 1);
    if (mlen > 0 && mbuf) memcpy(mbuf, ms->data, mlen);
    stone_tmp_flush(_tp);
    if (!ok_sk || sk_len != 64 || !mbuf) {
        if (sk) { stone_secure_zero(sk, sk_len); free(sk); }
        free(mbuf);
        stone_fail_typed("CryptoError", "WOTS+: secret key must be 64 bytes");
    }
    if (!stone_wots_consume_key(sk)) {
        stone_secure_zero(sk, sk_len);
        free(sk);
        free(mbuf);
        stone_fail_typed("CryptoError", "WOTS+: one-time signing key reuse forbidden");
    }
    uint8_t sig[STONE_WOTS_CHAINS * 32];
    stone_wots_sign_raw(sk, mbuf, mlen, sig);
    stone_secure_zero(sk, sk_len);
    free(sk);
    free(mbuf);
    return stone_bytes_to_hex_str(sig, sizeof(sig));
}

STONE_RT_FN bool stone_crypto_pq_sig_verify(StoneVal pk_hex_v, StoneVal msg_v, StoneVal sig_hex_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *pks = stone_val_to_str(pk_hex_v);
    StoneStr *ms = stone_val_to_str(msg_v);
    StoneStr *sigs = stone_val_to_str(sig_hex_v);
    uint8_t *pk = NULL; size_t pk_len = 0;
    uint8_t *sig = NULL; size_t sig_len = 0;
    bool ok_pk = stone_hex_decode_raw(pks->data, pks->len, &pk, &pk_len);
    bool ok_sig = stone_hex_decode_raw(sigs->data, sigs->len, &sig, &sig_len);
    bool valid = false;
    if (ok_pk && pk_len == 64 && ok_sig && sig_len == STONE_WOTS_CHAINS * 32) {
        valid = stone_wots_verify_raw(pk, (const uint8_t *)ms->data, ms->len, sig);
    }
    free(pk);
    free(sig);
    stone_tmp_flush(_tp);
    return valid;
}

STONE_RT_FN StoneVal stone_crypto_aes256_gcm_encrypt(
    StoneVal key_hex_v,
    StoneVal nonce_hex_v,
    StoneVal aad_v,
    StoneVal pt_v
) {
    size_t _tp = stone_tmp_top;
    StoneStr *ks = stone_val_to_str(key_hex_v);
    StoneStr *ns = stone_val_to_str(nonce_hex_v);
    StoneStr *as = stone_val_to_str(aad_v);
    StoneStr *ps = stone_val_to_str(pt_v);

    uint8_t *key = NULL; size_t key_len = 0;
    uint8_t *nonce = NULL; size_t nonce_len = 0;
    bool ok_k = stone_hex_decode_raw(ks->data, ks->len, &key, &key_len);
    bool ok_n = stone_hex_decode_raw(ns->data, ns->len, &nonce, &nonce_len);

    size_t aad_len = as->len;
    uint8_t *aad_buf = (uint8_t *)malloc(aad_len > 0 ? aad_len : 1);
    if (aad_len > 0 && aad_buf) memcpy(aad_buf, as->data, aad_len);

    size_t pt_len = ps->len;
    uint8_t *pt_buf = (uint8_t *)malloc(pt_len > 0 ? pt_len : 1);
    if (pt_len > 0 && pt_buf) memcpy(pt_buf, ps->data, pt_len);

    stone_tmp_flush(_tp);

    if (!ok_k || key_len != 32 || !ok_n || nonce_len == 0 || !aad_buf || !pt_buf) {
        if (key) { stone_secure_zero(key, key_len); free(key); }
        free(nonce);
        free(aad_buf);
        if (pt_buf) { stone_secure_zero(pt_buf, pt_len > 0 ? pt_len : 1); free(pt_buf); }
        stone_fail_typed("CryptoError", "AES-256-GCM requires a 32-byte (64-hex) key and non-empty nonce");
    }

    uint8_t *ct = (uint8_t *)malloc(pt_len > 0 ? pt_len : 1);
    uint8_t tag[16];
    if (!ct) {
        stone_secure_zero(key, key_len); free(key);
        free(nonce); free(aad_buf);
        stone_secure_zero(pt_buf, pt_len > 0 ? pt_len : 1); free(pt_buf);
        stone_fail_typed("CryptoError", "AES-256-GCM: out of memory");
    }

    stone_aes256_gcm_encrypt_raw(key, nonce, nonce_len, aad_buf, aad_len, pt_buf, pt_len, ct, tag);
    stone_secure_zero(key, key_len); free(key);
    free(nonce); free(aad_buf);
    stone_secure_zero(pt_buf, pt_len > 0 ? pt_len : 1); free(pt_buf);

    StoneVal out = stone_bytes_pair_to_hex_str(ct, pt_len, tag, 16);
    free(ct);
    return out;
}

STONE_RT_FN StoneVal stone_crypto_aes256_gcm_decrypt(
    StoneVal key_hex_v,
    StoneVal nonce_hex_v,
    StoneVal aad_v,
    StoneVal sealed_v
) {
    size_t _tp = stone_tmp_top;
    StoneStr *ks = stone_val_to_str(key_hex_v);
    StoneStr *ns = stone_val_to_str(nonce_hex_v);
    StoneStr *as = stone_val_to_str(aad_v);
    StoneStr *ss = stone_val_to_str(sealed_v);

    uint8_t *key = NULL; size_t key_len = 0;
    uint8_t *nonce = NULL; size_t nonce_len = 0;
    uint8_t *ct = NULL; size_t ct_len = 0;
    uint8_t *tag = NULL; size_t tag_len = 0;

    bool ok_k = stone_hex_decode_raw(ks->data, ks->len, &key, &key_len);
    bool ok_n = stone_hex_decode_raw(ns->data, ns->len, &nonce, &nonce_len);

    const char *colon = (const char *)memchr(ss->data, ':', ss->len);
    bool ok_ct = false;
    bool ok_tag = false;
    if (colon) {
        size_t ct_hex_len = (size_t)(colon - ss->data);
        size_t tag_hex_len = ss->len - ct_hex_len - 1;
        ok_ct = stone_hex_decode_raw(ss->data, ct_hex_len, &ct, &ct_len);
        ok_tag = stone_hex_decode_raw(colon + 1, tag_hex_len, &tag, &tag_len);
    }

    size_t aad_len = as->len;
    uint8_t *aad_buf = (uint8_t *)malloc(aad_len > 0 ? aad_len : 1);
    if (aad_len > 0 && aad_buf) memcpy(aad_buf, as->data, aad_len);

    stone_tmp_flush(_tp);

    if (!ok_k || key_len != 32 || !ok_n || nonce_len == 0 || !ok_ct || !ok_tag || tag_len != 16 || !aad_buf) {
        if (key) { stone_secure_zero(key, key_len); free(key); }
        free(nonce); free(ct); free(tag); free(aad_buf);
        stone_fail_typed("CryptoError", "AES-256-GCM invalid key, nonce, or sealed format");
    }

    uint8_t *pt = (uint8_t *)malloc(ct_len > 0 ? ct_len : 1);
    if (!pt) {
        stone_secure_zero(key, key_len); free(key);
        free(nonce); free(ct); free(tag); free(aad_buf);
        stone_fail_typed("CryptoError", "AES-256-GCM: out of memory");
    }

    bool ok = stone_aes256_gcm_decrypt_raw(key, nonce, nonce_len, aad_buf, aad_len, ct, ct_len, tag, pt);
    stone_secure_zero(key, key_len); free(key);
    free(nonce); free(ct); free(tag); free(aad_buf);

    if (!ok) {
        stone_secure_zero(pt, ct_len > 0 ? ct_len : 1);
        free(pt);
        stone_fail_typed("CryptoError", "AES-256-GCM authentication tag verification failed");
    }

    StoneVal out = stone_str((const char *)pt, ct_len);
    stone_secure_zero(pt, ct_len > 0 ? ct_len : 1);
    free(pt);
    return out;
}

STONE_RT_FN StoneVal stone_crypto_random_hex(int64_t num_bytes) {
    if (num_bytes <= 0) return stone_str("", 0);
    size_t n = (size_t)num_bytes;
    uint8_t *buf = (uint8_t *)malloc(n);
    if (!buf) stone_fail_typed("CryptoError", "out of memory in Crypto.random_hex");
    if (!stone_csprng_fill(buf, n)) {
        free(buf);
        stone_fail_typed("CryptoError", "OS CSPRNG failed");
    }
    StoneVal out = stone_bytes_to_hex_str(buf, n);
    stone_secure_zero(buf, n);
    free(buf);
    return out;
}

STONE_RT_FN bool stone_crypto_ct_eq(StoneVal a_v, StoneVal b_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *sa = stone_val_to_str(a_v);
    StoneStr *sb = stone_val_to_str(b_v);
    bool eq = (sa->len == sb->len) && (sa->len == 0 || stone_ct_memeq((const uint8_t *)sa->data, (const uint8_t *)sb->data, sa->len));
    stone_tmp_flush(_tp);
    return eq;
}

/* === Self-Contained Post-Quantum TLS 1.3 (ML-KEM-768 + WOTS+ + AES-256-GCM) === */
STONE_RT_FN StoneVal stone_tls_version(void) {
    return stone_str_cstr("Stone-PQ-TLS 1.3 (ML-KEM-768 + WOTS+-SHAKE256 + AES-256-GCM-SHA3-256)");
}

STONE_RT_FN StoneVal stone_tls_loopback_handshake(StoneVal payload_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *ps = stone_val_to_str(payload_v);
    size_t pl_len = ps->len;
    uint8_t *pl = (uint8_t *)malloc(pl_len > 0 ? pl_len : 1);
    if (pl_len > 0 && pl) memcpy(pl, ps->data, pl_len);
    stone_tmp_flush(_tp);
    if (!pl) stone_fail_typed("TlsError", "PQ-TLS 1.3: out of memory");

    uint8_t entropy[32 * 6];
    if (!stone_csprng_fill(entropy, sizeof(entropy))) {
        free(pl);
        stone_fail_typed("TlsError", "PQ-TLS 1.3: OS CSPRNG failed");
    }

    uint8_t sig_pk[64], sig_sk[64];
    uint8_t ek[1184], dk[2400], ct[1088], ss_server[32], ss_client[32];
    uint8_t sig[STONE_WOTS_CHAINS * 32];
    uint8_t transcript_in[15 + 32 + 1184 + 1088];
    uint8_t transcript[32];
    uint8_t kdf_in[23 + 32 + 32];
    uint8_t key_mat[44];
    const char *err_msg = NULL;
    uint8_t *enc = NULL;
    uint8_t *dec = NULL;

    /* 1. Ephemeral Server WOTS+ identity & Client ML-KEM-768 keypair */
    stone_wots_keygen_raw(entropy, entropy + 32, sig_pk, sig_sk);
    stone_mlkem768_keygen_raw(entropy + 64, entropy + 96, ek, dk);

    /* 2. Server runs ML-KEM-768.Encaps(ek) -> (ct, ss_server) */
    if (!stone_mlkem768_encaps_raw(ek, entropy + 128, ct, ss_server)) {
        err_msg = "PQ-TLS 1.3: ML-KEM-768 encapsulation failed";
        goto cleanup;
    }

    /* 3. Transcript hash = SHA3-256("STONE-PQ-TLS1.3" || client_hello_nonce || ek || ct) */
    memcpy(transcript_in, "STONE-PQ-TLS1.3", 15);
    memcpy(transcript_in + 15, entropy + 160, 32);
    memcpy(transcript_in + 47, ek, 1184);
    memcpy(transcript_in + 1231, ct, 1088);
    stone_sha3_256_raw(transcript_in, sizeof(transcript_in), transcript);

    /* 4. Server signs transcript with WOTS+; Client verifies PQ signature */
    stone_wots_sign_raw(sig_sk, transcript, 32, sig);
    if (!stone_wots_verify_raw(sig_pk, transcript, 32, sig)) {
        err_msg = "PQ-TLS 1.3: WOTS+ server signature verification failed";
        goto cleanup;
    }

    /* 5. Client runs ML-KEM-768.Decaps(dk, ct) -> ss_client and verifies match */
    if (!stone_mlkem768_decaps_raw(dk, ct, ss_client)) {
        err_msg = "PQ-TLS 1.3: ML-KEM-768 decapsulation failed";
        goto cleanup;
    }
    if (!stone_ct_memeq(ss_client, ss_server, 32)) {
        err_msg = "PQ-TLS 1.3: ML-KEM-768 shared secret mismatch";
        goto cleanup;
    }

    /* 6. Traffic key derivation via SHAKE-256(ss || transcript) */
    memcpy(kdf_in, "STONE-PQ-TLS1.3-TRAFFIC", 23);
    memcpy(kdf_in + 23, ss_client, 32);
    memcpy(kdf_in + 55, transcript, 32);
    stone_shake256_raw(kdf_in, sizeof(kdf_in), key_mat, 44);

    /* 7. Client encrypts payload with AES-256-GCM; Server authenticates & decrypts */
    enc = (uint8_t *)malloc(pl_len > 0 ? pl_len : 1);
    dec = (uint8_t *)malloc(pl_len > 0 ? pl_len : 1);
    if (!enc || !dec) {
        err_msg = "PQ-TLS 1.3: out of memory";
        goto cleanup;
    }
    {
        static const char aad[] = "PQ-TLSv1.3|ML-KEM-768+AES-256-GCM-SHA3-256";
        uint8_t tag[16];
        stone_aes256_gcm_encrypt_raw(key_mat, key_mat + 32, 12, (const uint8_t *)aad, sizeof(aad) - 1, pl, pl_len, enc, tag);
        if (!stone_aes256_gcm_decrypt_raw(key_mat, key_mat + 32, 12, (const uint8_t *)aad, sizeof(aad) - 1, enc, pl_len, tag, dec)) {
            err_msg = "PQ-TLS 1.3: AES-256-GCM record authentication failed";
            goto cleanup;
        }
    }

cleanup:
    stone_secure_zero(entropy, sizeof(entropy));
    stone_secure_zero(sig_sk, sizeof(sig_sk));
    stone_secure_zero(dk, sizeof(dk));
    stone_secure_zero(ss_server, sizeof(ss_server));
    stone_secure_zero(ss_client, sizeof(ss_client));
    stone_secure_zero(kdf_in, sizeof(kdf_in));
    stone_secure_zero(key_mat, sizeof(key_mat));
    free(pl);
    free(enc);

    if (err_msg) {
        free(dec);
        stone_fail_typed("TlsError", err_msg);
    }

    static const char prefix[] = "PQ-TLSv1.3|ML-KEM-768+AES-256-GCM-SHA3-256|";
    size_t plen = sizeof(prefix) - 1;
    size_t total = plen + pl_len;
    StoneStr *r = stone_str_alloc(total + 1);
    memcpy(r->data, prefix, plen);
    if (pl_len > 0) memcpy(r->data + plen, dec, pl_len);
    r->len = total;
    r->data[total] = '\0';
    free(dec);
    StoneVal out; out.tag = SV_STR; out.as.ptr = r;
    return out;
}

#endif


/* ========================================================================= */
/*  Stone Native TLS 1.3 (RFC 8446) + Hybrid PQ X25519MLKEM768 (0x11EC)      */
/*  + X.509v3 DER Verification + OS Root CA Trust Store (ZERO OpenSSL!)      */
/* ========================================================================= */

#ifdef _WIN32
#include <wincrypt.h>
#endif

/* --- 1. SHA-384 / SHA-512, HMAC-SHA256/384, RFC 8446 HKDF-Expand-Label --- */

static void stone_tls_sha512_compress(uint64_t h[8], const uint8_t block[128]) {
    static const uint64_t k[80] = {
        0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
        0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
        0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
        0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
        0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
        0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
        0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
        0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
        0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
        0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
        0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
        0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
        0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
        0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
        0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
        0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
        0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
        0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
        0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
        0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
    };
    uint64_t w[80];
    for (int i = 0; i < 16; i++) w[i] = stone_be64(block + i * 8);
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = stone_rotr64(w[i - 15], 1U) ^ stone_rotr64(w[i - 15], 8U) ^ (w[i - 15] >> 7);
        uint64_t s1 = stone_rotr64(w[i - 2], 19U) ^ stone_rotr64(w[i - 2], 61U) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t s1 = stone_rotr64(e, 14U) ^ stone_rotr64(e, 18U) ^ stone_rotr64(e, 41U);
        uint64_t ch = (e & f) ^ ((~e) & g);
        uint64_t t1 = hh + s1 + ch + k[i] + w[i];
        uint64_t s0 = stone_rotr64(a, 28U) ^ stone_rotr64(a, 34U) ^ stone_rotr64(a, 39U);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = s0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    stone_secure_zero(w, sizeof(w));
}

static void stone_tls_sha512_core(uint64_t h[8], const uint8_t *data, size_t len, uint8_t *out, size_t out_words) {
    size_t pos = 0;
    while (pos + 128 <= len) {
        stone_tls_sha512_compress(h, data + pos);
        pos += 128;
    }
    uint8_t tail[256];
    memset(tail, 0, sizeof(tail));
    size_t rem = len - pos;
    if (rem > 0) memcpy(tail, data + pos, rem);
    tail[rem] = 0x80;
    size_t pad_len = (rem < 112) ? 128 : 256;
    stone_put_be64(tail + pad_len - 16, (uint64_t)len >> 61);
    stone_put_be64(tail + pad_len - 8, (uint64_t)len << 3);
    stone_tls_sha512_compress(h, tail);
    if (pad_len == 256) stone_tls_sha512_compress(h, tail + 128);
    for (size_t i = 0; i < out_words; i++) stone_put_be64(out + i * 8, h[i]);
    stone_secure_zero(tail, sizeof(tail));
}

static void stone_sha384_raw(const uint8_t *data, size_t len, uint8_t out[48]) {
    uint64_t h[8] = {
        0xcbbb9d5dc1059ed8ULL, 0x629a292a367cd507ULL, 0x9159015a3070dd17ULL, 0x152fecd8f70e5939ULL,
        0x67332667ffc00b31ULL, 0x8eb44a8768581511ULL, 0xdb0c2e0d64f98fa7ULL, 0x47b5481dbefa4fa4ULL
    };
    stone_tls_sha512_core(h, data, len, out, 6);
    stone_secure_zero(h, sizeof(h));
}

static void stone_tls_sha512_raw(const uint8_t *data, size_t len, uint8_t out[64]) {
    uint64_t h[8] = {
        0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
        0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
    };
    stone_tls_sha512_core(h, data, len, out, 8);
    stone_secure_zero(h, sizeof(h));
}

static void stone_tls_hash(size_t hash_len, const uint8_t *data, size_t len, uint8_t *out) {
    if (hash_len == 32) {
        stone_sha256_raw(data, len, out);
    } else if (hash_len == 48) {
        stone_sha384_raw(data, len, out);
    } else {
        stone_tls_sha512_raw(data, len, out);
    }
}

static bool stone_tls_hmac(
    size_t hash_len,
    const uint8_t *key, size_t key_len,
    const uint8_t *data, size_t data_len,
    uint8_t *out
) {
    size_t blk = (hash_len == 32) ? 64 : 128;
    uint8_t k_block[128];
    memset(k_block, 0, sizeof(k_block));
    if (key_len > blk) {
        stone_tls_hash(hash_len, key, key_len, k_block);
    } else if (key_len > 0) {
        memcpy(k_block, key, key_len);
    }

    uint8_t stack_in[128 + 512];
    uint8_t *inner = stack_in;
    bool heap_in = false;
    if (data_len > 512) {
        inner = (uint8_t *)malloc(blk + data_len);
        if (!inner) {
            stone_secure_zero(k_block, sizeof(k_block));
            return false;
        }
        heap_in = true;
    }
    for (size_t i = 0; i < blk; i++) inner[i] = (uint8_t)(k_block[i] ^ 0x36U);
    if (data_len > 0) memcpy(inner + blk, data, data_len);
    uint8_t inner_hash[64];
    stone_tls_hash(hash_len, inner, blk + data_len, inner_hash);
    stone_secure_zero(inner, blk + data_len);
    if (heap_in) free(inner);

    uint8_t outer[128 + 64];
    for (size_t i = 0; i < blk; i++) outer[i] = (uint8_t)(k_block[i] ^ 0x5cU);
    memcpy(outer + blk, inner_hash, hash_len);
    stone_tls_hash(hash_len, outer, blk + hash_len, out);
    stone_secure_zero(k_block, sizeof(k_block));
    stone_secure_zero(inner_hash, sizeof(inner_hash));
    stone_secure_zero(outer, sizeof(outer));
    return true;
}

static bool stone_tls_hkdf_extract(
    size_t hash_len,
    const uint8_t *salt, size_t salt_len,
    const uint8_t *ikm, size_t ikm_len,
    uint8_t *prk
) {
    uint8_t zero_salt[64];
    memset(zero_salt, 0, sizeof(zero_salt));
    if (!salt || salt_len == 0) {
        salt = zero_salt;
        salt_len = hash_len;
    }
    return stone_tls_hmac(hash_len, salt, salt_len, ikm, ikm_len, prk);
}

static bool stone_tls_hkdf_expand_label(
    size_t hash_len,
    const uint8_t *secret,
    const char *label,
    const uint8_t *context, size_t context_len,
    uint8_t *out, size_t out_len
) {
    size_t lbl_len = strlen(label);
    size_t full_lbl_len = 6 + lbl_len;
    if (full_lbl_len > 255 || context_len > 255 || out_len > 255 * hash_len) return false;

    uint8_t info[2 + 1 + 255 + 1 + 255];
    size_t info_len = 0;
    info[info_len++] = (uint8_t)((out_len >> 8) & 0xffU);
    info[info_len++] = (uint8_t)(out_len & 0xffU);
    info[info_len++] = (uint8_t)full_lbl_len;
    memcpy(info + info_len, "tls13 ", 6);
    info_len += 6;
    if (lbl_len > 0) {
        memcpy(info + info_len, label, lbl_len);
        info_len += lbl_len;
    }
    info[info_len++] = (uint8_t)context_len;
    if (context_len > 0) {
        memcpy(info + info_len, context, context_len);
        info_len += context_len;
    }

    uint8_t prev[64];
    uint8_t buf[64 + sizeof(info) + 1];
    size_t pos = 0;
    uint8_t ctr = 1;
    while (pos < out_len) {
        size_t blen = 0;
        if (ctr > 1) {
            memcpy(buf, prev, hash_len);
            blen = hash_len;
        }
        memcpy(buf + blen, info, info_len);
        blen += info_len;
        buf[blen++] = ctr;
        if (!stone_tls_hmac(hash_len, secret, hash_len, buf, blen, prev)) {
            stone_secure_zero(prev, sizeof(prev));
            stone_secure_zero(buf, sizeof(buf));
            return false;
        }
        size_t take = out_len - pos;
        if (take > hash_len) take = hash_len;
        memcpy(out + pos, prev, take);
        pos += take;
        ctr++;
    }
    stone_secure_zero(prev, sizeof(prev));
    stone_secure_zero(buf, sizeof(buf));
    return true;
}

static bool stone_tls_derive_secret(
    size_t hash_len,
    const uint8_t *secret,
    const char *label,
    const uint8_t *transcript_hash,
    uint8_t *out
) {
    return stone_tls_hkdf_expand_label(hash_len, secret, label, transcript_hash, hash_len, out, hash_len);
}

/* --- 2. Constant-Time RFC 7748 X25519 (GF(2^255 - 19), 16x16-bit limbs) --- */

typedef int64_t stone_gf[16];

static inline int64_t stone_gf_asr16(int64_t x) {
    uint64_t u = (uint64_t)x;
    uint64_t mask = 0ULL - (u >> 63);
    return (int64_t)((u >> 16) | (mask << 48));
}

static void stone_gf_car(stone_gf o) {
    for (int i = 0; i < 16; i++) {
        o[i] += 65536LL;
        int64_t c = stone_gf_asr16(o[i]);
        o[(i + 1) * (i < 15)] += c - 1LL + 37LL * (c - 1LL) * (i == 15);
        o[i] -= c * 65536LL;
    }
}

static void stone_gf_sel(stone_gf p, stone_gf q, int b) {
    uint64_t c = 0ULL - (uint64_t)(b & 1);
    for (int i = 0; i < 16; i++) {
        uint64_t t = c & ((uint64_t)p[i] ^ (uint64_t)q[i]);
        p[i] = (int64_t)((uint64_t)p[i] ^ t);
        q[i] = (int64_t)((uint64_t)q[i] ^ t);
    }
}

static void stone_gf_pack(uint8_t o[32], const stone_gf n) {
    stone_gf m, t;
    for (int i = 0; i < 16; i++) t[i] = n[i];
    stone_gf_car(t);
    stone_gf_car(t);
    stone_gf_car(t);
    for (int j = 0; j < 2; j++) {
        m[0] = t[0] - 0xffedLL;
        for (int i = 1; i < 15; i++) {
            m[i] = t[i] - 0xffffLL - (int64_t)((((uint64_t)m[i - 1]) >> 16) & 1ULL);
            m[i - 1] = (int64_t)(((uint64_t)m[i - 1]) & 0xffffULL);
        }
        m[15] = t[15] - 0x7fffLL - (int64_t)((((uint64_t)m[14]) >> 16) & 1ULL);
        int b = (int)((((uint64_t)m[15]) >> 16) & 1ULL);
        m[14] = (int64_t)(((uint64_t)m[14]) & 0xffffULL);
        stone_gf_sel(t, m, 1 - b);
    }
    for (int i = 0; i < 16; i++) {
        o[2 * i]     = (uint8_t)((uint64_t)t[i] & 0xffULL);
        o[2 * i + 1] = (uint8_t)(((uint64_t)t[i] >> 8) & 0xffULL);
    }
}

static void stone_gf_unpack(stone_gf o, const uint8_t n[32]) {
    for (int i = 0; i < 16; i++) {
        o[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] * 256LL);
    }
    o[15] &= 0x7fffLL;
}

static void stone_gf_add(stone_gf o, const stone_gf a, const stone_gf b) {
    for (int i = 0; i < 16; i++) o[i] = a[i] + b[i];
}

static void stone_gf_sub(stone_gf o, const stone_gf a, const stone_gf b) {
    for (int i = 0; i < 16; i++) o[i] = a[i] - b[i];
}

static void stone_gf_mul(stone_gf o, const stone_gf a, const stone_gf b) {
    int64_t t[31];
    for (int i = 0; i < 31; i++) t[i] = 0;
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 16; j++) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (int i = 0; i < 15; i++) t[i] += 38LL * t[i + 16];
    for (int i = 0; i < 16; i++) o[i] = t[i];
    stone_gf_car(o);
    stone_gf_car(o);
}

static void stone_gf_sqr(stone_gf o, const stone_gf a) {
    stone_gf_mul(o, a, a);
}

static void stone_gf_inv(stone_gf o, const stone_gf i_in) {
    stone_gf c;
    for (int a = 0; a < 16; a++) c[a] = i_in[a];
    for (int a = 253; a >= 0; a--) {
        stone_gf_sqr(c, c);
        if (a != 2 && a != 4) stone_gf_mul(c, c, i_in);
    }
    for (int a = 0; a < 16; a++) o[a] = c[a];
}

static void stone_x25519(uint8_t out[32], const uint8_t scalar[32], const uint8_t point[32]) {
    static const stone_gf gf_121665 = { 0xdb41, 1, 0,0,0,0,0,0, 0,0,0,0,0,0,0,0 };
    uint8_t z[32];
    memcpy(z, scalar, 32);
    z[0] &= 248U;
    z[31] &= 127U;
    z[31] |= 64U;

    stone_gf x, a, b, c, d, e, f;
    stone_gf_unpack(x, point);
    memset(a, 0, sizeof(a));
    memset(b, 0, sizeof(b));
    memset(c, 0, sizeof(c));
    memset(d, 0, sizeof(d));
    a[0] = 1;
    d[0] = 1;
    for (int i = 0; i < 16; i++) b[i] = x[i];

    for (int i = 254; i >= 0; i--) {
        int r = (int)((z[i >> 3] >> (i & 7)) & 1U);
        stone_gf_sel(a, b, r);
        stone_gf_sel(c, d, r);
        stone_gf_add(e, a, c);
        stone_gf_sub(a, a, c);
        stone_gf_add(c, b, d);
        stone_gf_sub(b, b, d);
        stone_gf_sqr(d, e);
        stone_gf_sqr(f, a);
        stone_gf_mul(a, c, a);
        stone_gf_mul(c, b, e);
        stone_gf_add(e, a, c);
        stone_gf_sub(a, a, c);
        stone_gf_sqr(b, a);
        stone_gf_sub(c, d, f);
        stone_gf_mul(a, c, gf_121665);
        stone_gf_add(a, a, d);
        stone_gf_mul(c, c, a);
        stone_gf_mul(a, d, f);
        stone_gf_mul(d, b, x);
        stone_gf_sqr(b, e);
        stone_gf_sel(a, b, r);
        stone_gf_sel(c, d, r);
    }
    stone_gf_inv(c, c);
    stone_gf_mul(a, a, c);
    stone_gf_pack(out, a);
    stone_secure_zero(z, sizeof(z));
}

static void stone_x25519_public_key(uint8_t pk[32], const uint8_t sk[32]) {
    static const uint8_t basepoint[32] = { 9 };
    stone_x25519(pk, sk, basepoint);
}

static bool stone_bytes_all_zero(const uint8_t *p, size_t n) {
    uint8_t acc = 0;
    for (size_t i = 0; i < n; i++) acc |= p[i];
    return acc == 0;
}

/* --- 3. Big-Integer Montgomery Modular Arithmetic (up to 4096-bit) --- */

#define STONE_BI_MAX_LIMBS 130

static int stone_bi_cmp(const uint32_t *a, const uint32_t *b, size_t k) {
    for (size_t i = k; i > 0; i--) {
        if (a[i - 1] < b[i - 1]) return -1;
        if (a[i - 1] > b[i - 1]) return 1;
    }
    return 0;
}

static bool stone_bi_is_zero(const uint32_t *a, size_t k) {
    uint32_t acc = 0;
    for (size_t i = 0; i < k; i++) acc |= a[i];
    return acc == 0;
}

static uint32_t stone_bi_add(uint32_t *out, const uint32_t *a, const uint32_t *b, size_t k) {
    uint64_t carry = 0;
    for (size_t i = 0; i < k; i++) {
        uint64_t s = (uint64_t)a[i] + (uint64_t)b[i] + carry;
        out[i] = (uint32_t)s;
        carry = s >> 32;
    }
    return (uint32_t)carry;
}

static uint32_t stone_bi_sub(uint32_t *out, const uint32_t *a, const uint32_t *b, size_t k) {
    uint64_t borrow = 0;
    for (size_t i = 0; i < k; i++) {
        uint64_t diff = (uint64_t)a[i] - (uint64_t)b[i] - borrow;
        out[i] = (uint32_t)diff;
        borrow = (diff >> 63) & 1ULL;
    }
    return (uint32_t)borrow;
}

static void stone_bi_from_be(uint32_t *out, size_t k, const uint8_t *be, size_t be_len) {
    memset(out, 0, k * sizeof(uint32_t));
    for (size_t i = 0; i < be_len; i++) {
        size_t pos = be_len - 1 - i;
        size_t limb = i / 4;
        unsigned int shift = (unsigned int)((i % 4) * 8);
        if (limb < k) {
            out[limb] |= ((uint32_t)be[pos]) << shift;
        }
    }
}

static void stone_bi_to_be(const uint32_t *a, size_t k, uint8_t *be, size_t be_len) {
    memset(be, 0, be_len);
    for (size_t i = 0; i < be_len; i++) {
        size_t limb = i / 4;
        unsigned int shift = (unsigned int)((i % 4) * 8);
        uint8_t v = (limb < k) ? (uint8_t)((a[limb] >> shift) & 0xffU) : 0;
        be[be_len - 1 - i] = v;
    }
}

static size_t stone_bi_bit_len(const uint32_t *a, size_t k) {
    for (size_t i = k; i > 0; i--) {
        uint32_t w = a[i - 1];
        if (w != 0) {
            size_t bits = (i - 1) * 32;
            while (w != 0) { bits++; w >>= 1; }
            return bits;
        }
    }
    return 0;
}

static uint32_t stone_mont_n0_prime(uint32_t n0) {
    uint32_t inv = 1U;
    for (int i = 0; i < 5; i++) inv *= (2U - n0 * inv);
    return 0U - inv;
}

/* Compute R^2 mod n where R = 2^(32*k), n is k limbs with n[k-1] != 0 and n odd */
static void stone_mont_r2(uint32_t *r2, const uint32_t *n, size_t k) {
    memset(r2, 0, k * sizeof(uint32_t));
    r2[0] = 1U;
    size_t steps = 2 * 32 * k;
    for (size_t s = 0; s < steps; s++) {
        uint32_t carry = stone_bi_add(r2, r2, r2, k);
        if (carry || stone_bi_cmp(r2, n, k) >= 0) {
            stone_bi_sub(r2, r2, n, k);
        }
    }
}

/* CIOS Montgomery multiplication: out = a * b * R^-1 mod n */
static void stone_mont_mul(
    uint32_t *out,
    const uint32_t *a,
    const uint32_t *b,
    const uint32_t *n,
    uint32_t n0_prime,
    size_t k
) {
    uint32_t t[STONE_BI_MAX_LIMBS + 2];
    memset(t, 0, (k + 2) * sizeof(uint32_t));
    for (size_t i = 0; i < k; i++) {
        uint64_t carry = 0;
        uint64_t ai = (uint64_t)a[i];
        for (size_t j = 0; j < k; j++) {
            uint64_t sum = (uint64_t)t[j] + ai * (uint64_t)b[j] + carry;
            t[j] = (uint32_t)sum;
            carry = sum >> 32;
        }
        uint64_t sk = (uint64_t)t[k] + carry;
        t[k] = (uint32_t)sk;
        t[k + 1] = (uint32_t)(sk >> 32);

        uint32_t m = t[0] * n0_prime;
        uint64_t sum0 = (uint64_t)t[0] + (uint64_t)m * (uint64_t)n[0];
        carry = sum0 >> 32;
        for (size_t j = 1; j < k; j++) {
            uint64_t sum = (uint64_t)t[j] + (uint64_t)m * (uint64_t)n[j] + carry;
            t[j - 1] = (uint32_t)sum;
            carry = sum >> 32;
        }
        uint64_t sumk = (uint64_t)t[k] + carry;
        t[k - 1] = (uint32_t)sumk;
        t[k] = t[k + 1] + (uint32_t)(sumk >> 32);
        t[k + 1] = 0;
    }
    if (t[k] != 0 || stone_bi_cmp(t, n, k) >= 0) {
        stone_bi_sub(t, t, n, k);
    }
    memcpy(out, t, k * sizeof(uint32_t));
}

static bool stone_bi_modexp(
    uint32_t *out,
    const uint32_t *base,
    const uint32_t *exp, size_t exp_k,
    const uint32_t *mod, size_t k
) {
    if (k == 0 || k > STONE_BI_MAX_LIMBS || (mod[0] & 1U) == 0U) return false;
    uint32_t n0p = stone_mont_n0_prime(mod[0]);
    uint32_t r2[STONE_BI_MAX_LIMBS];
    uint32_t one[STONE_BI_MAX_LIMBS];
    uint32_t acc[STONE_BI_MAX_LIMBS];
    uint32_t b_m[STONE_BI_MAX_LIMBS];
    memset(one, 0, k * sizeof(uint32_t));
    one[0] = 1U;
    stone_mont_r2(r2, mod, k);
    stone_mont_mul(acc, one, r2, mod, n0p, k);
    stone_mont_mul(b_m, base, r2, mod, n0p, k);

    size_t ebits = stone_bi_bit_len(exp, exp_k);
    for (size_t bit = ebits; bit > 0; bit--) {
        stone_mont_mul(acc, acc, acc, mod, n0p, k);
        size_t idx = bit - 1;
        if ((exp[idx / 32] >> (idx % 32)) & 1U) {
            stone_mont_mul(acc, acc, b_m, mod, n0p, k);
        }
    }
    stone_mont_mul(out, acc, one, mod, n0p, k);
    return true;
}

/* --- 4. RSA-PKCS1-v1.5 and RSA-PSS Verification (up to 4096-bit) --- */

static bool stone_rsa_pub_raw(
    const uint8_t *n_be, size_t n_len,
    const uint8_t *e_be, size_t e_len,
    const uint8_t *sig, size_t sig_len,
    uint8_t *em_out, size_t *mod_bits_out
) {
    while (n_len > 0 && n_be[0] == 0) { n_be++; n_len--; }
    while (e_len > 0 && e_be[0] == 0) { e_be++; e_len--; }
    if (n_len < 128 || n_len > 512 || e_len == 0 || e_len > 512) return false;
    if ((n_be[n_len - 1] & 1U) == 0U) return false;
    if ((e_be[e_len - 1] & 1U) == 0U) return false;
    if (e_len == 1 && e_be[0] < 3U) return false;
    if (sig_len != n_len) return false;

    size_t k = (n_len + 3) / 4;
    size_t ek = (e_len + 3) / 4;
    uint32_t mod[STONE_BI_MAX_LIMBS], exp_w[STONE_BI_MAX_LIMBS];
    uint32_t sig_w[STONE_BI_MAX_LIMBS], res_w[STONE_BI_MAX_LIMBS];
    stone_bi_from_be(mod, k, n_be, n_len);
    stone_bi_from_be(exp_w, ek, e_be, e_len);
    stone_bi_from_be(sig_w, k, sig, sig_len);

    if (stone_bi_cmp(sig_w, mod, k) >= 0) return false;
    if (!stone_bi_modexp(res_w, sig_w, exp_w, ek, mod, k)) return false;

    stone_bi_to_be(res_w, k, em_out, n_len);
    if (mod_bits_out) *mod_bits_out = stone_bi_bit_len(mod, k);
    return true;
}

static bool stone_rsa_verify_pkcs1(
    const uint8_t *n_be, size_t n_len,
    const uint8_t *e_be, size_t e_len,
    size_t hash_len,
    const uint8_t *msg_hash,
    const uint8_t *sig, size_t sig_len
) {
    static const uint8_t prefix_sha256[19] = {
        0x30,0x31,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01,0x05,0x00,0x04,0x20
    };
    static const uint8_t prefix_sha384[19] = {
        0x30,0x41,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02,0x05,0x00,0x04,0x30
    };
    static const uint8_t prefix_sha512[19] = {
        0x30,0x51,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03,0x05,0x00,0x04,0x40
    };
    const uint8_t *prefix = NULL;
    if (hash_len == 32) prefix = prefix_sha256;
    else if (hash_len == 48) prefix = prefix_sha384;
    else if (hash_len == 64) prefix = prefix_sha512;
    else return false;

    while (n_len > 0 && n_be[0] == 0) { n_be++; n_len--; }
    uint8_t em[512];
    if (!stone_rsa_pub_raw(n_be, n_len, e_be, e_len, sig, sig_len, em, NULL)) return false;

    size_t t_len = 19 + hash_len;
    if (n_len < t_len + 11) return false;
    if (em[0] != 0x00 || em[1] != 0x01) return false;
    size_t ps_len = n_len - 3 - t_len;
    for (size_t i = 0; i < ps_len; i++) {
        if (em[2 + i] != 0xff) return false;
    }
    if (em[2 + ps_len] != 0x00) return false;
    if (!stone_ct_memeq(em + 3 + ps_len, prefix, 19)) return false;
    return stone_ct_memeq(em + 3 + ps_len + 19, msg_hash, hash_len);
}

static void stone_mgf1(size_t hash_len, const uint8_t *seed, size_t seed_len, uint8_t *out, size_t out_len) {
    uint8_t inp[64 + 4];
    uint8_t digest[64];
    memcpy(inp, seed, seed_len);
    size_t pos = 0;
    uint32_t ctr = 0;
    while (pos < out_len) {
        stone_put_be32(inp + seed_len, ctr++);
        stone_tls_hash(hash_len, inp, seed_len + 4, digest);
        size_t take = out_len - pos;
        if (take > hash_len) take = hash_len;
        memcpy(out + pos, digest, take);
        pos += take;
    }
}

static bool stone_rsa_verify_pss(
    const uint8_t *n_be, size_t n_len,
    const uint8_t *e_be, size_t e_len,
    size_t hash_len,
    size_t salt_len,
    const uint8_t *msg_hash,
    const uint8_t *sig, size_t sig_len
) {
    if (hash_len != 32 && hash_len != 48 && hash_len != 64) return false;
    while (n_len > 0 && n_be[0] == 0) { n_be++; n_len--; }
    uint8_t raw_em[512];
    size_t mod_bits = 0;
    if (!stone_rsa_pub_raw(n_be, n_len, e_be, e_len, sig, sig_len, raw_em, &mod_bits)) return false;
    if (mod_bits < 1024) return false;

    size_t em_bits = mod_bits - 1;
    size_t em_len = (em_bits + 7) / 8;
    const uint8_t *em = raw_em;
    if (em_len < n_len) {
        if (raw_em[0] != 0x00) return false;
        em = raw_em + (n_len - em_len);
    }
    if (em_len < hash_len + salt_len + 2) return false;
    if (em[em_len - 1] != 0xbc) return false;

    size_t db_len = em_len - hash_len - 1;
    const uint8_t *masked_db = em;
    const uint8_t *h_sig = em + db_len;

    unsigned int unused_bits = (unsigned int)(8 * em_len - em_bits);
    uint8_t top_mask = (unused_bits == 0) ? 0x00U : (uint8_t)(0xffU << (8U - unused_bits));
    if ((masked_db[0] & top_mask) != 0) return false;

    uint8_t db_mask[512];
    uint8_t db[512];
    stone_mgf1(hash_len, h_sig, hash_len, db_mask, db_len);
    for (size_t i = 0; i < db_len; i++) db[i] = (uint8_t)(masked_db[i] ^ db_mask[i]);
    db[0] &= (uint8_t)(~top_mask);

    size_t zero_end = db_len - salt_len - 1;
    for (size_t i = 0; i < zero_end; i++) {
        if (db[i] != 0x00) return false;
    }
    if (db[zero_end] != 0x01) return false;

    uint8_t m_prime[8 + 64 + 512];
    if (salt_len > 512) return false;
    memset(m_prime, 0, 8);
    memcpy(m_prime + 8, msg_hash, hash_len);
    if (salt_len > 0) memcpy(m_prime + 8 + hash_len, db + zero_end + 1, salt_len);

    uint8_t h_calc[64];
    stone_tls_hash(hash_len, m_prime, 8 + hash_len + salt_len, h_calc);
    return stone_ct_memeq(h_calc, h_sig, hash_len);
}

/* --- 5. ECDSA P-256 (secp256r1) & P-384 (secp384r1) Verification --- */

typedef struct StoneEcCurve {
    size_t k;              /* 8 for P-256, 12 for P-384 */
    size_t coord_bytes;    /* 32 for P-256, 48 for P-384 */
    uint32_t p[12];
    uint32_t b[12];
    uint32_t gx[12];
    uint32_t gy[12];
    uint32_t n[12];
    uint32_t p_n0p;
    uint32_t p_r2[12];
    uint32_t p_one_m[12];
    uint32_t p_m2[12];     /* p - 2 */
    uint32_t n_n0p;
    uint32_t n_r2[12];
    uint32_t n_m2[12];     /* n - 2 */
} StoneEcCurve;

typedef struct StoneEcPoint {
    uint32_t x[12];
    uint32_t y[12];
    uint32_t z[12];
    bool inf;
} StoneEcPoint;

/* Precomputed immutable Montgomery curve constants (100% thread-safe, zero runtime init). */
static const StoneEcCurve STONE_EC_CURVE_P256 = {
    8, 32,
    { 0xffffffffU, 0xffffffffU, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000001U, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0x27d2604bU, 0x3bce3c3eU, 0xcc53b0f6U, 0x651d06b0U, 0x769886bcU, 0xb3ebbd55U, 0xaa3a93e7U, 0x5ac635d8U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0xd898c296U, 0xf4a13945U, 0x2deb33a0U, 0x77037d81U, 0x63a440f2U, 0xf8bce6e5U, 0xe12c4247U, 0x6b17d1f2U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0x37bf51f5U, 0xcbb64068U, 0x6b315eceU, 0x2bce3357U, 0x7c0f9e16U, 0x8ee7eb4aU, 0xfe1a7f9bU, 0x4fe342e2U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0xfc632551U, 0xf3b9cac2U, 0xa7179e84U, 0xbce6faadU, 0xffffffffU, 0xffffffffU, 0x00000000U, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    0x00000001U,
    { 0x00000003U, 0x00000000U, 0xffffffffU, 0xfffffffbU, 0xfffffffeU, 0xffffffffU, 0xfffffffdU, 0x00000004U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0x00000001U, 0x00000000U, 0x00000000U, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xfffffffeU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0xfffffffdU, 0xffffffffU, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000001U, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    0xee00bc4fU,
    { 0xbe79eea2U, 0x83244c95U, 0x49bd6fa6U, 0x4699799cU, 0x2b6bec59U, 0x2845b239U, 0xf3d95620U, 0x66e12d94U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0xfc63254fU, 0xf3b9cac2U, 0xa7179e84U, 0xbce6faadU, 0xffffffffU, 0xffffffffU, 0x00000000U, 0xffffffffU, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U }
};

static const StoneEcCurve STONE_EC_CURVE_P384 = {
    12, 48,
    { 0xffffffffU, 0x00000000U, 0x00000000U, 0xffffffffU, 0xfffffffeU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU },
    { 0xd3ec2aefU, 0x2a85c8edU, 0x8a2ed19dU, 0xc656398dU, 0x5013875aU, 0x0314088fU, 0xfe814112U, 0x181d9c6eU, 0xe3f82d19U, 0x988e056bU, 0xe23ee7e4U, 0xb3312fa7U },
    { 0x72760ab7U, 0x3a545e38U, 0xbf55296cU, 0x5502f25dU, 0x82542a38U, 0x59f741e0U, 0x8ba79b98U, 0x6e1d3b62U, 0xf320ad74U, 0x8eb1c71eU, 0xbe8b0537U, 0xaa87ca22U },
    { 0x90ea0e5fU, 0x7a431d7cU, 0x1d7e819dU, 0x0a60b1ceU, 0xb5f0b8c0U, 0xe9da3113U, 0x289a147cU, 0xf8f41dbdU, 0x9292dc29U, 0x5d9e98bfU, 0x96262c6fU, 0x3617de4aU },
    { 0xccc52973U, 0xecec196aU, 0x48b0a77aU, 0x581a0db2U, 0xf4372ddfU, 0xc7634d81U, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU },
    0x00000001U,
    { 0x00000001U, 0xfffffffeU, 0x00000000U, 0x00000002U, 0x00000000U, 0xfffffffeU, 0x00000000U, 0x00000002U, 0x00000001U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0x00000001U, 0xffffffffU, 0xffffffffU, 0x00000000U, 0x00000001U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U, 0x00000000U },
    { 0xfffffffdU, 0x00000000U, 0x00000000U, 0xffffffffU, 0xfffffffeU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU },
    0xe88fdc45U,
    { 0x19b409a9U, 0x2d319b24U, 0xdf1aa419U, 0xff3d81e5U, 0xfcb82947U, 0xbc3e483aU, 0x4aab1cc5U, 0xd40d4917U, 0x28266895U, 0x3fb05b7aU, 0x2b39bf21U, 0x0c84ee01U },
    { 0xccc52971U, 0xecec196aU, 0x48b0a77aU, 0x581a0db2U, 0xf4372ddfU, 0xc7634d81U, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU, 0xffffffffU }
};

static void stone_fp_add(const StoneEcCurve *c, uint32_t *out, const uint32_t *a, const uint32_t *b) {
    uint32_t carry = stone_bi_add(out, a, b, c->k);
    if (carry || stone_bi_cmp(out, c->p, c->k) >= 0) stone_bi_sub(out, out, c->p, c->k);
}

static void stone_fp_sub(const StoneEcCurve *c, uint32_t *out, const uint32_t *a, const uint32_t *b) {
    uint32_t borrow = stone_bi_sub(out, a, b, c->k);
    if (borrow) stone_bi_add(out, out, c->p, c->k);
}

static void stone_fp_mul(const StoneEcCurve *c, uint32_t *out, const uint32_t *a, const uint32_t *b) {
    stone_mont_mul(out, a, b, c->p, c->p_n0p, c->k);
}

static void stone_fp_sqr(const StoneEcCurve *c, uint32_t *out, const uint32_t *a) {
    stone_mont_mul(out, a, a, c->p, c->p_n0p, c->k);
}

static void stone_fp_dbl(const StoneEcCurve *c, uint32_t *out, const uint32_t *a) {
    stone_fp_add(c, out, a, a);
}

static void stone_ec_double(const StoneEcCurve *c, StoneEcPoint *out, const StoneEcPoint *P) {
    if (P->inf || stone_bi_is_zero(P->y, c->k)) {
        out->inf = true;
        return;
    }
    uint32_t delta[12] = {0}, gamma[12] = {0}, beta[12] = {0}, t1[12] = {0}, t2[12] = {0}, alpha[12] = {0}, x3[12] = {0}, y3[12] = {0}, z3[12] = {0};
    stone_fp_sqr(c, delta, P->z);
    stone_fp_sqr(c, gamma, P->y);
    stone_fp_mul(c, beta, P->x, gamma);
    stone_fp_sub(c, t1, P->x, delta);
    stone_fp_add(c, t2, P->x, delta);
    stone_fp_mul(c, alpha, t1, t2);
    stone_fp_dbl(c, t1, alpha);
    stone_fp_add(c, alpha, t1, alpha); /* alpha = 3*(X-delta)*(X+delta) */

    stone_fp_sqr(c, x3, alpha);
    stone_fp_dbl(c, t1, beta);         /* 2*beta */
    stone_fp_dbl(c, t1, t1);           /* 4*beta */
    stone_fp_dbl(c, t2, t1);           /* 8*beta */
    stone_fp_sub(c, x3, x3, t2);       /* X3 = alpha^2 - 8*beta */

    stone_fp_add(c, z3, P->y, P->z);
    stone_fp_sqr(c, z3, z3);
    stone_fp_sub(c, z3, z3, gamma);
    stone_fp_sub(c, z3, z3, delta);    /* Z3 = 2*Y*Z */

    stone_fp_sub(c, t1, t1, x3);       /* 4*beta - X3 */
    stone_fp_mul(c, y3, alpha, t1);
    stone_fp_sqr(c, t2, gamma);        /* gamma^2 */
    stone_fp_dbl(c, t2, t2);
    stone_fp_dbl(c, t2, t2);
    stone_fp_dbl(c, t2, t2);           /* 8*gamma^2 */
    stone_fp_sub(c, y3, y3, t2);       /* Y3 = alpha*(4*beta - X3) - 8*gamma^2 */

    memcpy(out->x, x3, c->k * sizeof(uint32_t));
    memcpy(out->y, y3, c->k * sizeof(uint32_t));
    memcpy(out->z, z3, c->k * sizeof(uint32_t));
    out->inf = false;
}

static void stone_ec_add(const StoneEcCurve *c, StoneEcPoint *out, const StoneEcPoint *P, const StoneEcPoint *Q) {
    if (P->inf) { *out = *Q; return; }
    if (Q->inf) { *out = *P; return; }
    uint32_t z1z1[12] = {0}, z2z2[12] = {0}, u1[12] = {0}, u2[12] = {0}, s1[12] = {0}, s2[12] = {0}, h[12] = {0}, i_v[12] = {0}, j_v[12] = {0}, r_v[12] = {0}, v_v[12] = {0};
    uint32_t t1[12] = {0}, t2[12] = {0}, x3[12] = {0}, y3[12] = {0}, z3[12] = {0};
    stone_fp_sqr(c, z1z1, P->z);
    stone_fp_sqr(c, z2z2, Q->z);
    stone_fp_mul(c, u1, P->x, z2z2);
    stone_fp_mul(c, u2, Q->x, z1z1);
    stone_fp_mul(c, t1, Q->z, z2z2);
    stone_fp_mul(c, s1, P->y, t1);
    stone_fp_mul(c, t2, P->z, z1z1);
    stone_fp_mul(c, s2, Q->y, t2);

    if (stone_bi_cmp(u1, u2, c->k) == 0) {
        if (stone_bi_cmp(s1, s2, c->k) == 0) {
            stone_ec_double(c, out, P);
        } else {
            out->inf = true;
        }
        return;
    }
    stone_fp_sub(c, h, u2, u1);
    stone_fp_dbl(c, t1, h);
    stone_fp_sqr(c, i_v, t1);          /* I = (2*H)^2 */
    stone_fp_mul(c, j_v, h, i_v);      /* J = H*I */
    stone_fp_sub(c, t1, s2, s1);
    stone_fp_dbl(c, r_v, t1);          /* r = 2*(S2 - S1) */
    stone_fp_mul(c, v_v, u1, i_v);     /* V = U1*I */

    stone_fp_sqr(c, x3, r_v);
    stone_fp_sub(c, x3, x3, j_v);
    stone_fp_dbl(c, t1, v_v);
    stone_fp_sub(c, x3, x3, t1);       /* X3 = r^2 - J - 2*V */

    stone_fp_sub(c, t1, v_v, x3);
    stone_fp_mul(c, y3, r_v, t1);
    stone_fp_mul(c, t2, s1, j_v);
    stone_fp_dbl(c, t2, t2);
    stone_fp_sub(c, y3, y3, t2);       /* Y3 = r*(V - X3) - 2*S1*J */

    stone_fp_add(c, z3, P->z, Q->z);
    stone_fp_sqr(c, z3, z3);
    stone_fp_sub(c, z3, z3, z1z1);
    stone_fp_sub(c, z3, z3, z2z2);
    stone_fp_mul(c, z3, z3, h);        /* Z3 = 2*Z1*Z2*H */

    memcpy(out->x, x3, c->k * sizeof(uint32_t));
    memcpy(out->y, y3, c->k * sizeof(uint32_t));
    memcpy(out->z, z3, c->k * sizeof(uint32_t));
    out->inf = false;
}

static bool stone_ec_on_curve(const StoneEcCurve *c, const uint32_t *qx_m, const uint32_t *qy_m) {
    uint32_t lhs[12] = {0}, rhs[12] = {0}, x2[12] = {0}, x3[12] = {0}, three_x[12] = {0}, b_m[12] = {0};
    stone_fp_sqr(c, lhs, qy_m);
    stone_fp_sqr(c, x2, qx_m);
    stone_fp_mul(c, x3, x2, qx_m);
    stone_fp_dbl(c, three_x, qx_m);
    stone_fp_add(c, three_x, three_x, qx_m);
    stone_fp_sub(c, rhs, x3, three_x);
    stone_fp_mul(c, b_m, c->b, c->p_r2);
    stone_fp_add(c, rhs, rhs, b_m);
    return stone_bi_cmp(lhs, rhs, c->k) == 0;
}

static bool stone_ecdsa_verify_rs(
    bool is_p384,
    const uint8_t *pub_uncompressed, size_t pub_len,
    const uint8_t *msg_hash, size_t hash_len,
    const uint8_t *r_be, size_t r_len,
    const uint8_t *s_be, size_t s_len
) {
    const StoneEcCurve *c = is_p384 ? &STONE_EC_CURVE_P384 : &STONE_EC_CURVE_P256;

    if (pub_len != 1 + 2 * c->coord_bytes || pub_uncompressed[0] != 0x04) return false;
    if (r_len == 0 || r_len > c->coord_bytes || r_be[0] == 0) return false;
    if (s_len == 0 || s_len > c->coord_bytes || s_be[0] == 0) return false;

    uint32_t qx[12], qy[12], r_w[12], s_w[12];
    stone_bi_from_be(qx, c->k, pub_uncompressed + 1, c->coord_bytes);
    stone_bi_from_be(qy, c->k, pub_uncompressed + 1 + c->coord_bytes, c->coord_bytes);
    if (stone_bi_cmp(qx, c->p, c->k) >= 0 || stone_bi_cmp(qy, c->p, c->k) >= 0) return false;

    stone_bi_from_be(r_w, c->k, r_be, r_len);
    stone_bi_from_be(s_w, c->k, s_be, s_len);
    if (stone_bi_is_zero(r_w, c->k) || stone_bi_cmp(r_w, c->n, c->k) >= 0) return false;
    if (stone_bi_is_zero(s_w, c->k) || stone_bi_cmp(s_w, c->n, c->k) >= 0) return false;

    /* Convert Q and G to Montgomery Jacobian coordinates and verify Q on curve */
    StoneEcPoint G, Q, GpQ, R;
    memset(&G, 0, sizeof(G));
    memset(&Q, 0, sizeof(Q));
    stone_fp_mul(c, Q.x, qx, c->p_r2);
    stone_fp_mul(c, Q.y, qy, c->p_r2);
    memcpy(Q.z, c->p_one_m, c->k * sizeof(uint32_t));
    Q.inf = false;
    if (!stone_ec_on_curve(c, Q.x, Q.y)) return false;

    stone_fp_mul(c, G.x, c->gx, c->p_r2);
    stone_fp_mul(c, G.y, c->gy, c->p_r2);
    memcpy(G.z, c->p_one_m, c->k * sizeof(uint32_t));
    G.inf = false;

    /* Hash truncation to leftmost coord_bytes (FIPS 186-4) */
    size_t z_bytes = (hash_len > c->coord_bytes) ? c->coord_bytes : hash_len;
    uint32_t z_w[12];
    stone_bi_from_be(z_w, c->k, msg_hash, z_bytes);
    while (stone_bi_cmp(z_w, c->n, c->k) >= 0) stone_bi_sub(z_w, z_w, c->n, c->k);

    /* w = s^-1 mod n, u1 = z*w mod n, u2 = r*w mod n */
    uint32_t w[12], w_m[12], z_m[12], r_m[12], u1[12], u2[12], one[12] = {1};
    if (!stone_bi_modexp(w, s_w, c->n_m2, c->k, c->n, c->k)) return false;
    stone_mont_mul(w_m, w, c->n_r2, c->n, c->n_n0p, c->k);
    stone_mont_mul(z_m, z_w, c->n_r2, c->n, c->n_n0p, c->k);
    stone_mont_mul(r_m, r_w, c->n_r2, c->n, c->n_n0p, c->k);
    stone_mont_mul(u1, z_m, w_m, c->n, c->n_n0p, c->k);
    stone_mont_mul(u1, u1, one, c->n, c->n_n0p, c->k);
    stone_mont_mul(u2, r_m, w_m, c->n, c->n_n0p, c->k);
    stone_mont_mul(u2, u2, one, c->n, c->n_n0p, c->k);

    /* Shamir's trick: R = u1*G + u2*Q */
    stone_ec_add(c, &GpQ, &G, &Q);
    R.inf = true;
    size_t total_bits = c->k * 32;
    for (size_t bit = total_bits; bit > 0; bit--) {
        if (!R.inf) stone_ec_double(c, &R, &R);
        size_t idx = bit - 1;
        unsigned int b1 = (u1[idx / 32] >> (idx % 32)) & 1U;
        unsigned int b2 = (u2[idx / 32] >> (idx % 32)) & 1U;
        if (b1 && b2) stone_ec_add(c, &R, &R, &GpQ);
        else if (b1) stone_ec_add(c, &R, &R, &G);
        else if (b2) stone_ec_add(c, &R, &R, &Q);
    }
    if (R.inf || stone_bi_is_zero(R.z, c->k)) return false;

    /* Affine rx = R.x * (R.z^2)^-1 mod p */
    uint32_t z2_m[12], z2[12], z2_inv[12], z2_inv_m[12], rx_m[12], rx[12];
    stone_fp_sqr(c, z2_m, R.z);
    stone_mont_mul(z2, z2_m, one, c->p, c->p_n0p, c->k);
    if (!stone_bi_modexp(z2_inv, z2, c->p_m2, c->k, c->p, c->k)) return false;
    stone_fp_mul(c, z2_inv_m, z2_inv, c->p_r2);
    stone_fp_mul(c, rx_m, R.x, z2_inv_m);
    stone_mont_mul(rx, rx_m, one, c->p, c->p_n0p, c->k);

    if (stone_bi_cmp(rx, c->n, c->k) >= 0) stone_bi_sub(rx, rx, c->n, c->k);
    return stone_bi_cmp(rx, r_w, c->k) == 0;
}

/* --- 6. ASN.1 DER Reader & X.509v3 Certificate Parser --- */

typedef struct StoneDerCur {
    const uint8_t *p;
    size_t len;
} StoneDerCur;

typedef struct StoneDerTlv {
    uint8_t tag;
    const uint8_t *val;
    size_t val_len;
    const uint8_t *raw;
    size_t raw_len;
} StoneDerTlv;

static bool stone_der_next(StoneDerCur *cur, StoneDerTlv *out) {
    if (cur->len < 2) return false;
    const uint8_t *start = cur->p;
    uint8_t tag = cur->p[0];
    uint8_t lb = cur->p[1];
    size_t hdr = 2;
    size_t vlen = 0;
    if ((lb & 0x80U) == 0U) {
        vlen = lb;
    } else {
        size_t nbytes = lb & 0x7fU;
        if (nbytes == 0 || nbytes > 4 || cur->len < 2 + nbytes) return false;
        if (cur->p[2] == 0x00) return false; /* non-minimal DER length */
        for (size_t i = 0; i < nbytes; i++) {
            vlen = (vlen << 8) | cur->p[2 + i];
        }
        if (vlen < 128) return false; /* non-minimal DER length */
        hdr += nbytes;
    }
    if (cur->len < hdr || vlen > cur->len - hdr) return false;
    out->tag = tag;
    out->val = start + hdr;
    out->val_len = vlen;
    out->raw = start;
    out->raw_len = hdr + vlen;
    cur->p += hdr + vlen;
    cur->len -= hdr + vlen;
    return true;
}

static bool stone_der_expect(StoneDerCur *cur, uint8_t tag, StoneDerTlv *out) {
    if (!stone_der_next(cur, out)) return false;
    return out->tag == tag;
}

static bool stone_der_oid_eq(const StoneDerTlv *oid, const uint8_t *bytes, size_t len) {
    return oid->tag == 0x06 && oid->val_len == len && memcmp(oid->val, bytes, len) == 0;
}

static bool stone_der_parse_uint(const StoneDerTlv *tlv, const uint8_t **bytes_out, size_t *len_out) {
    if (tlv->tag != 0x02 || tlv->val_len == 0) return false;
    if (tlv->val[0] & 0x80U) return false; /* negative integer */
    const uint8_t *p = tlv->val;
    size_t n = tlv->val_len;
    if (n > 1 && p[0] == 0x00) {
        if ((p[1] & 0x80U) == 0U) return false; /* non-minimal DER INTEGER (X.690 §8.3) */
        p++;
        n--;
    }
    *bytes_out = p;
    *len_out = n;
    return true;
}

static bool stone_der_consume_opt_null(StoneDerCur *cur) {
    if (cur->len == 0) return true;
    StoneDerTlv nul;
    return stone_der_expect(cur, 0x05, &nul) && nul.val_len == 0 && cur->len == 0;
}

static bool stone_ecdsa_verify_der(
    bool is_p384,
    const uint8_t *pub_uncompressed, size_t pub_len,
    const uint8_t *msg_hash, size_t hash_len,
    const uint8_t *sig_der, size_t sig_len
) {
    StoneDerCur cur = { sig_der, sig_len };
    StoneDerTlv seq, r_tlv, s_tlv;
    if (!stone_der_expect(&cur, 0x30, &seq) || cur.len != 0) return false;
    StoneDerCur inner = { seq.val, seq.val_len };
    if (!stone_der_expect(&inner, 0x02, &r_tlv)) return false;
    if (!stone_der_expect(&inner, 0x02, &s_tlv) || inner.len != 0) return false;
    const uint8_t *r_b = NULL, *s_b = NULL;
    size_t r_n = 0, s_n = 0;
    if (!stone_der_parse_uint(&r_tlv, &r_b, &r_n)) return false;
    if (!stone_der_parse_uint(&s_tlv, &s_b, &s_n)) return false;
    return stone_ecdsa_verify_rs(is_p384, pub_uncompressed, pub_len, msg_hash, hash_len, r_b, r_n, s_b, s_n);
}

typedef enum StoneX509SigAlg {
    STONE_X509_SIG_UNKNOWN = 0,
    STONE_X509_SIG_RSA_PKCS1_SHA256,
    STONE_X509_SIG_RSA_PKCS1_SHA384,
    STONE_X509_SIG_RSA_PKCS1_SHA512,
    STONE_X509_SIG_RSA_PSS,
    STONE_X509_SIG_ECDSA_SHA256,
    STONE_X509_SIG_ECDSA_SHA384,
    STONE_X509_SIG_ECDSA_SHA512
} StoneX509SigAlg;

typedef enum StoneX509PkType {
    STONE_X509_PK_UNKNOWN = 0,
    STONE_X509_PK_RSA,
    STONE_X509_PK_EC_P256,
    STONE_X509_PK_EC_P384
} StoneX509PkType;

#define STONE_X509_KU_DIGITAL_SIGNATURE (1U << 0)
#define STONE_X509_KU_KEY_CERT_SIGN     (1U << 5)

typedef struct StoneX509Cert {
    const uint8_t *tbs_der;
    size_t tbs_len;
    int version; /* 0=v1, 1=v2, 2=v3 */
    StoneX509SigAlg sig_alg;
    size_t pss_hash_len;
    size_t pss_salt_len;
    const uint8_t *issuer_der;
    size_t issuer_len;
    const uint8_t *subject_der;
    size_t subject_len;
    char subject_cn[256];
    size_t subject_cn_len;
    int64_t not_before;
    int64_t not_after;
    StoneX509PkType pk_type;
    const uint8_t *rsa_n;
    size_t rsa_n_len;
    const uint8_t *rsa_e;
    size_t rsa_e_len;
    const uint8_t *ec_pub;
    size_t ec_pub_len;
    bool has_basic_constraints;
    bool is_ca;
    bool has_pathlen;
    int pathlen;
    bool has_key_usage;
    uint16_t key_usage;
    bool has_eku;
    bool eku_server_auth;
    bool has_san;
    const uint8_t *san_der;
    size_t san_len;
    const uint8_t *sig_val;
    size_t sig_val_len;
} StoneX509Cert;

static int64_t stone_days_from_civil(int64_t y, unsigned int m, unsigned int d) {
    y -= (m <= 2U) ? 1 : 0;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned int yoe = (unsigned int)(y - era * 400);
    unsigned int mp = (m > 2U) ? (m - 3U) : (m + 9U);
    unsigned int doy = (153U * mp + 2U) / 5U + d - 1U;
    unsigned int doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return era * 146097LL + (int64_t)doe - 719468LL;
}

static bool stone_parse_2d(const uint8_t *p, unsigned int *out) {
    if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9') return false;
    *out = (unsigned int)((p[0] - '0') * 10 + (p[1] - '0'));
    return true;
}

static bool stone_x509_parse_time(const StoneDerTlv *t, int64_t *epoch_out) {
    unsigned int year = 0, mon = 0, day = 0, hr = 0, mn = 0, sc = 0;
    const uint8_t *p = t->val;
    if (t->tag == 0x17) { /* UTCTime: YYMMDDHHMMSSZ */
        if (t->val_len != 13 || p[12] != 'Z') return false;
        unsigned int yy = 0;
        if (!stone_parse_2d(p, &yy) || !stone_parse_2d(p + 2, &mon) || !stone_parse_2d(p + 4, &day)
            || !stone_parse_2d(p + 6, &hr) || !stone_parse_2d(p + 8, &mn) || !stone_parse_2d(p + 10, &sc))
            return false;
        year = (yy >= 50U) ? (1900U + yy) : (2000U + yy);
    } else if (t->tag == 0x18) { /* GeneralizedTime: YYYYMMDDHHMMSSZ */
        if (t->val_len != 15 || p[14] != 'Z') return false;
        unsigned int cc = 0, yy = 0;
        if (!stone_parse_2d(p, &cc) || !stone_parse_2d(p + 2, &yy) || !stone_parse_2d(p + 4, &mon)
            || !stone_parse_2d(p + 6, &day) || !stone_parse_2d(p + 8, &hr) || !stone_parse_2d(p + 10, &mn)
            || !stone_parse_2d(p + 12, &sc))
            return false;
        year = cc * 100U + yy;
    } else {
        return false;
    }
    if (mon < 1 || mon > 12 || day < 1 || day > 31 || hr > 23 || mn > 59 || sc > 60) return false;
    int64_t days = stone_days_from_civil((int64_t)year, mon, day);
    *epoch_out = days * 86400LL + (int64_t)hr * 3600LL + (int64_t)mn * 60LL + (int64_t)sc;
    return true;
}

static size_t stone_x509_hash_oid_len(const StoneDerTlv *oid) {
    static const uint8_t oid_sha256[9] = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01 };
    static const uint8_t oid_sha384[9] = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02 };
    static const uint8_t oid_sha512[9] = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03 };
    if (stone_der_oid_eq(oid, oid_sha256, 9)) return 32;
    if (stone_der_oid_eq(oid, oid_sha384, 9)) return 48;
    if (stone_der_oid_eq(oid, oid_sha512, 9)) return 64;
    return 0;
}

static bool stone_x509_parse_sig_alg(const StoneDerTlv *alg_seq, StoneX509SigAlg *alg_out, size_t *pss_hlen, size_t *pss_slen) {
    static const uint8_t oid_rsa_sha256[9]   = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0b };
    static const uint8_t oid_rsa_sha384[9]   = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0c };
    static const uint8_t oid_rsa_sha512[9]   = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0d };
    static const uint8_t oid_rsa_pss[9]      = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0a };
    static const uint8_t oid_mgf1[9]         = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x08 };
    static const uint8_t oid_ecdsa_sha256[8] = { 0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02 };
    static const uint8_t oid_ecdsa_sha384[8] = { 0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x03 };
    static const uint8_t oid_ecdsa_sha512[8] = { 0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x04 };

    StoneDerCur cur = { alg_seq->val, alg_seq->val_len };
    StoneDerTlv oid;
    if (!stone_der_expect(&cur, 0x06, &oid)) return false;
    *alg_out = STONE_X509_SIG_UNKNOWN;
    *pss_hlen = 0;
    *pss_slen = 0;

    if (stone_der_oid_eq(&oid, oid_rsa_sha256, 9)) {
        if (!stone_der_consume_opt_null(&cur)) return false;
        *alg_out = STONE_X509_SIG_RSA_PKCS1_SHA256;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_rsa_sha384, 9)) {
        if (!stone_der_consume_opt_null(&cur)) return false;
        *alg_out = STONE_X509_SIG_RSA_PKCS1_SHA384;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_rsa_sha512, 9)) {
        if (!stone_der_consume_opt_null(&cur)) return false;
        *alg_out = STONE_X509_SIG_RSA_PKCS1_SHA512;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_ecdsa_sha256, 8)) {
        if (cur.len != 0) return false;
        *alg_out = STONE_X509_SIG_ECDSA_SHA256;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_ecdsa_sha384, 8)) {
        if (cur.len != 0) return false;
        *alg_out = STONE_X509_SIG_ECDSA_SHA384;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_ecdsa_sha512, 8)) {
        if (cur.len != 0) return false;
        *alg_out = STONE_X509_SIG_ECDSA_SHA512;
        return true;
    }
    if (stone_der_oid_eq(&oid, oid_rsa_pss, 9)) {
        /* RFC 4055 Section 3.1 defaults: hash=SHA-1 (unsupported), mgf1=SHA-1, saltLength=20, trailerField=1 */
        size_t hash_len = 0;
        size_t mgf_hash_len = 0;
        size_t salt_len = 20;
        if (cur.len > 0) {
            StoneDerTlv params;
            if (!stone_der_expect(&cur, 0x30, &params) || cur.len != 0) return false;
            StoneDerCur pc = { params.val, params.val_len };
            uint8_t prev_tag = 0;
            while (pc.len > 0) {
                StoneDerTlv f;
                if (!stone_der_next(&pc, &f)) return false;
                if (f.tag <= prev_tag) return false;
                prev_tag = f.tag;
                if (f.tag == 0xa0) {
                    StoneDerCur hc = { f.val, f.val_len };
                    StoneDerTlv hseq, hoid;
                    if (!stone_der_expect(&hc, 0x30, &hseq) || hc.len != 0) return false;
                    StoneDerCur hinner = { hseq.val, hseq.val_len };
                    if (!stone_der_expect(&hinner, 0x06, &hoid) || !stone_der_consume_opt_null(&hinner)) return false;
                    hash_len = stone_x509_hash_oid_len(&hoid);
                } else if (f.tag == 0xa1) {
                    StoneDerCur mc = { f.val, f.val_len };
                    StoneDerTlv mseq, moid, mhseq, mhoid;
                    if (!stone_der_expect(&mc, 0x30, &mseq) || mc.len != 0) return false;
                    StoneDerCur minner = { mseq.val, mseq.val_len };
                    if (!stone_der_expect(&minner, 0x06, &moid) || !stone_der_oid_eq(&moid, oid_mgf1, 9)) return false;
                    if (!stone_der_expect(&minner, 0x30, &mhseq) || minner.len != 0) return false;
                    StoneDerCur mhinner = { mhseq.val, mhseq.val_len };
                    if (!stone_der_expect(&mhinner, 0x06, &mhoid) || !stone_der_consume_opt_null(&mhinner)) return false;
                    mgf_hash_len = stone_x509_hash_oid_len(&mhoid);
                } else if (f.tag == 0xa2) {
                    StoneDerCur sc = { f.val, f.val_len };
                    StoneDerTlv sint;
                    const uint8_t *sl_b = NULL;
                    size_t sl_n = 0;
                    if (!stone_der_expect(&sc, 0x02, &sint) || sc.len != 0) return false;
                    if (!stone_der_parse_uint(&sint, &sl_b, &sl_n) || sl_n > 2) return false;
                    size_t sl = 0;
                    for (size_t i = 0; i < sl_n; i++) sl = (sl << 8) | sl_b[i];
                    salt_len = sl;
                } else if (f.tag == 0xa3) {
                    StoneDerCur tc2 = { f.val, f.val_len };
                    StoneDerTlv tint;
                    const uint8_t *tr_b = NULL;
                    size_t tr_n = 0;
                    if (!stone_der_expect(&tc2, 0x02, &tint) || tc2.len != 0) return false;
                    if (!stone_der_parse_uint(&tint, &tr_b, &tr_n) || tr_n != 1 || tr_b[0] != 1U) return false;
                } else {
                    return false;
                }
            }
        }
        if (hash_len == 0) {
            *alg_out = STONE_X509_SIG_UNKNOWN;
            return true;
        }
        if (mgf_hash_len != hash_len) return false;
        *alg_out = STONE_X509_SIG_RSA_PSS;
        *pss_hlen = hash_len;
        *pss_slen = salt_len;
        return true;
    }
    return true; /* unknown algorithm parsed syntactically */
}

static bool stone_x509_extract_cn(const uint8_t *name_der, size_t name_len, char out[256], size_t *out_len) {
    static const uint8_t oid_cn[3] = { 0x55, 0x04, 0x03 };
    out[0] = '\0';
    *out_len = 0;
    StoneDerCur cur = { name_der, name_len };
    StoneDerTlv seq;
    if (!stone_der_expect(&cur, 0x30, &seq) || cur.len != 0) return false;
    StoneDerCur rdns = { seq.val, seq.val_len };
    while (rdns.len > 0) {
        StoneDerTlv set_t;
        if (!stone_der_expect(&rdns, 0x31, &set_t)) return false;
        StoneDerCur atvs = { set_t.val, set_t.val_len };
        while (atvs.len > 0) {
            StoneDerTlv atv, oid, val;
            if (!stone_der_expect(&atvs, 0x30, &atv)) return false;
            StoneDerCur ac = { atv.val, atv.val_len };
            if (!stone_der_expect(&ac, 0x06, &oid) || !stone_der_next(&ac, &val) || ac.len != 0) return false;
            if (stone_der_oid_eq(&oid, oid_cn, 3)) {
                if (val.tag == 0x1e || val.tag == 0x1c) {
                    /* BMPString / UniversalString cannot be matched as ASCII CN */
                    out[0] = '\0';
                    *out_len = 0;
                } else {
                    if (val.val_len > 0 && memchr(val.val, 0, val.val_len) != NULL) return false;
                    if (val.val_len > 0 && val.val_len < 256) {
                        memcpy(out, val.val, val.val_len);
                        out[val.val_len] = '\0';
                        *out_len = val.val_len;
                    } else {
                        out[0] = '\0';
                        *out_len = 0;
                    }
                }
            }
        }
    }
    return true;
}

static bool stone_x509_parse(const uint8_t *der, size_t der_len, StoneX509Cert *cert) {
    static const uint8_t oid_rsa_enc[9]        = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01 };
    static const uint8_t oid_rsa_pss[9]        = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0a };
    static const uint8_t oid_ec_pk[7]          = { 0x2a,0x86,0x48,0xce,0x3d,0x02,0x01 };
    static const uint8_t oid_p256[8]           = { 0x2a,0x86,0x48,0xce,0x3d,0x03,0x01,0x07 };
    static const uint8_t oid_p384[5]           = { 0x2b,0x81,0x04,0x00,0x22 };
    static const uint8_t oid_ku[3]             = { 0x55,0x1d,0x0f };
    static const uint8_t oid_san[3]            = { 0x55,0x1d,0x11 };
    static const uint8_t oid_bc[3]             = { 0x55,0x1d,0x13 };
    static const uint8_t oid_eku[3]            = { 0x55,0x1d,0x25 };
    static const uint8_t oid_kp_server_auth[8] = { 0x2b,0x06,0x01,0x05,0x05,0x07,0x03,0x01 };
    static const uint8_t oid_kp_any_eku[4]     = { 0x55,0x1d,0x25,0x00 };

    memset(cert, 0, sizeof(*cert));
    StoneDerCur top = { der, der_len };
    StoneDerTlv cert_seq, tbs, outer_alg, sig_bits;
    if (!stone_der_expect(&top, 0x30, &cert_seq) || top.len != 0) return false;
    StoneDerCur cc = { cert_seq.val, cert_seq.val_len };
    if (!stone_der_expect(&cc, 0x30, &tbs)) return false;
    if (!stone_der_expect(&cc, 0x30, &outer_alg)) return false;
    if (!stone_der_expect(&cc, 0x03, &sig_bits) || cc.len != 0) return false;
    if (sig_bits.val_len < 2 || sig_bits.val[0] != 0x00) return false;

    cert->tbs_der = tbs.raw;
    cert->tbs_len = tbs.raw_len;
    cert->sig_val = sig_bits.val + 1;
    cert->sig_val_len = sig_bits.val_len - 1;
    if (!stone_x509_parse_sig_alg(&outer_alg, &cert->sig_alg, &cert->pss_hash_len, &cert->pss_salt_len))
        return false;

    StoneDerCur tc = { tbs.val, tbs.val_len };
    StoneDerTlv item;
    if (!stone_der_next(&tc, &item)) return false;
    if (item.tag == 0xa0) {
        StoneDerCur vc = { item.val, item.val_len };
        StoneDerTlv vint;
        if (!stone_der_expect(&vc, 0x02, &vint) || vc.len != 0 || vint.val_len != 1 || vint.val[0] > 2U)
            return false;
        cert->version = (int)vint.val[0];
        if (!stone_der_next(&tc, &item)) return false; /* serialNumber */
    }
    if (item.tag != 0x02 || item.val_len == 0) return false; /* serialNumber */

    StoneDerTlv tbs_alg, issuer, validity, subject, spki;
    if (!stone_der_expect(&tc, 0x30, &tbs_alg)) return false;
    if (tbs_alg.raw_len != outer_alg.raw_len || memcmp(tbs_alg.raw, outer_alg.raw, outer_alg.raw_len) != 0)
        return false;
    if (!stone_der_expect(&tc, 0x30, &issuer)) return false;
    if (!stone_der_expect(&tc, 0x30, &validity)) return false;
    if (!stone_der_expect(&tc, 0x30, &subject)) return false;
    if (!stone_der_expect(&tc, 0x30, &spki)) return false;

    cert->issuer_der = issuer.raw;
    cert->issuer_len = issuer.raw_len;
    cert->subject_der = subject.raw;
    cert->subject_len = subject.raw_len;
    if (!stone_x509_extract_cn(subject.raw, subject.raw_len, cert->subject_cn, &cert->subject_cn_len))
        return false;

    /* Validity */
    StoneDerCur valc = { validity.val, validity.val_len };
    StoneDerTlv nb, na;
    if (!stone_der_next(&valc, &nb) || !stone_der_next(&valc, &na) || valc.len != 0) return false;
    if (!stone_x509_parse_time(&nb, &cert->not_before) || !stone_x509_parse_time(&na, &cert->not_after))
        return false;

    /* SubjectPublicKeyInfo */
    StoneDerCur sc = { spki.val, spki.val_len };
    StoneDerTlv pk_alg, pk_bits;
    if (!stone_der_expect(&sc, 0x30, &pk_alg) || !stone_der_expect(&sc, 0x03, &pk_bits) || sc.len != 0)
        return false;
    if (pk_bits.val_len < 2 || pk_bits.val[0] != 0x00) return false;
    StoneDerCur ac = { pk_alg.val, pk_alg.val_len };
    StoneDerTlv pk_oid;
    if (!stone_der_expect(&ac, 0x06, &pk_oid)) return false;

    if (stone_der_oid_eq(&pk_oid, oid_rsa_enc, 9) || stone_der_oid_eq(&pk_oid, oid_rsa_pss, 9)) {
        if (stone_der_oid_eq(&pk_oid, oid_rsa_enc, 9) && !stone_der_consume_opt_null(&ac)) return false;
        StoneDerCur rk = { pk_bits.val + 1, pk_bits.val_len - 1 };
        StoneDerTlv rseq, rn, re;
        if (!stone_der_expect(&rk, 0x30, &rseq) || rk.len != 0) return false;
        StoneDerCur rkc = { rseq.val, rseq.val_len };
        if (!stone_der_expect(&rkc, 0x02, &rn) || !stone_der_expect(&rkc, 0x02, &re) || rkc.len != 0)
            return false;
        if (!stone_der_parse_uint(&rn, &cert->rsa_n, &cert->rsa_n_len)
            || !stone_der_parse_uint(&re, &cert->rsa_e, &cert->rsa_e_len))
            return false;
        cert->pk_type = STONE_X509_PK_RSA;
    } else if (stone_der_oid_eq(&pk_oid, oid_ec_pk, 7)) {
        StoneDerTlv curve_oid;
        if (stone_der_expect(&ac, 0x06, &curve_oid) && ac.len == 0) {
            if (stone_der_oid_eq(&curve_oid, oid_p256, 8) && pk_bits.val_len - 1 == 65) {
                cert->pk_type = STONE_X509_PK_EC_P256;
                cert->ec_pub = pk_bits.val + 1;
                cert->ec_pub_len = 65;
            } else if (stone_der_oid_eq(&curve_oid, oid_p384, 5) && pk_bits.val_len - 1 == 97) {
                cert->pk_type = STONE_X509_PK_EC_P384;
                cert->ec_pub = pk_bits.val + 1;
                cert->ec_pub_len = 97;
            }
        }
    }

    /* Optional uniqueIDs (v2/v3 only) and [3] Extensions (v3 only) */
    bool saw_issuer_uid = false, saw_subject_uid = false, saw_exts = false;
    while (tc.len > 0) {
        StoneDerTlv ext_wrap;
        if (!stone_der_next(&tc, &ext_wrap)) return false;
        if (ext_wrap.tag == 0x81) {
            if (cert->version < 1 || saw_issuer_uid || saw_subject_uid || saw_exts) return false;
            saw_issuer_uid = true;
        } else if (ext_wrap.tag == 0x82) {
            if (cert->version < 1 || saw_subject_uid || saw_exts) return false;
            saw_subject_uid = true;
        } else if (ext_wrap.tag == 0xa3) {
            if (cert->version != 2 || saw_exts) return false;
            saw_exts = true;
            StoneDerCur ewc = { ext_wrap.val, ext_wrap.val_len };
            StoneDerTlv ext_seq;
            if (!stone_der_expect(&ewc, 0x30, &ext_seq) || ewc.len != 0) return false;
            StoneDerCur elist = { ext_seq.val, ext_seq.val_len };
            while (elist.len > 0) {
                StoneDerTlv ext, eoid, ev;
                if (!stone_der_expect(&elist, 0x30, &ext)) return false;
                StoneDerCur ec = { ext.val, ext.val_len };
                if (!stone_der_expect(&ec, 0x06, &eoid)) return false;
                if (!stone_der_next(&ec, &ev)) return false;
                bool is_critical = false;
                if (ev.tag == 0x01) { /* critical BOOLEAN */
                    if (ev.val_len != 1) return false;
                    is_critical = (ev.val[0] != 0);
                    if (!stone_der_next(&ec, &ev)) return false;
                }
                if (ev.tag != 0x04 || ec.len != 0) return false; /* extnValue OCTET STRING */
                if (stone_der_oid_eq(&eoid, oid_san, 3)) {
                    if (cert->has_san) return false;
                    cert->has_san = true;
                    cert->san_der = ev.val;
                    cert->san_len = ev.val_len;
                    StoneDerCur sanc = { ev.val, ev.val_len };
                    StoneDerTlv sanseq;
                    if (!stone_der_expect(&sanc, 0x30, &sanseq) || sanc.len != 0) return false;
                    StoneDerCur gc = { sanseq.val, sanseq.val_len };
                    while (gc.len > 0) {
                        StoneDerTlv gn;
                        if (!stone_der_next(&gc, &gn)) return false;
                        if (gn.tag == 0x82 && gn.val_len > 0 && memchr(gn.val, 0, gn.val_len) != NULL)
                            return false;
                    }
                } else if (stone_der_oid_eq(&eoid, oid_bc, 3)) {
                    if (cert->has_basic_constraints) return false;
                    cert->has_basic_constraints = true;
                    StoneDerCur bcc = { ev.val, ev.val_len };
                    StoneDerTlv bcseq;
                    if (!stone_der_expect(&bcc, 0x30, &bcseq) || bcc.len != 0) return false;
                    StoneDerCur bci = { bcseq.val, bcseq.val_len };
                    bool saw_ca = false, saw_pl = false;
                    while (bci.len > 0) {
                        StoneDerTlv bf;
                        if (!stone_der_next(&bci, &bf)) return false;
                        if (bf.tag == 0x01 && !saw_ca && !saw_pl) {
                            if (bf.val_len != 1) return false;
                            cert->is_ca = (bf.val[0] != 0);
                            saw_ca = true;
                        } else if (bf.tag == 0x02 && !saw_pl) {
                            const uint8_t *pl_b = NULL;
                            size_t pl_n = 0;
                            if (!stone_der_parse_uint(&bf, &pl_b, &pl_n) || pl_n > 2) return false;
                            int pl = 0;
                            for (size_t i = 0; i < pl_n; i++) pl = (pl << 8) | pl_b[i];
                            cert->has_pathlen = true;
                            cert->pathlen = pl;
                            saw_pl = true;
                        } else {
                            return false;
                        }
                    }
                } else if (stone_der_oid_eq(&eoid, oid_ku, 3)) {
                    if (cert->has_key_usage) return false;
                    cert->has_key_usage = true;
                    StoneDerCur kuc = { ev.val, ev.val_len };
                    StoneDerTlv kubits;
                    if (!stone_der_expect(&kuc, 0x03, &kubits) || kuc.len != 0 || kubits.val_len == 0)
                        return false;
                    uint8_t unused = kubits.val[0];
                    if (unused > 7U) return false;
                    if (kubits.val_len == 1) {
                        if (unused != 0U) return false;
                        cert->key_usage = 0U;
                    } else {
                        if (unused > 0U
                            && (kubits.val[kubits.val_len - 1] & (uint8_t)((1U << unused) - 1U)) != 0U) {
                            return false;
                        }
                        size_t total_bits = (kubits.val_len - 1) * 8 - (size_t)unused;
                        uint16_t ku = 0U;
                        for (size_t bit = 0; bit < total_bits && bit < 16; bit++) {
                            uint8_t bv = kubits.val[1 + (bit / 8)];
                            if ((bv & (uint8_t)(0x80U >> (bit % 8))) != 0U) {
                                ku |= (uint16_t)(1U << bit);
                            }
                        }
                        cert->key_usage = ku;
                    }
                } else if (stone_der_oid_eq(&eoid, oid_eku, 3)) {
                    if (cert->has_eku) return false;
                    cert->has_eku = true;
                    StoneDerCur ekuc = { ev.val, ev.val_len };
                    StoneDerTlv ekuseq;
                    if (!stone_der_expect(&ekuc, 0x30, &ekuseq) || ekuc.len != 0 || ekuseq.val_len == 0)
                        return false;
                    StoneDerCur ekui = { ekuseq.val, ekuseq.val_len };
                    while (ekui.len > 0) {
                        StoneDerTlv kp;
                        if (!stone_der_expect(&ekui, 0x06, &kp)) return false;
                        if (stone_der_oid_eq(&kp, oid_kp_server_auth, 8)
                            || stone_der_oid_eq(&kp, oid_kp_any_eku, 4)) {
                            cert->eku_server_auth = true;
                        }
                    }
                } else if (is_critical) {
                    /* RFC 5280 Section 4.2: MUST reject any unrecognized critical extension (incl. NameConstraints) */
                    return false;
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

static bool stone_x509_verify_cert_sig(const StoneX509Cert *child, const StoneX509Cert *issuer) {
    uint8_t digest[64];
    switch (child->sig_alg) {
        case STONE_X509_SIG_RSA_PKCS1_SHA256:
            if (issuer->pk_type != STONE_X509_PK_RSA) return false;
            stone_sha256_raw(child->tbs_der, child->tbs_len, digest);
            return stone_rsa_verify_pkcs1(issuer->rsa_n, issuer->rsa_n_len, issuer->rsa_e, issuer->rsa_e_len,
                                          32, digest, child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_RSA_PKCS1_SHA384:
            if (issuer->pk_type != STONE_X509_PK_RSA) return false;
            stone_sha384_raw(child->tbs_der, child->tbs_len, digest);
            return stone_rsa_verify_pkcs1(issuer->rsa_n, issuer->rsa_n_len, issuer->rsa_e, issuer->rsa_e_len,
                                          48, digest, child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_RSA_PKCS1_SHA512:
            if (issuer->pk_type != STONE_X509_PK_RSA) return false;
            stone_tls_sha512_raw(child->tbs_der, child->tbs_len, digest);
            return stone_rsa_verify_pkcs1(issuer->rsa_n, issuer->rsa_n_len, issuer->rsa_e, issuer->rsa_e_len,
                                          64, digest, child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_RSA_PSS:
            if (issuer->pk_type != STONE_X509_PK_RSA) return false;
            if (child->pss_hash_len != 32 && child->pss_hash_len != 48 && child->pss_hash_len != 64) return false;
            stone_tls_hash(child->pss_hash_len, child->tbs_der, child->tbs_len, digest);
            return stone_rsa_verify_pss(issuer->rsa_n, issuer->rsa_n_len, issuer->rsa_e, issuer->rsa_e_len,
                                        child->pss_hash_len, child->pss_salt_len, digest,
                                        child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_ECDSA_SHA256:
            if (issuer->pk_type != STONE_X509_PK_EC_P256 && issuer->pk_type != STONE_X509_PK_EC_P384) return false;
            stone_sha256_raw(child->tbs_der, child->tbs_len, digest);
            return stone_ecdsa_verify_der(issuer->pk_type == STONE_X509_PK_EC_P384,
                                          issuer->ec_pub, issuer->ec_pub_len,
                                          digest, 32, child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_ECDSA_SHA384:
            if (issuer->pk_type != STONE_X509_PK_EC_P256 && issuer->pk_type != STONE_X509_PK_EC_P384) return false;
            stone_sha384_raw(child->tbs_der, child->tbs_len, digest);
            return stone_ecdsa_verify_der(issuer->pk_type == STONE_X509_PK_EC_P384,
                                          issuer->ec_pub, issuer->ec_pub_len,
                                          digest, 48, child->sig_val, child->sig_val_len);
        case STONE_X509_SIG_ECDSA_SHA512:
            if (issuer->pk_type != STONE_X509_PK_EC_P256 && issuer->pk_type != STONE_X509_PK_EC_P384) return false;
            stone_tls_sha512_raw(child->tbs_der, child->tbs_len, digest);
            return stone_ecdsa_verify_der(issuer->pk_type == STONE_X509_PK_EC_P384,
                                          issuer->ec_pub, issuer->ec_pub_len,
                                          digest, 64, child->sig_val, child->sig_val_len);
        default:
            return false;
    }
}

/* --- 7. RFC 6125 Hostname & SAN iPAddress Matching --- */

static bool stone_tls_is_ip_literal_len(const char *s, size_t len) {
    if (!s || len == 0) return false;
    bool has_colon = false;
    bool all_ipv4_chars = true;
    for (size_t i = 0; i < len; i++) {
        if (s[i] == ':') has_colon = true;
        if (!((s[i] >= '0' && s[i] <= '9') || s[i] == '.')) all_ipv4_chars = false;
    }
    return has_colon || all_ipv4_chars;
}

static bool stone_tls_is_ip_literal(const char *s) {
    return s ? stone_tls_is_ip_literal_len(s, strlen(s)) : false;
}

static bool stone_parse_ipv4_len(const char *s, size_t len, uint8_t out[4]) {
    if (!s || len < 7 || len > 15) return false;
    size_t pos = 0;
    for (int oct = 0; oct < 4; oct++) {
        if (oct > 0) {
            if (pos >= len || s[pos] != '.') return false;
            pos++;
        }
        if (pos >= len || s[pos] < '0' || s[pos] > '9') return false;
        size_t start = pos;
        unsigned int val = 0;
        while (pos < len && s[pos] >= '0' && s[pos] <= '9') {
            if (pos - start >= 3) return false;
            val = val * 10U + (unsigned int)(s[pos] - '0');
            pos++;
        }
        if (pos - start > 1 && s[start] == '0') return false;
        if (val > 255U) return false;
        out[oct] = (uint8_t)val;
    }
    return pos == len;
}

static int stone_hex_digit_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool stone_parse_ipv6_len(const char *s, size_t len, uint8_t out[16]) {
    if (!s || len < 2) return false;
    if (s[0] == '[' && s[len - 1] == ']') {
        s++;
        len -= 2;
        if (len < 2) return false;
    }
    uint16_t head[8], tail[8];
    size_t hcnt = 0, tcnt = 0;
    bool saw_dbl = false;
    size_t pos = 0;
    if (len >= 2 && s[0] == ':' && s[1] == ':') {
        saw_dbl = true;
        pos = 2;
        if (pos == len) {
            memset(out, 0, 16);
            return true;
        }
    }
    while (pos < len) {
        const char *colon = (const char *)memchr(s + pos, ':', len - pos);
        const char *dot = (const char *)memchr(s + pos, '.', len - pos);
        if (colon == NULL && dot != NULL) {
            uint8_t v4[4];
            if (!stone_parse_ipv4_len(s + pos, len - pos, v4)) return false;
            uint16_t w0 = (uint16_t)(((uint16_t)v4[0] << 8) | v4[1]);
            uint16_t w1 = (uint16_t)(((uint16_t)v4[2] << 8) | v4[3]);
            if (!saw_dbl) {
                if (hcnt + 2 > 8) return false;
                head[hcnt++] = w0;
                head[hcnt++] = w1;
            } else {
                if (tcnt + 2 > 8) return false;
                tail[tcnt++] = w0;
                tail[tcnt++] = w1;
            }
            pos = len;
            break;
        }
        size_t start = pos;
        unsigned int val = 0;
        while (pos < len && s[pos] != ':') {
            int dv = stone_hex_digit_val(s[pos]);
            if (dv < 0 || pos - start >= 4) return false;
            val = (val << 4) | (unsigned int)dv;
            pos++;
        }
        if (pos == start) return false;
        if (!saw_dbl) {
            if (hcnt >= 8) return false;
            head[hcnt++] = (uint16_t)val;
        } else {
            if (tcnt >= 8) return false;
            tail[tcnt++] = (uint16_t)val;
        }
        if (pos == len) break;
        pos++;
        if (pos == len) return false;
        if (s[pos] == ':') {
            if (saw_dbl) return false;
            saw_dbl = true;
            pos++;
            if (pos == len) break;
        }
    }
    if (!saw_dbl) {
        if (hcnt != 8) return false;
    } else {
        if (hcnt + tcnt >= 8) return false;
    }
    memset(out, 0, 16);
    for (size_t i = 0; i < hcnt; i++) {
        out[2 * i]     = (uint8_t)(head[i] >> 8);
        out[2 * i + 1] = (uint8_t)(head[i] & 0xffU);
    }
    size_t tail_start = 8 - tcnt;
    for (size_t i = 0; i < tcnt; i++) {
        out[2 * (tail_start + i)]     = (uint8_t)(tail[i] >> 8);
        out[2 * (tail_start + i) + 1] = (uint8_t)(tail[i] & 0xffU);
    }
    return true;
}

static bool stone_parse_ip_literal_len(const char *s, size_t len, uint8_t out[16], size_t *out_len) {
    if (stone_parse_ipv4_len(s, len, out)) {
        *out_len = 4;
        return true;
    }
    if (stone_parse_ipv6_len(s, len, out)) {
        *out_len = 16;
        return true;
    }
    return false;
}

static char stone_ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static bool stone_dns_eq_ci(const char *a, size_t alen, const char *b, size_t blen) {
    if (alen != blen) return false;
    for (size_t i = 0; i < alen; i++) {
        if (stone_ascii_lower(a[i]) != stone_ascii_lower(b[i])) return false;
    }
    return true;
}

static bool stone_hostname_match_pattern(const char *pattern, size_t plen, const char *host, size_t hlen) {
    if (!pattern || !host || plen == 0 || hlen == 0) return false;
    if (memchr(pattern, 0, plen) != NULL || memchr(host, 0, hlen) != NULL) return false;
    if (pattern[plen - 1] == '.') plen--;
    if (host[hlen - 1] == '.') hlen--;
    if (plen == 0 || hlen == 0) return false;

    if (plen >= 3 && pattern[0] == '*' && pattern[1] == '.') {
        /* RFC 6125: wildcards MUST NOT match IP address literals */
        if (stone_tls_is_ip_literal_len(host, hlen)) return false;
        /* Single-label wildcard: must have at least one dot after "*." */
        const char *suffix = pattern + 1; /* includes leading '.' */
        size_t slen = plen - 1;
        bool has_dot_in_rest = false;
        for (size_t i = 2; i < plen; i++) {
            if (pattern[i] == '.') has_dot_in_rest = true;
            if (pattern[i] == '*') return false; /* disallow multiple wildcards */
        }
        if (!has_dot_in_rest) return false;
        if (hlen <= slen) return false;
        size_t label_len = hlen - slen;
        for (size_t i = 0; i < label_len; i++) {
            if (host[i] == '.') return false; /* wildcard matches single label only */
        }
        return stone_dns_eq_ci(suffix, slen, host + label_len, slen);
    }
    for (size_t i = 0; i < plen; i++) {
        if (pattern[i] == '*') return false;
    }
    return stone_dns_eq_ci(pattern, plen, host, hlen);
}

static bool stone_x509_match_hostname(const StoneX509Cert *leaf, const char *host) {
    if (!host || host[0] == '\0') return false;
    size_t hlen = strlen(host);

    if (stone_tls_is_ip_literal_len(host, hlen)) {
        uint8_t ip_bytes[16];
        size_t ip_len = 0;
        if (!stone_parse_ip_literal_len(host, hlen, ip_bytes, &ip_len)) return false;
        if (!leaf->has_san || !leaf->san_der || leaf->san_len == 0) return false;
        StoneDerCur cur = { leaf->san_der, leaf->san_len };
        StoneDerTlv seq;
        if (!stone_der_expect(&cur, 0x30, &seq) || cur.len != 0) return false;
        StoneDerCur gc = { seq.val, seq.val_len };
        while (gc.len > 0) {
            StoneDerTlv gn;
            if (!stone_der_next(&gc, &gn)) return false;
            if (gn.tag == 0x87 && gn.val_len == ip_len && memcmp(gn.val, ip_bytes, ip_len) == 0) {
                return true;
            }
        }
        return false;
    }

    if (leaf->has_san || leaf->san_der != NULL) {
        if (!leaf->san_der || leaf->san_len == 0) return false;
        StoneDerCur cur = { leaf->san_der, leaf->san_len };
        StoneDerTlv seq;
        if (!stone_der_expect(&cur, 0x30, &seq) || cur.len != 0) return false;
        StoneDerCur gc = { seq.val, seq.val_len };
        while (gc.len > 0) {
            StoneDerTlv gn;
            if (!stone_der_next(&gc, &gn)) return false;
            if (gn.tag == 0x82) { /* dNSName IA5String */
                if (gn.val_len > 0 && memchr(gn.val, 0, gn.val_len) != NULL) return false;
                if (stone_hostname_match_pattern((const char *)gn.val, gn.val_len, host, hlen)) {
                    return true;
                }
            }
        }
        return false; /* RFC 6125: never fall back to CN when ANY SAN extension is present */
    }
    if (leaf->subject_cn_len > 0) {
        return stone_hostname_match_pattern(leaf->subject_cn, leaf->subject_cn_len, host, hlen);
    }
    return false;
}

/* --- 8. OS Root CA Trust Store (PEM on Linux/Unix, CryptoAPI on Windows) --- */

typedef struct StoneDerBuf {
    uint8_t *data;
    size_t len;
} StoneDerBuf;

typedef struct StoneCaStore {
    StoneDerBuf *certs;
    size_t count;
    size_t cap;
} StoneCaStore;

static void stone_ca_store_free(StoneCaStore *st) {
    for (size_t i = 0; i < st->count; i++) free(st->certs[i].data);
    free(st->certs);
    st->certs = NULL;
    st->count = 0;
    st->cap = 0;
}

static bool stone_ca_store_add(StoneCaStore *st, const uint8_t *der, size_t len) {
    if (len == 0) return false;
    if (st->count >= st->cap) {
        size_t ncap = (st->cap == 0) ? 128 : st->cap * 2;
        StoneDerBuf *nb = (StoneDerBuf *)realloc(st->certs, ncap * sizeof(StoneDerBuf));
        if (!nb) return false;
        st->certs = nb;
        st->cap = ncap;
    }
    uint8_t *copy = (uint8_t *)malloc(len);
    if (!copy) return false;
    memcpy(copy, der, len);
    st->certs[st->count].data = copy;
    st->certs[st->count].len = len;
    st->count++;
    return true;
}

static int stone_b64_val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static uint8_t *stone_b64_decode_pem(const char *src, size_t src_len, size_t *out_len) {
    uint8_t *out = (uint8_t *)malloc((src_len * 3) / 4 + 4);
    if (!out) return NULL;
    size_t o = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 0; i < src_len; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') break;
        int v = stone_b64_val(c);
        if (v < 0) { free(out); return NULL; }
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[o++] = (uint8_t)((acc >> bits) & 0xffU);
        }
    }
    *out_len = o;
    return out;
}

static bool stone_ca_store_load_pem_file(StoneCaStore *st, const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return false;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return false; }
    long fsz = ftell(fp);
    if (fsz <= 0 || fsz > 16 * 1024 * 1024) { fclose(fp); return false; }
    rewind(fp);
    char *buf = (char *)malloc((size_t)fsz + 1);
    if (!buf) { fclose(fp); return false; }
    size_t got = fread(buf, 1, (size_t)fsz, fp);
    fclose(fp);
    buf[got] = '\0';

    static const char begin_m[] = "-----BEGIN CERTIFICATE-----";
    static const char end_m[]   = "-----END CERTIFICATE-----";
    const char *p = buf;
    while ((p = strstr(p, begin_m)) != NULL) {
        p += sizeof(begin_m) - 1;
        const char *e = strstr(p, end_m);
        if (!e) break;
        size_t der_len = 0;
        uint8_t *der = stone_b64_decode_pem(p, (size_t)(e - p), &der_len);
        if (der && der_len > 0) {
            stone_ca_store_add(st, der, der_len);
        }
        free(der);
        p = e + sizeof(end_m) - 1;
    }
    free(buf);
    return st->count > 0;
}

static bool stone_ca_store_load_os(StoneCaStore *st, char err[256]) {
    memset(st, 0, sizeof(*st));
    const char *env_bundle = getenv("STONE_CA_BUNDLE");
    if (env_bundle && env_bundle[0] != '\0') {
        if (!stone_ca_store_load_pem_file(st, env_bundle)) {
            snprintf(err, 256, "failed to load CA bundle from STONE_CA_BUNDLE");
            return false;
        }
        return true;
    }
#ifdef _WIN32
    typedef HCERTSTORE (WINAPI *fn_open_t)(HCRYPTPROV_LEGACY, LPCSTR);
    typedef PCCERT_CONTEXT (WINAPI *fn_enum_t)(HCERTSTORE, PCCERT_CONTEXT);
    typedef BOOL (WINAPI *fn_close_t)(HCERTSTORE, DWORD);
    HMODULE crypt32 = LoadLibraryA("crypt32.dll");
    if (crypt32) {
        union { FARPROC fp; fn_open_t fn; } u_open;
        union { FARPROC fp; fn_enum_t fn; } u_enum;
        union { FARPROC fp; fn_close_t fn; } u_close;
        u_open.fp = GetProcAddress(crypt32, "CertOpenSystemStoreA");
        u_enum.fp = GetProcAddress(crypt32, "CertEnumCertificatesInStore");
        u_close.fp = GetProcAddress(crypt32, "CertCloseStore");
        if (u_open.fn && u_enum.fn && u_close.fn) {
            HCERTSTORE hs = u_open.fn(0, "ROOT");
            if (hs) {
                PCCERT_CONTEXT ctx = NULL;
                while ((ctx = u_enum.fn(hs, ctx)) != NULL) {
                    if (ctx->pbCertEncoded && ctx->cbCertEncoded > 0) {
                        stone_ca_store_add(st, ctx->pbCertEncoded, (size_t)ctx->cbCertEncoded);
                    }
                }
                u_close.fn(hs, 0);
            }
        }
        FreeLibrary(crypt32);
    }
    if (st->count > 0) return true;
    snprintf(err, 256, "failed to load Windows ROOT CA trust store");
    return false;
#else
    static const char *paths[] = {
        "/etc/ssl/certs/ca-certificates.crt",
        "/etc/pki/tls/certs/ca-bundle.crt",
        "/etc/ssl/cert.pem",
        "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem"
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        if (stone_ca_store_load_pem_file(st, paths[i])) return true;
    }
    snprintf(err, 256, "failed to load OS root CA trust store");
    return false;
#endif
}

static bool stone_dn_equal(const uint8_t *a, size_t alen, const uint8_t *b, size_t blen) {
    return alen == blen && alen > 0 && memcmp(a, b, alen) == 0;
}

static bool stone_x509_verify_chain(
    const StoneX509Cert *chain,
    size_t chain_len,
    const char *hostname,
    const StoneCaStore *trust,
    int64_t now_epoch,
    char err[256]
) {
    if (chain_len == 0) {
        snprintf(err, 256, "empty server certificate chain");
        return false;
    }
    const StoneX509Cert *leaf = &chain[0];
    if (now_epoch < leaf->not_before || now_epoch > leaf->not_after) {
        snprintf(err, 256, "leaf certificate expired or not yet valid");
        return false;
    }
    if (leaf->has_key_usage && (leaf->key_usage & STONE_X509_KU_DIGITAL_SIGNATURE) == 0U) {
        snprintf(err, 256, "leaf certificate KeyUsage lacks digitalSignature");
        return false;
    }
    if (leaf->has_eku && !leaf->eku_server_auth) {
        snprintf(err, 256, "leaf certificate ExtendedKeyUsage lacks serverAuth");
        return false;
    }
    if (!stone_x509_match_hostname(leaf, hostname)) {
        snprintf(err, 256, "certificate hostname mismatch for '%s'", hostname);
        return false;
    }

    bool visited[16];
    memset(visited, 0, sizeof(visited));
    visited[0] = true;

    const StoneX509Cert *cur = leaf;
    for (int depth = 0; depth < 10; depth++) {
        /* Step A: check if any trusted OS root CA directly issued 'cur' */
        for (size_t t = 0; t < trust->count; t++) {
            StoneX509Cert root;
            if (!stone_x509_parse(trust->certs[t].data, trust->certs[t].len, &root)) continue;
            if (!stone_dn_equal(root.subject_der, root.subject_len, cur->issuer_der, cur->issuer_len)) continue;
            if (now_epoch < root.not_before || now_epoch > root.not_after) continue;
            if (root.has_basic_constraints && !root.is_ca) continue;
            if (root.has_key_usage && (root.key_usage & STONE_X509_KU_KEY_CERT_SIGN) == 0U) continue;
            if (root.has_eku && !root.eku_server_auth) continue;
            if (root.has_pathlen && root.pathlen < depth) continue;
            if (stone_x509_verify_cert_sig(cur, &root)) {
                return true; /* Chain cryptographically anchored in trusted root CA! */
            }
        }

        /* Step B: find an intermediate certificate in server chain that issued 'cur' */
        const StoneX509Cert *next_issuer = NULL;
        size_t next_idx = 0;
        for (size_t i = 1; i < chain_len && i < 16; i++) {
            if (visited[i]) continue;
            const StoneX509Cert *cand = &chain[i];
            if (!stone_dn_equal(cand->subject_der, cand->subject_len, cur->issuer_der, cur->issuer_len)) continue;
            if (now_epoch < cand->not_before || now_epoch > cand->not_after) continue;
            if (!cand->has_basic_constraints || !cand->is_ca) continue;
            if (cand->has_key_usage && (cand->key_usage & STONE_X509_KU_KEY_CERT_SIGN) == 0U) continue;
            if (cand->has_eku && !cand->eku_server_auth) continue;
            if (cand->has_pathlen && cand->pathlen < depth) continue;
            if (stone_x509_verify_cert_sig(cur, cand)) {
                next_issuer = cand;
                next_idx = i;
                break;
            }
        }
        if (!next_issuer) {
            snprintf(err, 256, "certificate chain untrusted or invalid issuer signature at depth %d", depth);
            return false;
        }
        visited[next_idx] = true;
        cur = next_issuer;
    }
    snprintf(err, 256, "certificate chain exceeded maximum depth");
    return false;
}

/* --- 9. IETF RFC 8446 TLS 1.3 + Hybrid PQ X25519MLKEM768 Client --- */

typedef struct StoneTls13Result {
    bool ok;
    char negotiated_group[32];
    char negotiated_cipher[32];
    char verified_subject[256];
    char error[256];
    uint8_t *http_response;
    size_t http_response_len;
} StoneTls13Result;

static void stone_tls13_result_free(StoneTls13Result *res) {
    if (!res) return;
    free(res->http_response);
    res->http_response = NULL;
    res->http_response_len = 0;
}

typedef struct StoneTlsBuf {
    uint8_t *data;
    size_t len;
    size_t cap;
} StoneTlsBuf;

static bool stone_tbuf_append(StoneTlsBuf *b, const uint8_t *src, size_t n) {
    if (n == 0) return true;
    if (b->len + n > b->cap) {
        size_t ncap = (b->cap == 0) ? 4096 : b->cap;
        while (ncap < b->len + n) ncap *= 2;
        uint8_t *nb = (uint8_t *)realloc(b->data, ncap);
        if (!nb) return false;
        b->data = nb;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
    return true;
}

static bool stone_tbuf_push_u8(StoneTlsBuf *b, uint8_t v) {
    return stone_tbuf_append(b, &v, 1);
}

static bool stone_tbuf_push_u16(StoneTlsBuf *b, uint16_t v) {
    uint8_t tmp[2] = { (uint8_t)(v >> 8), (uint8_t)(v & 0xffU) };
    return stone_tbuf_append(b, tmp, 2);
}

static bool stone_tbuf_push_u24(StoneTlsBuf *b, uint32_t v) {
    uint8_t tmp[3] = { (uint8_t)((v >> 16) & 0xffU), (uint8_t)((v >> 8) & 0xffU), (uint8_t)(v & 0xffU) };
    return stone_tbuf_append(b, tmp, 3);
}

static void stone_tbuf_free(StoneTlsBuf *b) {
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static bool stone_tls_send_all(stone_sock_t fd, const uint8_t *buf, size_t len) {
    size_t sent = 0;
    int flags = 0;
#ifdef MSG_NOSIGNAL
    flags = MSG_NOSIGNAL;
#endif
    while (sent < len) {
        size_t rem = len - sent;
#ifdef _WIN32
        int chunk = (rem > 65536) ? 65536 : (int)rem;
        int w = send(fd, (const char *)(buf + sent), chunk, flags);
        if (w <= 0) return false;
        sent += (size_t)w;
#else
        ssize_t w = send(fd, buf + sent, rem, flags);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return false;
        sent += (size_t)w;
#endif
    }
    return true;
}

static int stone_tls_recv_exact(stone_sock_t fd, uint8_t *buf, size_t len) {
    /* returns 1 on full read, 0 on clean EOF at byte 0, -1 on error/truncated EOF */
    size_t got = 0;
    while (got < len) {
        size_t rem = len - got;
#ifdef _WIN32
        int chunk = (rem > 65536) ? 65536 : (int)rem;
        int r = recv(fd, (char *)(buf + got), chunk, 0);
        if (r == 0) return (got == 0) ? 0 : -1;
        if (r < 0) return -1;
        got += (size_t)r;
#else
        ssize_t r = recv(fd, buf + got, rem, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r == 0) return (got == 0) ? 0 : -1;
        if (r < 0) return -1;
        got += (size_t)r;
#endif
    }
    return 1;
}

static void stone_tls_make_nonce(const uint8_t iv[12], uint64_t seq, uint8_t nonce[12]) {
    memcpy(nonce, iv, 12);
    for (int i = 0; i < 8; i++) {
        nonce[11 - i] ^= (uint8_t)((seq >> (i * 8)) & 0xffULL);
    }
}

static bool stone_tls_send_encrypted_record(
    stone_sock_t fd,
    size_t key_len,
    const uint8_t *key,
    const uint8_t iv[12],
    uint64_t *seq,
    uint8_t inner_type,
    const uint8_t *pt,
    size_t pt_len
) {
    if (pt_len > 16384) return false;
    if (*seq == UINT64_MAX) return false;
    size_t inner_len = pt_len + 1;
    size_t rec_payload = inner_len + 16;
    uint8_t *plain = (uint8_t *)malloc(inner_len);
    uint8_t *rec = (uint8_t *)malloc(5 + rec_payload);
    if (!plain || !rec) { free(plain); free(rec); return false; }

    if (pt_len > 0) memcpy(plain, pt, pt_len);
    plain[pt_len] = inner_type;

    rec[0] = 0x17;
    rec[1] = 0x03;
    rec[2] = 0x03;
    rec[3] = (uint8_t)((rec_payload >> 8) & 0xffU);
    rec[4] = (uint8_t)(rec_payload & 0xffU);

    uint8_t nonce[12];
    stone_tls_make_nonce(iv, *seq, nonce);
    (*seq)++;

    if (key_len == 32) {
        stone_aes256_gcm_encrypt_raw(key, nonce, 12, rec, 5, plain, inner_len, rec + 5, rec + 5 + inner_len);
    } else {
        stone_aes128_gcm_encrypt_raw(key, nonce, 12, rec, 5, plain, inner_len, rec + 5, rec + 5 + inner_len);
    }
    bool ok = stone_tls_send_all(fd, rec, 5 + rec_payload);
    stone_secure_zero(plain, inner_len);
    free(plain);
    free(rec);
    return ok;
}

static int stone_tls_recv_record(
    stone_sock_t fd,
    uint8_t hdr[5],
    uint8_t *payload,
    size_t max_payload,
    size_t *out_len
) {
    int r = stone_tls_recv_exact(fd, hdr, 5);
    if (r <= 0) return r;
    size_t rlen = ((size_t)hdr[3] << 8) | (size_t)hdr[4];
    if (rlen > max_payload) return -1;
    if (rlen > 0 && stone_tls_recv_exact(fd, payload, rlen) != 1) return -1;
    *out_len = rlen;
    return 1;
}

static int stone_tls_recv_decrypted_record(
    stone_sock_t fd,
    size_t key_len,
    const uint8_t *key,
    const uint8_t iv[12],
    uint64_t *seq,
    uint8_t *inner_type_out,
    uint8_t *pt_out,
    size_t *pt_len_out,
    char err[256]
) {
    uint8_t hdr[5];
    uint8_t raw[16640];
    int ccs_count = 0;
    for (;;) {
        size_t rlen = 0;
        int rc = stone_tls_recv_record(fd, hdr, raw, sizeof(raw), &rlen);
        if (rc == 0) return 0; /* clean EOF */
        if (rc < 0) {
            snprintf(err, 256, "failed to read encrypted TLS record");
            return -1;
        }
        if (hdr[0] == 0x14) { /* ignore middlebox ChangeCipherSpec */
            if (rlen != 1 || raw[0] != 0x01) {
                snprintf(err, 256, "malformed ChangeCipherSpec record");
                return -1;
            }
            if (++ccs_count > 16) {
                snprintf(err, 256, "too many consecutive ChangeCipherSpec records");
                return -1;
            }
            continue;
        }
        if (hdr[0] == 0x15 && rlen >= 2) {
            snprintf(err, 256, "peer sent plaintext TLS alert (level=%u, desc=%u)", raw[0], raw[1]);
            return -1;
        }
        if (hdr[0] != 0x17 || rlen < 17) {
            snprintf(err, 256, "unexpected TLS record type 0x%02x (len=%zu)", hdr[0], rlen);
            return -1;
        }
        if (*seq == UINT64_MAX) {
            snprintf(err, 256, "TLS 1.3 receive sequence number overflow");
            return -1;
        }
        size_t ct_len = rlen - 16;
        uint8_t nonce[12];
        stone_tls_make_nonce(iv, *seq, nonce);
        (*seq)++;
        bool dec_ok = (key_len == 32)
            ? stone_aes256_gcm_decrypt_raw(key, nonce, 12, hdr, 5, raw, ct_len, raw + ct_len, pt_out)
            : stone_aes128_gcm_decrypt_raw(key, nonce, 12, hdr, 5, raw, ct_len, raw + ct_len, pt_out);
        if (!dec_ok) {
            snprintf(err, 256, "TLS 1.3 AES-GCM record authentication failed");
            return -1;
        }
        /* Strip zero padding to locate inner content type */
        while (ct_len > 0 && pt_out[ct_len - 1] == 0x00) ct_len--;
        if (ct_len == 0) {
            snprintf(err, 256, "empty TLSInnerPlaintext");
            return -1;
        }
        size_t inner_pt_len = ct_len - 1;
        if (inner_pt_len > 16384) {
            snprintf(err, 256, "TLSInnerPlaintext exceeds 16384 bytes");
            return -1;
        }
        *inner_type_out = pt_out[inner_pt_len];
        *pt_len_out = inner_pt_len;
        return 1;
    }
}

static bool stone_tls_valid_http_token(const char *s, size_t max_len) {
    if (!s || s[0] == '\0') return false;
    size_t len = 0;
    for (; s[len] != '\0'; len++) {
        unsigned char c = (unsigned char)s[len];
        if (c <= 0x20U || c >= 0x7fU) return false;
        if (len >= max_len) return false;
    }
    return len > 0 && len <= max_len;
}

static bool stone_tls_build_client_hello(
    StoneTlsBuf *ch_msg,
    const uint8_t random[32],
    const uint8_t session_id[32],
    const char *sni_host,
    const uint8_t mlkem_ek[1184],
    const uint8_t x25519_pk[32],
    uint16_t only_group,         /* 0 = send BOTH 0x11EC and 0x001D; else send only requested group */
    const uint8_t *cookie,
    size_t cookie_len
) {
    StoneTlsBuf exts = {0};

    /* 1. server_name (0x0000) */
    if (sni_host && sni_host[0] != '\0') {
        if (!stone_tls_valid_http_token(sni_host, 255)) {
            stone_tbuf_free(&exts); return false;
        }
        if (!stone_tls_is_ip_literal(sni_host)) {
            size_t hlen = strlen(sni_host);
            if (!stone_tbuf_push_u16(&exts, 0x0000)
                || !stone_tbuf_push_u16(&exts, (uint16_t)(hlen + 5))
                || !stone_tbuf_push_u16(&exts, (uint16_t)(hlen + 3))
                || !stone_tbuf_push_u8(&exts, 0x00)
                || !stone_tbuf_push_u16(&exts, (uint16_t)hlen)
                || !stone_tbuf_append(&exts, (const uint8_t *)sni_host, hlen)) {
                stone_tbuf_free(&exts); return false;
            }
        }
    }

    /* 2. supported_versions (0x002b): TLS 1.3 (0x0304) */
    {
        static const uint8_t sv[] = { 0x00, 0x2b, 0x00, 0x03, 0x02, 0x03, 0x04 };
        if (!stone_tbuf_append(&exts, sv, sizeof(sv))) { stone_tbuf_free(&exts); return false; }
    }

    /* 3. supported_groups (0x000a): X25519MLKEM768 (0x11EC), X25519 (0x001D) */
    {
        static const uint8_t sg[] = { 0x00, 0x0a, 0x00, 0x06, 0x00, 0x04, 0x11, 0xec, 0x00, 0x1d };
        if (!stone_tbuf_append(&exts, sg, sizeof(sg))) { stone_tbuf_free(&exts); return false; }
    }

    /* 4. signature_algorithms (0x000d) — TLS 1.3 CertificateVerify only (RFC 8446 §4.4.3 forbids PKCS#1 v1.5) */
    {
        static const uint8_t sa[] = {
            0x00, 0x0d, 0x00, 0x0c, 0x00, 0x0a,
            0x04, 0x03, /* ecdsa_secp256r1_sha256 */
            0x05, 0x03, /* ecdsa_secp384r1_sha384 */
            0x08, 0x04, /* rsa_pss_rsae_sha256 */
            0x08, 0x05, /* rsa_pss_rsae_sha384 */
            0x08, 0x06  /* rsa_pss_rsae_sha512 */
        };
        if (!stone_tbuf_append(&exts, sa, sizeof(sa))) { stone_tbuf_free(&exts); return false; }
    }

    /* 4b. signature_algorithms_cert (0x0032) — X.509 certificate chain verification (RFC 8446 §4.2.3) */
    {
        static const uint8_t sac[] = {
            0x00, 0x32, 0x00, 0x12, 0x00, 0x10,
            0x04, 0x03, /* ecdsa_secp256r1_sha256 */
            0x05, 0x03, /* ecdsa_secp384r1_sha384 */
            0x08, 0x04, /* rsa_pss_rsae_sha256 */
            0x08, 0x05, /* rsa_pss_rsae_sha384 */
            0x08, 0x06, /* rsa_pss_rsae_sha512 */
            0x04, 0x01, /* rsa_pkcs1_sha256 */
            0x05, 0x01, /* rsa_pkcs1_sha384 */
            0x06, 0x01  /* rsa_pkcs1_sha512 */
        };
        if (!stone_tbuf_append(&exts, sac, sizeof(sac))) { stone_tbuf_free(&exts); return false; }
    }

    /* 5. application_layer_protocol_negotiation (0x0010): http/1.1 */
    {
        static const uint8_t alpn[] = {
            0x00, 0x10, 0x00, 0x0b, 0x00, 0x09, 0x08,
            'h','t','t','p','/','1','.','1'
        };
        if (!stone_tbuf_append(&exts, alpn, sizeof(alpn))) { stone_tbuf_free(&exts); return false; }
    }

    /* 6. optional cookie (0x002c) for HelloRetryRequest */
    if (cookie_len > 0) {
        if (!cookie || cookie_len > 65533) {
            stone_tbuf_free(&exts); return false;
        }
        if (!stone_tbuf_push_u16(&exts, 0x002c)
            || !stone_tbuf_push_u16(&exts, (uint16_t)(cookie_len + 2))
            || !stone_tbuf_push_u16(&exts, (uint16_t)cookie_len)
            || !stone_tbuf_append(&exts, cookie, cookie_len)) {
            stone_tbuf_free(&exts); return false;
        }
    }

    /* 7. key_share (0x0033): X25519MLKEM768 (ML-KEM-768 ek[1184] || X25519 pk[32]) + X25519 */
    {
        StoneTlsBuf ks = {0};
        if (only_group == 0 || only_group == 0x11ec) {
            if (!stone_tbuf_push_u16(&ks, 0x11ec)
                || !stone_tbuf_push_u16(&ks, 1216)
                || !stone_tbuf_append(&ks, mlkem_ek, 1184)
                || !stone_tbuf_append(&ks, x25519_pk, 32)) {
                stone_tbuf_free(&ks); stone_tbuf_free(&exts); return false;
            }
        }
        if (only_group == 0 || only_group == 0x001d) {
            if (!stone_tbuf_push_u16(&ks, 0x001d)
                || !stone_tbuf_push_u16(&ks, 32)
                || !stone_tbuf_append(&ks, x25519_pk, 32)) {
                stone_tbuf_free(&ks); stone_tbuf_free(&exts); return false;
            }
        }
        if (ks.len == 0 || ks.len > 65533
            || !stone_tbuf_push_u16(&exts, 0x0033)
            || !stone_tbuf_push_u16(&exts, (uint16_t)(ks.len + 2))
            || !stone_tbuf_push_u16(&exts, (uint16_t)ks.len)
            || !stone_tbuf_append(&exts, ks.data, ks.len)) {
            stone_tbuf_free(&ks); stone_tbuf_free(&exts); return false;
        }
        stone_tbuf_free(&ks);
    }

    if (exts.len > 65535) {
        stone_tbuf_free(&exts);
        return false;
    }

    StoneTlsBuf body = {0};
    static const uint8_t suites[] = { 0x00, 0x04, 0x13, 0x02, 0x13, 0x01 };
    static const uint8_t comp[]   = { 0x01, 0x00 };
    bool ok = stone_tbuf_push_u16(&body, 0x0303)
           && stone_tbuf_append(&body, random, 32)
           && stone_tbuf_push_u8(&body, 32)
           && stone_tbuf_append(&body, session_id, 32)
           && stone_tbuf_append(&body, suites, sizeof(suites))
           && stone_tbuf_append(&body, comp, sizeof(comp))
           && stone_tbuf_push_u16(&body, (uint16_t)exts.len)
           && stone_tbuf_append(&body, exts.data, exts.len);
    stone_tbuf_free(&exts);
    if (!ok || body.len > 0xffffffU) { stone_tbuf_free(&body); return false; }

    ok = stone_tbuf_push_u8(ch_msg, 0x01)
      && stone_tbuf_push_u24(ch_msg, (uint32_t)body.len)
      && stone_tbuf_append(ch_msg, body.data, body.len);
    stone_tbuf_free(&body);
    return ok;
}

static bool stone_tls_send_plaintext_handshake(stone_sock_t fd, const uint8_t *msg, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        size_t chunk = len - pos;
        if (chunk > 16384) chunk = 16384;
        uint8_t hdr[5] = {
            0x16, 0x03, 0x01,
            (uint8_t)((chunk >> 8) & 0xffU),
            (uint8_t)(chunk & 0xffU)
        };
        if (!stone_tls_send_all(fd, hdr, 5) || !stone_tls_send_all(fd, msg + pos, chunk)) return false;
        pos += chunk;
    }
    return true;
}

static bool stone_tls_read_plaintext_hs_msg(
    stone_sock_t fd,
    StoneTlsBuf *hs_buf,
    uint8_t *msg_type_out,
    uint8_t **msg_out,
    size_t *msg_len_out,
    char err[256]
) {
    uint8_t hdr[5];
    uint8_t raw[16640];
    int ccs_count = 0;
    for (;;) {
        if (hs_buf->len >= 4) {
            size_t body_len = ((size_t)hs_buf->data[1] << 16) | ((size_t)hs_buf->data[2] << 8) | (size_t)hs_buf->data[3];
            size_t total = 4 + body_len;
            if (total > 262144) { snprintf(err, 256, "handshake message too large"); return false; }
            if (hs_buf->len >= total) {
                uint8_t *m = (uint8_t *)malloc(total);
                if (!m) { snprintf(err, 256, "out of memory"); return false; }
                memcpy(m, hs_buf->data, total);
                size_t rem = hs_buf->len - total;
                if (rem > 0) memmove(hs_buf->data, hs_buf->data + total, rem);
                hs_buf->len = rem;
                *msg_type_out = m[0];
                *msg_out = m;
                *msg_len_out = total;
                return true;
            }
        }
        size_t rlen = 0;
        int rc = stone_tls_recv_record(fd, hdr, raw, sizeof(raw), &rlen);
        if (rc <= 0) { snprintf(err, 256, "connection closed during ServerHello"); return false; }
        if (hdr[0] == 0x14) {
            if (rlen != 1 || raw[0] != 0x01) {
                snprintf(err, 256, "malformed plaintext ChangeCipherSpec record");
                return false;
            }
            if (++ccs_count > 16) {
                snprintf(err, 256, "too many consecutive ChangeCipherSpec records");
                return false;
            }
            continue;
        }
        if (hdr[0] == 0x15 && rlen >= 2) {
            snprintf(err, 256, "peer sent TLS alert (level=%u, desc=%u)", raw[0], raw[1]);
            return false;
        }
        if (hdr[0] != 0x16) {
            snprintf(err, 256, "expected handshake record 0x16, got 0x%02x", hdr[0]);
            return false;
        }
        if (rlen == 0 || rlen > 16384) {
            snprintf(err, 256, "invalid plaintext handshake record length %zu", rlen);
            return false;
        }
        ccs_count = 0;
        if (!stone_tbuf_append(hs_buf, raw, rlen)) { snprintf(err, 256, "out of memory"); return false; }
    }
}

static bool stone_tls_read_encrypted_hs_msg(
    stone_sock_t fd,
    size_t key_len,
    const uint8_t *key,
    const uint8_t iv[12],
    uint64_t *seq,
    StoneTlsBuf *hs_buf,
    uint8_t *msg_type_out,
    uint8_t **msg_out,
    size_t *msg_len_out,
    char err[256]
) {
    uint8_t pt[16640];
    for (;;) {
        if (hs_buf->len >= 4) {
            size_t body_len = ((size_t)hs_buf->data[1] << 16) | ((size_t)hs_buf->data[2] << 8) | (size_t)hs_buf->data[3];
            size_t total = 4 + body_len;
            if (total > 262144) { snprintf(err, 256, "encrypted handshake message too large"); return false; }
            if (hs_buf->len >= total) {
                uint8_t *m = (uint8_t *)malloc(total);
                if (!m) { snprintf(err, 256, "out of memory"); return false; }
                memcpy(m, hs_buf->data, total);
                size_t rem = hs_buf->len - total;
                if (rem > 0) memmove(hs_buf->data, hs_buf->data + total, rem);
                hs_buf->len = rem;
                *msg_type_out = m[0];
                *msg_out = m;
                *msg_len_out = total;
                return true;
            }
        }
        uint8_t itype = 0;
        size_t plen = 0;
        int rc = stone_tls_recv_decrypted_record(fd, key_len, key, iv, seq, &itype, pt, &plen, err);
        if (rc <= 0) return false;
        if (itype == 0x15 && plen >= 2) {
            snprintf(err, 256, "peer sent encrypted TLS alert (level=%u, desc=%u)", pt[0], pt[1]);
            return false;
        }
        if (itype != 0x16) {
            snprintf(err, 256, "expected encrypted handshake 0x16, got 0x%02x", itype);
            return false;
        }
        if (plen == 0) {
            snprintf(err, 256, "zero-length encrypted handshake record");
            return false;
        }
        if (!stone_tbuf_append(hs_buf, pt, plen)) { snprintf(err, 256, "out of memory"); return false; }
    }
}

static bool stone_tls_verify_cert_verify(
    const StoneX509Cert *leaf,
    uint16_t scheme,
    const uint8_t *sig, size_t sig_len,
    const uint8_t *tr_hash, size_t tr_hash_len
) {
    static const char ctx_str[] = "TLS 1.3, server CertificateVerify";
    uint8_t content[64 + 33 + 1 + 64];
    memset(content, 0x20, 64);
    memcpy(content + 64, ctx_str, 33);
    content[97] = 0x00;
    memcpy(content + 98, tr_hash, tr_hash_len);
    size_t content_len = 98 + tr_hash_len;

    uint8_t digest[64];
    switch (scheme) {
        case 0x0403: /* ecdsa_secp256r1_sha256 */
            if (leaf->pk_type != STONE_X509_PK_EC_P256) return false;
            stone_sha256_raw(content, content_len, digest);
            return stone_ecdsa_verify_der(false, leaf->ec_pub, leaf->ec_pub_len, digest, 32, sig, sig_len);
        case 0x0503: /* ecdsa_secp384r1_sha384 */
            if (leaf->pk_type != STONE_X509_PK_EC_P384) return false;
            stone_sha384_raw(content, content_len, digest);
            return stone_ecdsa_verify_der(true, leaf->ec_pub, leaf->ec_pub_len, digest, 48, sig, sig_len);
        case 0x0804: /* rsa_pss_rsae_sha256 */
            if (leaf->pk_type != STONE_X509_PK_RSA) return false;
            stone_sha256_raw(content, content_len, digest);
            return stone_rsa_verify_pss(leaf->rsa_n, leaf->rsa_n_len, leaf->rsa_e, leaf->rsa_e_len, 32, 32, digest, sig, sig_len);
        case 0x0805: /* rsa_pss_rsae_sha384 */
            if (leaf->pk_type != STONE_X509_PK_RSA) return false;
            stone_sha384_raw(content, content_len, digest);
            return stone_rsa_verify_pss(leaf->rsa_n, leaf->rsa_n_len, leaf->rsa_e, leaf->rsa_e_len, 48, 48, digest, sig, sig_len);
        case 0x0806: /* rsa_pss_rsae_sha512 */
            if (leaf->pk_type != STONE_X509_PK_RSA) return false;
            stone_tls_sha512_raw(content, content_len, digest);
            return stone_rsa_verify_pss(leaf->rsa_n, leaf->rsa_n_len, leaf->rsa_e, leaf->rsa_e_len, 64, 64, digest, sig, sig_len);
        /* RFC 8446 Section 4.4.3 explicitly forbids rsa_pkcs1_sha* (0x0401/0x0501/0x0601) in CertificateVerify */
        default:
            return false;
    }
}

static bool stone_tls13_https_get_ex(
    const char *tcp_host,
    int port,
    const char *sni_host,
    const char *path,
    StoneTls13Result *out
) {
    static const uint8_t hrr_random[32] = {
        0xcf,0x21,0xad,0x74,0xe5,0x9a,0x61,0x11,0xbe,0x1d,0x8c,0x02,0x1e,0x65,0xb8,0x91,
        0xc2,0xa2,0x11,0x16,0x7a,0xbb,0x8c,0x5e,0x07,0x9e,0x09,0xe2,0xc8,0xa8,0x33,0x9c
    };

    memset(out, 0, sizeof(*out));
    if (!tcp_host || !sni_host || !path || port <= 0 || port > 65535
        || !stone_tls_valid_http_token(sni_host, 255)
        || !stone_tls_valid_http_token(path, 1536)) {
        snprintf(out->error, sizeof(out->error), "invalid TLS or HTTP request parameters");
        return false;
    }

    StoneCaStore trust = {0};
    if (!stone_ca_store_load_os(&trust, out->error)) {
        return false;
    }

    /* TCP Connect */
    stone_net_init();
    stone_sock_t fd = STONE_INVALID_SOCK;
    char port_s[16];
    snprintf(port_s, sizeof(port_s), "%d", port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(tcp_host, port_s, &hints, &res) != 0 || !res) {
        stone_ca_store_free(&trust);
        snprintf(out->error, sizeof(out->error), "DNS resolution failed for '%s'", tcp_host);
        return false;
    }
    for (struct addrinfo *ai = res; ai != NULL; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd == STONE_INVALID_SOCK) continue;
#ifdef _WIN32
        DWORD tv = 15000;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));
#else
        struct timeval tv;
        tv.tv_sec = 15;
        tv.tv_usec = 0;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
        if (connect(fd, ai->ai_addr, (socklen_t)ai->ai_addrlen) == 0) break;
        stone_close_socket(fd);
        fd = STONE_INVALID_SOCK;
    }
    freeaddrinfo(res);
    if (fd == STONE_INVALID_SOCK) {
        stone_ca_store_free(&trust);
        snprintf(out->error, sizeof(out->error), "TCP connect failed to %s:%d", tcp_host, port);
        return false;
    }

    /* Ephemeral hybrid keys: ML-KEM-768 + X25519 */
    uint8_t mlkem_d[32], mlkem_z[32], mlkem_ek[1184], mlkem_dk[2400];
    uint8_t x_sk[32], x_pk[32], client_rand[32], session_id[32];
    uint8_t shared_secret[64];
    size_t ss_len = 0;
    uint8_t early_secret[48], derived_secret[48], hs_secret[48], master_secret[48];
    uint8_t c_hs_secret[48], s_hs_secret[48], c_ap_secret[48], s_ap_secret[48];
    uint8_t c_hs_key[32], c_hs_iv[12], s_hs_key[32], s_hs_iv[12];
    uint8_t c_ap_key[32], c_ap_iv[12], s_ap_key[32], s_ap_iv[12];
    uint8_t *cert_msg_buf = NULL;
    StoneTlsBuf transcript = {0};
    StoneTlsBuf hs_plain = {0};
    StoneTlsBuf hs_enc = {0};
    StoneTlsBuf post_hs = {0};
    StoneTlsBuf http_resp = {0};

    if (!stone_csprng_fill(mlkem_d, 32) || !stone_csprng_fill(mlkem_z, 32)
        || !stone_csprng_fill(x_sk, 32) || !stone_csprng_fill(client_rand, 32)
        || !stone_csprng_fill(session_id, 32)) {
        snprintf(out->error, sizeof(out->error), "OS CSPRNG failed");
        goto cleanup;
    }
    stone_mlkem768_keygen_raw(mlkem_d, mlkem_z, mlkem_ek, mlkem_dk);
    stone_x25519_public_key(x_pk, x_sk);

    /* Send ClientHello1 */
    {
        StoneTlsBuf ch1 = {0};
        if (!stone_tls_build_client_hello(&ch1, client_rand, session_id, sni_host, mlkem_ek, x_pk, 0, NULL, 0)
            || !stone_tbuf_append(&transcript, ch1.data, ch1.len)
            || !stone_tls_send_plaintext_handshake(fd, ch1.data, ch1.len)) {
            stone_tbuf_free(&ch1);
            snprintf(out->error, sizeof(out->error), "failed to send ClientHello");
            goto cleanup;
        }
        stone_tbuf_free(&ch1);
    }

    /* Read ServerHello (with optional single HelloRetryRequest) */
    uint16_t cipher_suite = 0;
    uint16_t selected_group = 0;
    uint16_t hrr_cipher_suite = 0;
    uint16_t hrr_req_group = 0;
    size_t hash_len = 0, key_len = 0;
    bool did_hrr = false;

    for (;;) {
        uint8_t mtype = 0;
        uint8_t *sh = NULL;
        size_t sh_len = 0;
        if (!stone_tls_read_plaintext_hs_msg(fd, &hs_plain, &mtype, &sh, &sh_len, out->error)) goto cleanup;
        if (mtype != 0x02 || sh_len < 4 + 2 + 32 + 1 + 2 + 1 + 2) {
            free(sh);
            snprintf(out->error, sizeof(out->error), "expected ServerHello (0x02), got 0x%02x", mtype);
            goto cleanup;
        }
        const uint8_t *p = sh + 4;
        size_t rem = sh_len - 4;
        if (p[0] != 0x03 || p[1] != 0x03) { free(sh); snprintf(out->error, sizeof(out->error), "bad ServerHello legacy_version"); goto cleanup; }
        bool is_hrr = (memcmp(p + 2, hrr_random, 32) == 0);
        p += 34; rem -= 34;
        uint8_t sid_len = p[0];
        if (rem < (size_t)sid_len + 6 || sid_len != 32 || memcmp(p + 1, session_id, 32) != 0) {
            free(sh); snprintf(out->error, sizeof(out->error), "ServerHello session_id mismatch"); goto cleanup;
        }
        p += 1 + sid_len; rem -= 1 + sid_len;
        cipher_suite = (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
        if (p[2] != 0x00) { free(sh); snprintf(out->error, sizeof(out->error), "non-zero compression method"); goto cleanup; }
        p += 3; rem -= 3;
        if (cipher_suite == 0x1302) { hash_len = 48; key_len = 32; }
        else if (cipher_suite == 0x1301) { hash_len = 32; key_len = 16; }
        else { free(sh); snprintf(out->error, sizeof(out->error), "unsupported cipher suite 0x%04x", cipher_suite); goto cleanup; }

        if (!is_hrr && did_hrr && cipher_suite != hrr_cipher_suite) {
            free(sh);
            snprintf(out->error, sizeof(out->error), "ServerHello changed cipher suite after HRR");
            goto cleanup;
        }

        size_t ext_total = ((size_t)p[0] << 8) | p[1];
        p += 2; rem -= 2;
        if (ext_total != rem) { free(sh); snprintf(out->error, sizeof(out->error), "ServerHello extension length mismatch"); goto cleanup; }

        bool saw_tls13 = false;
        const uint8_t *ks_data = NULL; size_t ks_len = 0;
        const uint8_t *cookie = NULL; size_t cookie_len = 0;
        while (rem >= 4) {
            uint16_t et = (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
            size_t el = ((size_t)p[2] << 8) | p[3];
            p += 4; rem -= 4;
            if (el > rem) { free(sh); snprintf(out->error, sizeof(out->error), "truncated ServerHello extension"); goto cleanup; }
            if (et == 0x002b && el == 2 && p[0] == 0x03 && p[1] == 0x04) saw_tls13 = true;
            else if (et == 0x0033) { ks_data = p; ks_len = el; }
            else if (et == 0x002c) {
                if (!is_hrr || el < 3) {
                    free(sh); snprintf(out->error, sizeof(out->error), "invalid cookie extension"); goto cleanup;
                }
                size_t cl = ((size_t)p[0] << 8) | p[1];
                if (cl == 0 || cl > 65533 || cl + 2 != el) {
                    free(sh); snprintf(out->error, sizeof(out->error), "malformed HRR cookie length"); goto cleanup;
                }
                cookie = p + 2; cookie_len = cl;
            }
            p += el; rem -= el;
        }
        if (rem != 0) {
            free(sh);
            snprintf(out->error, sizeof(out->error), "trailing bytes in ServerHello extensions");
            goto cleanup;
        }
        if (!saw_tls13 || !ks_data) {
            free(sh);
            snprintf(out->error, sizeof(out->error), "ServerHello missing TLS 1.3 supported_versions or key_share");
            goto cleanup;
        }

        if (is_hrr) {
            if (did_hrr || ks_len != 2 || hs_plain.len != 0) {
                free(sh);
                snprintf(out->error, sizeof(out->error), "unexpected or malformed HelloRetryRequest");
                goto cleanup;
            }
            did_hrr = true;
            uint16_t req_group = (uint16_t)(((uint16_t)ks_data[0] << 8) | ks_data[1]);
            if (req_group != 0x11ec && req_group != 0x001d) {
                free(sh);
                snprintf(out->error, sizeof(out->error), "HRR requested unsupported group 0x%04x", req_group);
                goto cleanup;
            }
            hrr_cipher_suite = cipher_suite;
            hrr_req_group = req_group;
            /* RFC 8446 Section 4.4.1 synthetic message_hash */
            uint8_t ch1_hash[48];
            stone_tls_hash(hash_len, transcript.data, transcript.len, ch1_hash);
            transcript.len = 0;
            uint8_t mh_hdr[4] = { 0xfe, 0x00, 0x00, (uint8_t)hash_len };
            if (!stone_tbuf_append(&transcript, mh_hdr, 4)
                || !stone_tbuf_append(&transcript, ch1_hash, hash_len)
                || !stone_tbuf_append(&transcript, sh, sh_len)) {
                free(sh); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup;
            }
            /* Keep sh alive until stone_tls_build_client_hello finishes copying HRR cookie! */
            StoneTlsBuf ch2 = {0};
            bool ch2_built = stone_tls_build_client_hello(&ch2, client_rand, session_id, sni_host, mlkem_ek, x_pk, req_group, cookie, cookie_len);
            free(sh);
            sh = NULL;
            if (!ch2_built
                || !stone_tbuf_append(&transcript, ch2.data, ch2.len)
                || !stone_tls_send_plaintext_handshake(fd, ch2.data, ch2.len)) {
                stone_tbuf_free(&ch2);
                snprintf(out->error, sizeof(out->error), "failed to send ClientHello2 after HRR");
                goto cleanup;
            }
            stone_tbuf_free(&ch2);
            continue;
        }

        /* Normal ServerHello key_share */
        if (ks_len < 4) { free(sh); snprintf(out->error, sizeof(out->error), "truncated ServerHello key_share"); goto cleanup; }
        selected_group = (uint16_t)(((uint16_t)ks_data[0] << 8) | ks_data[1]);
        if (did_hrr && selected_group != hrr_req_group) {
            free(sh);
            snprintf(out->error, sizeof(out->error), "ServerHello changed key_share group after HRR");
            goto cleanup;
        }
        size_t kex_len = ((size_t)ks_data[2] << 8) | ks_data[3];
        if (kex_len + 4 != ks_len) { free(sh); snprintf(out->error, sizeof(out->error), "bad key_share length"); goto cleanup; }
        const uint8_t *kex = ks_data + 4;

        if (selected_group == 0x11ec) {
            /* draft-ietf-tls-ecdhe-mlkem: server key_exchange = ML-KEM-768 ct[1088] || X25519 pk[32] */
            if (kex_len != 1120) { free(sh); snprintf(out->error, sizeof(out->error), "X25519MLKEM768 server share must be 1120 bytes"); goto cleanup; }
            if (!stone_mlkem768_decaps_raw(mlkem_dk, kex, shared_secret)) {
                free(sh); snprintf(out->error, sizeof(out->error), "ML-KEM-768 decapsulation failed"); goto cleanup;
            }
            stone_x25519(shared_secret + 32, x_sk, kex + 1088);
            if (stone_bytes_all_zero(shared_secret + 32, 32)) {
                free(sh); snprintf(out->error, sizeof(out->error), "X25519 produced all-zero shared secret"); goto cleanup;
            }
            ss_len = 64;
            snprintf(out->negotiated_group, sizeof(out->negotiated_group), "X25519MLKEM768");
        } else if (selected_group == 0x001d) {
            if (kex_len != 32) { free(sh); snprintf(out->error, sizeof(out->error), "X25519 server share must be 32 bytes"); goto cleanup; }
            stone_x25519(shared_secret, x_sk, kex);
            if (stone_bytes_all_zero(shared_secret, 32)) {
                free(sh); snprintf(out->error, sizeof(out->error), "X25519 produced all-zero shared secret"); goto cleanup;
            }
            ss_len = 32;
            snprintf(out->negotiated_group, sizeof(out->negotiated_group), "X25519");
        } else {
            free(sh);
            snprintf(out->error, sizeof(out->error), "unsupported ServerHello group 0x%04x", selected_group);
            goto cleanup;
        }

        if (!stone_tbuf_append(&transcript, sh, sh_len)) { free(sh); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }
        free(sh);
        if (hs_plain.len != 0) {
            snprintf(out->error, sizeof(out->error), "trailing plaintext handshake bytes across key transition");
            goto cleanup;
        }
        break;
    }

    snprintf(out->negotiated_cipher, sizeof(out->negotiated_cipher), "%s",
             (cipher_suite == 0x1302) ? "TLS_AES_256_GCM_SHA384" : "TLS_AES_128_GCM_SHA256");

    /* RFC 8446 Section 7.1 Handshake Key Schedule */
    uint8_t empty_hash[48], zeros[48], tr_sh[48];
    memset(zeros, 0, sizeof(zeros));
    stone_tls_hash(hash_len, (const uint8_t *)"", 0, empty_hash);
    stone_tls_hash(hash_len, transcript.data, transcript.len, tr_sh);

    if (!stone_tls_hkdf_extract(hash_len, zeros, hash_len, zeros, hash_len, early_secret)
        || !stone_tls_derive_secret(hash_len, early_secret, "derived", empty_hash, derived_secret)
        || !stone_tls_hkdf_extract(hash_len, derived_secret, hash_len, shared_secret, ss_len, hs_secret)
        || !stone_tls_derive_secret(hash_len, hs_secret, "c hs traffic", tr_sh, c_hs_secret)
        || !stone_tls_derive_secret(hash_len, hs_secret, "s hs traffic", tr_sh, s_hs_secret)
        || !stone_tls_hkdf_expand_label(hash_len, s_hs_secret, "key", NULL, 0, s_hs_key, key_len)
        || !stone_tls_hkdf_expand_label(hash_len, s_hs_secret, "iv", NULL, 0, s_hs_iv, 12)
        || !stone_tls_hkdf_expand_label(hash_len, c_hs_secret, "key", NULL, 0, c_hs_key, key_len)
        || !stone_tls_hkdf_expand_label(hash_len, c_hs_secret, "iv", NULL, 0, c_hs_iv, 12)) {
        snprintf(out->error, sizeof(out->error), "TLS 1.3 handshake key derivation failed");
        goto cleanup;
    }

    /* Encrypted server handshake messages: EncryptedExtensions -> [CertReq] -> Certificate -> CertificateVerify -> Finished */
    uint64_t s_seq = 0, c_seq = 0;
    bool got_ee = false, got_cert = false, got_cv = false, got_fin = false;
    bool server_requested_client_cert = false;
    uint8_t cert_req_ctx[255];
    uint8_t cert_req_ctx_len = 0;
    StoneX509Cert leaf_cert;
    memset(&leaf_cert, 0, sizeof(leaf_cert));

    while (!got_fin) {
        uint8_t mtype = 0;
        uint8_t *msg = NULL;
        size_t mlen = 0;
        if (!stone_tls_read_encrypted_hs_msg(fd, key_len, s_hs_key, s_hs_iv, &s_seq, &hs_enc, &mtype, &msg, &mlen, out->error)) {
            goto cleanup;
        }
        if (mtype == 0x08 && !got_ee) {
            /* EncryptedExtensions */
            got_ee = true;
            if (!stone_tbuf_append(&transcript, msg, mlen)) { free(msg); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }
            free(msg);
        } else if (mtype == 0x0d && got_ee && !got_cert && !server_requested_client_cert) {
            /* Optional CertificateRequest (at most once; echo context in empty Certificate per RFC 8446 §4.4.2) */
            if (mlen < 4 + 1 + 2) { free(msg); snprintf(out->error, sizeof(out->error), "truncated CertificateRequest"); goto cleanup; }
            uint8_t ctx_len = msg[4];
            if (4 + 1 + (size_t)ctx_len + 2 > mlen) { free(msg); snprintf(out->error, sizeof(out->error), "malformed CertificateRequest context"); goto cleanup; }
            size_t cr_ext_len = ((size_t)msg[5 + ctx_len] << 8) | msg[6 + ctx_len];
            if (4 + 1 + (size_t)ctx_len + 2 + cr_ext_len != mlen) { free(msg); snprintf(out->error, sizeof(out->error), "malformed CertificateRequest extensions"); goto cleanup; }
            if (ctx_len > 0) memcpy(cert_req_ctx, msg + 5, ctx_len);
            cert_req_ctx_len = ctx_len;
            server_requested_client_cert = true;
            if (!stone_tbuf_append(&transcript, msg, mlen)) { free(msg); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }
            free(msg);
        } else if (mtype == 0x0b && got_ee && !got_cert) {
            /* Certificate */
            got_cert = true;
            cert_msg_buf = msg; /* keep alive so leaf_cert pointers stay valid until CertificateVerify */
            if (!stone_tbuf_append(&transcript, msg, mlen)) { snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }

            if (mlen < 4 + 1 + 3) { snprintf(out->error, sizeof(out->error), "truncated Certificate message"); goto cleanup; }
            const uint8_t *p = msg + 4;
            size_t rem = mlen - 4;
            uint8_t ctx_len = p[0];
            if (ctx_len != 0 || rem < 4) { snprintf(out->error, sizeof(out->error), "invalid Certificate request context"); goto cleanup; }
            p += 1; rem -= 1;
            size_t list_len = ((size_t)p[0] << 16) | ((size_t)p[1] << 8) | p[2];
            p += 3; rem -= 3;
            if (list_len != rem || list_len == 0) { snprintf(out->error, sizeof(out->error), "malformed Certificate list"); goto cleanup; }

            StoneX509Cert chain[16];
            size_t chain_len = 0;
            while (rem > 0) {
                if (rem < 3) { snprintf(out->error, sizeof(out->error), "truncated Certificate entry"); goto cleanup; }
                size_t clen = ((size_t)p[0] << 16) | ((size_t)p[1] << 8) | p[2];
                p += 3; rem -= 3;
                if (clen == 0 || clen > rem) { snprintf(out->error, sizeof(out->error), "invalid Certificate DER length"); goto cleanup; }
                const uint8_t *cder = p;
                p += clen; rem -= clen;
                if (rem < 2) { snprintf(out->error, sizeof(out->error), "truncated Certificate extensions"); goto cleanup; }
                size_t elen = ((size_t)p[0] << 8) | p[1];
                p += 2; rem -= 2;
                if (elen > rem) { snprintf(out->error, sizeof(out->error), "truncated Certificate extension payload"); goto cleanup; }
                p += elen; rem -= elen;

                if (chain_len < 16) {
                    if (!stone_x509_parse(cder, clen, &chain[chain_len])) {
                        snprintf(out->error, sizeof(out->error), "failed to parse X.509 certificate %zu", chain_len);
                        goto cleanup;
                    }
                    chain_len++;
                }
            }
            int64_t now_epoch = (int64_t)time(NULL);
            if (!stone_x509_verify_chain(chain, chain_len, sni_host, &trust, now_epoch, out->error)) {
                goto cleanup;
            }
            leaf_cert = chain[0];
            if (leaf_cert.subject_cn[0] != '\0') {
                snprintf(out->verified_subject, sizeof(out->verified_subject), "%s", leaf_cert.subject_cn);
            } else {
                snprintf(out->verified_subject, sizeof(out->verified_subject), "%s", sni_host);
            }
        } else if (mtype == 0x0f && got_cert && !got_cv) {
            /* CertificateVerify */
            got_cv = true;
            if (mlen < 4 + 4) { free(msg); snprintf(out->error, sizeof(out->error), "truncated CertificateVerify"); goto cleanup; }
            uint16_t scheme = (uint16_t)(((uint16_t)msg[4] << 8) | msg[5]);
            size_t slen = ((size_t)msg[6] << 8) | msg[7];
            if (8 + slen != mlen) { free(msg); snprintf(out->error, sizeof(out->error), "bad CertificateVerify signature length"); goto cleanup; }

            uint8_t tr_cert[48];
            stone_tls_hash(hash_len, transcript.data, transcript.len, tr_cert);
            if (!stone_tls_verify_cert_verify(&leaf_cert, scheme, msg + 8, slen, tr_cert, hash_len)) {
                free(msg);
                snprintf(out->error, sizeof(out->error), "TLS 1.3 CertificateVerify signature invalid (scheme=0x%04x)", scheme);
                goto cleanup;
            }
            if (!stone_tbuf_append(&transcript, msg, mlen)) { free(msg); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }
            free(msg);
        } else if (mtype == 0x14 && got_cv && !got_fin) {
            /* Server Finished */
            got_fin = true;
            if (mlen != 4 + hash_len) { free(msg); snprintf(out->error, sizeof(out->error), "bad server Finished length"); goto cleanup; }
            uint8_t tr_cv[48], fin_key[48], expected_vd[48];
            stone_tls_hash(hash_len, transcript.data, transcript.len, tr_cv);
            if (!stone_tls_hkdf_expand_label(hash_len, s_hs_secret, "finished", NULL, 0, fin_key, hash_len)
                || !stone_tls_hmac(hash_len, fin_key, hash_len, tr_cv, hash_len, expected_vd)) {
                free(msg); snprintf(out->error, sizeof(out->error), "server Finished derivation failed"); goto cleanup;
            }
            bool vd_ok = stone_ct_memeq(expected_vd, msg + 4, hash_len);
            stone_secure_zero(fin_key, sizeof(fin_key));
            stone_secure_zero(expected_vd, sizeof(expected_vd));
            if (!vd_ok) {
                free(msg);
                snprintf(out->error, sizeof(out->error), "server Finished verify_data mismatch");
                goto cleanup;
            }
            if (!stone_tbuf_append(&transcript, msg, mlen)) { free(msg); snprintf(out->error, sizeof(out->error), "out of memory"); goto cleanup; }
            free(msg);
            if (hs_enc.len != 0) {
                snprintf(out->error, sizeof(out->error), "trailing encrypted handshake bytes across key transition");
                goto cleanup;
            }
        } else {
            free(msg);
            snprintf(out->error, sizeof(out->error), "unexpected handshake message 0x%02x", mtype);
            goto cleanup;
        }
    }

    /* Derive Application Traffic Secrets & Keys */
    uint8_t tr_sf[48];
    stone_tls_hash(hash_len, transcript.data, transcript.len, tr_sf);
    if (!stone_tls_derive_secret(hash_len, hs_secret, "derived", empty_hash, derived_secret)
        || !stone_tls_hkdf_extract(hash_len, derived_secret, hash_len, zeros, hash_len, master_secret)
        || !stone_tls_derive_secret(hash_len, master_secret, "c ap traffic", tr_sf, c_ap_secret)
        || !stone_tls_derive_secret(hash_len, master_secret, "s ap traffic", tr_sf, s_ap_secret)
        || !stone_tls_hkdf_expand_label(hash_len, c_ap_secret, "key", NULL, 0, c_ap_key, key_len)
        || !stone_tls_hkdf_expand_label(hash_len, c_ap_secret, "iv", NULL, 0, c_ap_iv, 12)
        || !stone_tls_hkdf_expand_label(hash_len, s_ap_secret, "key", NULL, 0, s_ap_key, key_len)
        || !stone_tls_hkdf_expand_label(hash_len, s_ap_secret, "iv", NULL, 0, s_ap_iv, 12)) {
        snprintf(out->error, sizeof(out->error), "TLS 1.3 application key derivation failed");
        goto cleanup;
    }

    /* Send middlebox-compat ChangeCipherSpec + [empty Certificate if requested] + Client Finished */
    {
        static const uint8_t ccs[6] = { 0x14, 0x03, 0x03, 0x00, 0x01, 0x01 };
        if (!stone_tls_send_all(fd, ccs, sizeof(ccs))) {
            snprintf(out->error, sizeof(out->error), "failed to send ChangeCipherSpec");
            goto cleanup;
        }
        if (server_requested_client_cert) {
            uint8_t empty_cert[4 + 1 + 255 + 3];
            size_t body_len = 1 + (size_t)cert_req_ctx_len + 3;
            empty_cert[0] = 0x0b;
            empty_cert[1] = (uint8_t)((body_len >> 16) & 0xffU);
            empty_cert[2] = (uint8_t)((body_len >> 8) & 0xffU);
            empty_cert[3] = (uint8_t)(body_len & 0xffU);
            empty_cert[4] = cert_req_ctx_len;
            if (cert_req_ctx_len > 0) memcpy(empty_cert + 5, cert_req_ctx, cert_req_ctx_len);
            empty_cert[5 + cert_req_ctx_len] = 0x00;
            empty_cert[6 + cert_req_ctx_len] = 0x00;
            empty_cert[7 + cert_req_ctx_len] = 0x00;
            size_t ec_len = 4 + body_len;
            if (!stone_tbuf_append(&transcript, empty_cert, ec_len)
                || !stone_tls_send_encrypted_record(fd, key_len, c_hs_key, c_hs_iv, &c_seq, 0x16, empty_cert, ec_len)) {
                snprintf(out->error, sizeof(out->error), "failed to send empty client Certificate");
                goto cleanup;
            }
            stone_tls_hash(hash_len, transcript.data, transcript.len, tr_sf);
        }
        uint8_t c_fin_key[48], c_fin_msg[4 + 48];
        c_fin_msg[0] = 0x14;
        c_fin_msg[1] = 0x00;
        c_fin_msg[2] = 0x00;
        c_fin_msg[3] = (uint8_t)hash_len;
        if (!stone_tls_hkdf_expand_label(hash_len, c_hs_secret, "finished", NULL, 0, c_fin_key, hash_len)
            || !stone_tls_hmac(hash_len, c_fin_key, hash_len, tr_sf, hash_len, c_fin_msg + 4)) {
            stone_secure_zero(c_fin_key, sizeof(c_fin_key));
            snprintf(out->error, sizeof(out->error), "client Finished derivation failed");
            goto cleanup;
        }
        stone_secure_zero(c_fin_key, sizeof(c_fin_key));
        if (!stone_tls_send_encrypted_record(fd, key_len, c_hs_key, c_hs_iv, &c_seq, 0x16, c_fin_msg, 4 + hash_len)) {
            snprintf(out->error, sizeof(out->error), "failed to send client Finished");
            goto cleanup;
        }
    }

    /* Switch to application traffic keys & send HTTP/1.1 GET request */
    c_seq = 0;
    s_seq = 0;
    {
        char req_buf[2048];
        int req_len = snprintf(
            req_buf, sizeof(req_buf),
            "GET %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "Connection: close\r\n"
            "User-Agent: Stone-TLS13-PQ/0.2\r\n"
            "Accept: */*\r\n"
            "\r\n",
            path, sni_host
        );
        if (req_len <= 0 || (size_t)req_len >= sizeof(req_buf)) {
            snprintf(out->error, sizeof(out->error), "HTTP request too long");
            goto cleanup;
        }
        if (!stone_tls_send_encrypted_record(fd, key_len, c_ap_key, c_ap_iv, &c_seq, 0x17, (const uint8_t *)req_buf, (size_t)req_len)) {
            snprintf(out->error, sizeof(out->error), "failed to send encrypted HTTP request");
            goto cleanup;
        }
    }

    /* Read encrypted HTTP response (fail-closed on GCM error, fatal alert, premature EOF, or bad post-handshake msg) */
    {
        uint8_t pt[16640];
        bool saw_close_notify = false;
        int empty_app_count = 0;
        int post_hs_records = 0;
        for (;;) {
            uint8_t itype = 0;
            size_t plen = 0;
            int rc = stone_tls_recv_decrypted_record(fd, key_len, s_ap_key, s_ap_iv, &s_seq, &itype, pt, &plen, out->error);
            if (rc == 0) {
                if (!saw_close_notify) {
                    snprintf(out->error, sizeof(out->error), "unexpected EOF without TLS close_notify");
                    goto cleanup;
                }
                break;
            }
            if (rc < 0) {
                goto cleanup;
            }
            if (itype == 0x16) {
                /* Post-handshake message (NewSessionTicket 0x04 or KeyUpdate 0x18) */
                if (plen == 0) {
                    snprintf(out->error, sizeof(out->error), "zero-length post-handshake record");
                    goto cleanup;
                }
                if (++post_hs_records > 64 || post_hs.len + plen > 65536) {
                    snprintf(out->error, sizeof(out->error), "excessive post-handshake data");
                    goto cleanup;
                }
                if (!stone_tbuf_append(&post_hs, pt, plen)) {
                    snprintf(out->error, sizeof(out->error), "out of memory reading post-handshake message");
                    goto cleanup;
                }
                while (post_hs.len >= 4) {
                    uint8_t ph_type = post_hs.data[0];
                    size_t ph_body = ((size_t)post_hs.data[1] << 16)
                                   | ((size_t)post_hs.data[2] << 8)
                                   | (size_t)post_hs.data[3];
                    size_t ph_total = 4 + ph_body;
                    if (ph_total > 65536) {
                        snprintf(out->error, sizeof(out->error), "post-handshake message too large");
                        goto cleanup;
                    }
                    if (post_hs.len < ph_total) break;
                    if (ph_type == 0x04) {
                        /* NewSessionTicket: consume and ignore */
                        size_t rem = post_hs.len - ph_total;
                        if (rem > 0) memmove(post_hs.data, post_hs.data + ph_total, rem);
                        post_hs.len = rem;
                    } else if (ph_type == 0x18) {
                        /* RFC 8446 Section 4.6.3 KeyUpdate */
                        if (ph_body != 1 || post_hs.data[4] > 1U) {
                            snprintf(out->error, sizeof(out->error), "malformed TLS 1.3 KeyUpdate");
                            goto cleanup;
                        }
                        uint8_t req_upd = post_hs.data[4];
                        if (post_hs.len != ph_total) {
                            snprintf(out->error, sizeof(out->error), "trailing post-handshake bytes across KeyUpdate");
                            goto cleanup;
                        }
                        post_hs.len = 0;
                        uint8_t next_s_ap[48];
                        bool ku_ok = stone_tls_hkdf_expand_label(hash_len, s_ap_secret, "traffic upd", NULL, 0, next_s_ap, hash_len)
                                  && stone_tls_hkdf_expand_label(hash_len, next_s_ap, "key", NULL, 0, s_ap_key, key_len)
                                  && stone_tls_hkdf_expand_label(hash_len, next_s_ap, "iv", NULL, 0, s_ap_iv, 12);
                        if (!ku_ok) {
                            stone_secure_zero(next_s_ap, sizeof(next_s_ap));
                            snprintf(out->error, sizeof(out->error), "TLS 1.3 server KeyUpdate derivation failed");
                            goto cleanup;
                        }
                        memcpy(s_ap_secret, next_s_ap, hash_len);
                        stone_secure_zero(next_s_ap, sizeof(next_s_ap));
                        s_seq = 0;
                        if (req_upd == 1U) {
                            static const uint8_t c_ku[5] = { 0x18, 0x00, 0x00, 0x01, 0x00 };
                            if (!stone_tls_send_encrypted_record(fd, key_len, c_ap_key, c_ap_iv, &c_seq, 0x16, c_ku, sizeof(c_ku))) {
                                snprintf(out->error, sizeof(out->error), "failed to send client KeyUpdate");
                                goto cleanup;
                            }
                            uint8_t next_c_ap[48];
                            bool cku_ok = stone_tls_hkdf_expand_label(hash_len, c_ap_secret, "traffic upd", NULL, 0, next_c_ap, hash_len)
                                       && stone_tls_hkdf_expand_label(hash_len, next_c_ap, "key", NULL, 0, c_ap_key, key_len)
                                       && stone_tls_hkdf_expand_label(hash_len, next_c_ap, "iv", NULL, 0, c_ap_iv, 12);
                            if (!cku_ok) {
                                stone_secure_zero(next_c_ap, sizeof(next_c_ap));
                                snprintf(out->error, sizeof(out->error), "TLS 1.3 client KeyUpdate derivation failed");
                                goto cleanup;
                            }
                            memcpy(c_ap_secret, next_c_ap, hash_len);
                            stone_secure_zero(next_c_ap, sizeof(next_c_ap));
                            c_seq = 0;
                        }
                    } else {
                        snprintf(out->error, sizeof(out->error), "unexpected post-handshake message 0x%02x", ph_type);
                        goto cleanup;
                    }
                }
            } else if (itype == 0x17) {
                if (plen == 0) {
                    if (++empty_app_count > 16) {
                        snprintf(out->error, sizeof(out->error), "too many consecutive empty application data records");
                        goto cleanup;
                    }
                    continue;
                }
                empty_app_count = 0;
                if (plen > 4 * 1024 * 1024 || http_resp.len > 4 * 1024 * 1024 - plen) {
                    snprintf(out->error, sizeof(out->error), "HTTP response exceeded 4 MiB limit");
                    goto cleanup;
                }
                if (!stone_tbuf_append(&http_resp, pt, plen)) {
                    snprintf(out->error, sizeof(out->error), "out of memory reading HTTP response");
                    goto cleanup;
                }
            } else if (itype == 0x15) {
                if (plen == 2 && pt[1] == 0x00) {
                    if (post_hs.len != 0) {
                        snprintf(out->error, sizeof(out->error), "truncated post-handshake message before close_notify");
                        goto cleanup;
                    }
                    saw_close_notify = true;
                    break; /* authenticated close_notify */
                }
                snprintf(out->error, sizeof(out->error), "peer sent application alert (level=%u, desc=%u)",
                         plen >= 1 ? pt[0] : 0, plen >= 2 ? pt[1] : 0);
                goto cleanup;
            } else {
                snprintf(out->error, sizeof(out->error), "unexpected TLS inner content type 0x%02x", itype);
                goto cleanup;
            }
        }
    }

    /* Best-effort encrypted close_notify */
    {
        static const uint8_t cn[2] = { 0x01, 0x00 };
        (void)stone_tls_send_encrypted_record(fd, key_len, c_ap_key, c_ap_iv, &c_seq, 0x15, cn, 2);
    }

    if (http_resp.len == 0) {
        snprintf(out->error, sizeof(out->error), "empty HTTP response from server");
        goto cleanup;
    }
    if (!stone_tbuf_push_u8(&http_resp, 0)) {
        snprintf(out->error, sizeof(out->error), "out of memory");
        goto cleanup;
    }
    out->http_response = http_resp.data;
    out->http_response_len = http_resp.len - 1;
    http_resp.data = NULL;
    http_resp.len = 0;
    out->ok = true;

cleanup:
    stone_secure_zero(mlkem_d, sizeof(mlkem_d));
    stone_secure_zero(mlkem_z, sizeof(mlkem_z));
    stone_secure_zero(mlkem_dk, sizeof(mlkem_dk));
    stone_secure_zero(x_sk, sizeof(x_sk));
    stone_secure_zero(shared_secret, sizeof(shared_secret));
    stone_secure_zero(early_secret, sizeof(early_secret));
    stone_secure_zero(derived_secret, sizeof(derived_secret));
    stone_secure_zero(hs_secret, sizeof(hs_secret));
    stone_secure_zero(master_secret, sizeof(master_secret));
    stone_secure_zero(c_hs_secret, sizeof(c_hs_secret));
    stone_secure_zero(s_hs_secret, sizeof(s_hs_secret));
    stone_secure_zero(c_ap_secret, sizeof(c_ap_secret));
    stone_secure_zero(s_ap_secret, sizeof(s_ap_secret));
    stone_secure_zero(c_hs_key, sizeof(c_hs_key));
    stone_secure_zero(c_hs_iv, sizeof(c_hs_iv));
    stone_secure_zero(s_hs_key, sizeof(s_hs_key));
    stone_secure_zero(s_hs_iv, sizeof(s_hs_iv));
    stone_secure_zero(c_ap_key, sizeof(c_ap_key));
    stone_secure_zero(c_ap_iv, sizeof(c_ap_iv));
    stone_secure_zero(s_ap_key, sizeof(s_ap_key));
    stone_secure_zero(s_ap_iv, sizeof(s_ap_iv));
    free(cert_msg_buf);
    stone_tbuf_free(&transcript);
    stone_tbuf_free(&hs_plain);
    stone_tbuf_free(&hs_enc);
    stone_tbuf_free(&post_hs);
    stone_tbuf_free(&http_resp);
    stone_ca_store_free(&trust);
    stone_close_socket(fd);
    return out->ok;
}

static bool stone_tls13_https_get_raw(
    const char *host,
    int port,
    const char *path,
    StoneTls13Result *out
) {
    return stone_tls13_https_get_ex(host, port, host, path, out);
}


#ifdef STONE_USE_PQC
STONE_RT_FN StoneVal stone_tls_connect_https_get(StoneVal host_v, int64_t port, StoneVal path_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *hs = stone_val_to_str(host_v);
    StoneStr *ps = stone_val_to_str(path_v);
    char *host_c = (char *)malloc(hs->len + 1);
    char *path_c = (char *)malloc(ps->len + 1);
    if (host_c) {
        if (hs->len > 0) memcpy(host_c, hs->data, hs->len);
        host_c[hs->len] = '\0';
    }
    if (path_c) {
        if (ps->len > 0) memcpy(path_c, ps->data, ps->len);
        path_c[ps->len] = '\0';
    }
    stone_tmp_flush(_tp);
    if (!host_c || !path_c) {
        free(host_c);
        free(path_c);
        stone_fail_typed("TlsError", "Tls.connect_https_get: out of memory");
    }

    StoneTls13Result res;
    memset(&res, 0, sizeof(res));
    bool ok = stone_tls13_https_get_raw(host_c, (int)port, path_c, &res);
    free(host_c);
    free(path_c);

    if (!ok || !res.http_response) {
        char err_copy[256];
        snprintf(err_copy, sizeof(err_copy), "Tls.connect_https_get: %s",
                 res.error[0] ? res.error : "TLS 1.3 handshake failed");
        free(res.http_response);
        stone_fail_typed("TlsError", err_copy);
    }

    StoneVal out = stone_str((const char *)res.http_response, res.http_response_len);
    free(res.http_response);
    return out;
}
#endif

#endif

#ifdef STONE_USE_COMPRESS

/* === Self-Contained RFC 8878 Standard Zstandard Runtime (Pure C11, zero-deps) === */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define STONE_ZSTD_MAGIC          0xFD2FB528U
#define STONE_ZSTD_SKIP_MASK      0xFFFFFFF0U
#define STONE_ZSTD_SKIP_BASE      0x184D2A50U
#define STONE_ZSTD_BLOCK_MAX      131072U
#define STONE_ZSTD_MAX_DECOMPRESS (64U * 1024U * 1024U)

static inline uint16_t stone_zstd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t stone_zstd_le32(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

static inline uint64_t stone_zstd_le64(const uint8_t *p) {
    return (uint64_t)p[0]
        | ((uint64_t)p[1] << 8)
        | ((uint64_t)p[2] << 16)
        | ((uint64_t)p[3] << 24)
        | ((uint64_t)p[4] << 32)
        | ((uint64_t)p[5] << 40)
        | ((uint64_t)p[6] << 48)
        | ((uint64_t)p[7] << 56);
}

static inline uint64_t stone_zstd_rotl64(uint64_t x, unsigned r) {
    return (x << r) | (x >> (64U - r));
}

static inline uint8_t stone_zstd_high_bit32(uint32_t v) {
    uint8_t r = 0;
    while (v >>= 1U) r++;
    return r;
}

static inline uint8_t stone_zstd_ctz32(uint32_t v) {
    uint8_t r = 0;
    while ((v & 1U) == 0U) {
        v >>= 1U;
        r++;
    }
    return r;
}

/* --- Dynamic byte buffer helper --- */
typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} StoneZstdBuf;

static bool stone_zstd_buf_reserve(StoneZstdBuf *b, size_t extra) {
    if (extra > SIZE_MAX - b->len) return false;
    size_t need = b->len + extra;
    if (need <= b->cap) return true;
    size_t ncap = b->cap ? b->cap : 256U;
    while (ncap < need) {
        if (ncap > SIZE_MAX / 2U) { ncap = need; break; }
        ncap *= 2U;
    }
    uint8_t *nb = (uint8_t *)realloc(b->data, ncap);
    if (!nb) return false;
    b->data = nb;
    b->cap = ncap;
    return true;
}

static inline bool stone_zstd_buf_push(StoneZstdBuf *b, uint8_t v) {
    if (b->len >= b->cap && !stone_zstd_buf_reserve(b, 1U)) return false;
    b->data[b->len++] = v;
    return true;
}

static bool stone_zstd_buf_append(StoneZstdBuf *b, const uint8_t *src, size_t n) {
    if (n == 0) return true;
    if (!stone_zstd_buf_reserve(b, n)) return false;
    memcpy(b->data + b->len, src, n);
    b->len += n;
    return true;
}

static bool stone_zstd_buf_append_rep(StoneZstdBuf *b, uint8_t v, size_t n) {
    if (n == 0) return true;
    if (!stone_zstd_buf_reserve(b, n)) return false;
    memset(b->data + b->len, v, n);
    b->len += n;
    return true;
}

/* --- 1. XXH64 (RFC 8878 Section 3.1.1) --- */
#define STONE_XXH64_P1 UINT64_C(0x9E3779B185EBCA87)
#define STONE_XXH64_P2 UINT64_C(0xC2B2AE3D27D4EB4F)
#define STONE_XXH64_P3 UINT64_C(0x165667B19E3779F9)
#define STONE_XXH64_P4 UINT64_C(0x85EBCA77C2B2AE63)
#define STONE_XXH64_P5 UINT64_C(0x27D4EB2F165667C5)

static inline uint64_t stone_xxh64_round(uint64_t acc, uint64_t input) {
    acc += input * STONE_XXH64_P2;
    acc = stone_zstd_rotl64(acc, 31U);
    acc *= STONE_XXH64_P1;
    return acc;
}

static inline uint64_t stone_xxh64_merge(uint64_t acc, uint64_t val) {
    uint64_t v = stone_xxh64_round(0U, val);
    acc ^= v;
    acc = acc * STONE_XXH64_P1 + STONE_XXH64_P4;
    return acc;
}

static uint64_t stone_zstd_xxh64(const uint8_t *data, size_t len, uint64_t seed) {
    size_t p = 0;
    uint64_t h64;
    if (len >= 32U) {
        uint64_t v1 = seed + STONE_XXH64_P1 + STONE_XXH64_P2;
        uint64_t v2 = seed + STONE_XXH64_P2;
        uint64_t v3 = seed;
        uint64_t v4 = seed - STONE_XXH64_P1;
        while (p + 32U <= len) {
            v1 = stone_xxh64_round(v1, stone_zstd_le64(data + p));
            v2 = stone_xxh64_round(v2, stone_zstd_le64(data + p + 8U));
            v3 = stone_xxh64_round(v3, stone_zstd_le64(data + p + 16U));
            v4 = stone_xxh64_round(v4, stone_zstd_le64(data + p + 24U));
            p += 32U;
        }
        h64 = stone_zstd_rotl64(v1, 1U)
            + stone_zstd_rotl64(v2, 7U)
            + stone_zstd_rotl64(v3, 12U)
            + stone_zstd_rotl64(v4, 18U);
        h64 = stone_xxh64_merge(h64, v1);
        h64 = stone_xxh64_merge(h64, v2);
        h64 = stone_xxh64_merge(h64, v3);
        h64 = stone_xxh64_merge(h64, v4);
    } else {
        h64 = seed + STONE_XXH64_P5;
    }
    h64 += (uint64_t)len;
    while (p + 8U <= len) {
        uint64_t k1 = stone_xxh64_round(0U, stone_zstd_le64(data + p));
        h64 ^= k1;
        h64 = stone_zstd_rotl64(h64, 27U) * STONE_XXH64_P1 + STONE_XXH64_P4;
        p += 8U;
    }
    while (p + 4U <= len) {
        h64 ^= (uint64_t)stone_zstd_le32(data + p) * STONE_XXH64_P1;
        h64 = stone_zstd_rotl64(h64, 23U) * STONE_XXH64_P2 + STONE_XXH64_P3;
        p += 4U;
    }
    while (p < len) {
        h64 ^= (uint64_t)data[p] * STONE_XXH64_P5;
        h64 = stone_zstd_rotl64(h64, 11U) * STONE_XXH64_P1;
        p++;
    }
    h64 ^= h64 >> 33U;
    h64 *= STONE_XXH64_P2;
    h64 ^= h64 >> 29U;
    h64 *= STONE_XXH64_P3;
    h64 ^= h64 >> 32U;
    return h64;
}

/* --- 2. Predefined FSE Distributions & Sequence Code Tables --- */
static const int16_t stone_ll_def_dist[36] = {
    4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1,
    -1, -1, -1, -1
};
static const int16_t stone_of_def_dist[29] = {
    1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1
};
static const int16_t stone_ml_def_dist[53] = {
    1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1,
    -1, -1, -1, -1, -1
};

static const uint32_t stone_ll_base[36] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512,
    1024, 2048, 4096, 8192, 16384, 32768, 65536
};
static const uint8_t stone_ll_bits[36] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

static const uint32_t stone_ml_base[53] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34,
    35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027,
    2051, 4099, 8195, 16387, 32771, 65539
};
static const uint8_t stone_ml_bits[53] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

/* --- 3. FSE Tables --- */
typedef struct {
    uint8_t symbol;
    uint8_t num_bits;
    uint16_t baseline;
} StoneFseEntry;

typedef struct {
    uint8_t accuracy_log;
    bool valid;
    StoneFseEntry entries[512]; /* max accuracy_log == 9 -> 512 entries */
} StoneFseTable;

static void stone_fse_make_rle(StoneFseTable *t, uint8_t sym) {
    t->accuracy_log = 0;
    t->valid = true;
    t->entries[0].symbol = sym;
    t->entries[0].num_bits = 0;
    t->entries[0].baseline = 0;
}

static bool stone_fse_build(StoneFseTable *t, const int16_t *norm, size_t num_sym, uint8_t al) {
    if (al > 9U || num_sym > 256U) return false;
    size_t table_size = (size_t)1U << al;
    size_t table_mask = table_size - 1U;
    size_t step = (table_size >> 1U) + (table_size >> 3U) + 3U;
    uint16_t symbol_next[256];
    memset(symbol_next, 0, sizeof(symbol_next));
    memset(t->entries, 0, table_size * sizeof(StoneFseEntry));

    size_t high_threshold = table_size;
    for (size_t s = 0; s < num_sym; s++) {
        if (norm[s] == -1) {
            if (high_threshold == 0) return false;
            high_threshold--;
            t->entries[high_threshold].symbol = (uint8_t)s;
            symbol_next[s] = 1U;
        } else if (norm[s] > 0) {
            symbol_next[s] = (uint16_t)norm[s];
        } else if (norm[s] < -1) {
            return false;
        }
    }

    size_t pos = 0;
    for (size_t s = 0; s < num_sym; s++) {
        if (norm[s] > 0) {
            for (int16_t k = 0; k < norm[s]; k++) {
                t->entries[pos].symbol = (uint8_t)s;
                pos = (pos + step) & table_mask;
                while (pos >= high_threshold) {
                    pos = (pos + step) & table_mask;
                }
            }
        }
    }
    if (pos != 0) return false;

    for (size_t i = 0; i < table_size; i++) {
        uint8_t sym = t->entries[i].symbol;
        uint16_t next_st = symbol_next[sym];
        if (next_st == 0) return false;
        symbol_next[sym] = (uint16_t)(next_st + 1U);
        uint8_t nb = (uint8_t)(al - stone_zstd_high_bit32((uint32_t)next_st));
        size_t shifted = (size_t)next_st << nb;
        if (shifted < table_size) return false;
        t->entries[i].num_bits = nb;
        t->entries[i].baseline = (uint16_t)(shifted - table_size);
    }

    t->accuracy_log = al;
    t->valid = true;
    return true;
}

static inline uint32_t stone_zstd_fwd_peek(const uint8_t *data, size_t len, size_t bp, uint32_t nb) {
    if (nb == 0) return 0;
    size_t byte_idx = bp >> 3U;
    uint32_t bit_off = (uint32_t)(bp & 7U);
    uint64_t raw = 0;
    size_t avail = (byte_idx < len) ? (len - byte_idx) : 0U;
    if (avail > 8U) avail = 8U;
    for (size_t k = 0; k < avail; k++) {
        raw |= (uint64_t)data[byte_idx + k] << (k * 8U);
    }
    return (uint32_t)((raw >> bit_off) & ((UINT64_C(1) << nb) - 1U));
}

static bool stone_fse_read_table(
    const uint8_t *data,
    size_t len,
    size_t max_symbol,
    uint8_t max_al,
    StoneFseTable *out_tbl,
    size_t *out_consumed
) {
    if (len == 0 || max_symbol > 255U) return false;
    size_t bit_pos = 0;
    size_t total_bits = len * 8U;
    if (bit_pos + 4U > total_bits) return false;
    uint8_t al = (uint8_t)(stone_zstd_fwd_peek(data, len, bit_pos, 4U) + 5U);
    bit_pos += 4U;
    if (al > max_al) return false;

    int32_t remaining = (1 << al) + 1;
    int32_t threshold = 1 << al;
    uint32_t nb_bits = (uint32_t)al + 1U;
    int16_t norm[256];
    memset(norm, 0, sizeof(norm));
    size_t symbol = 0;
    bool prev_is_zero = false;

    while (remaining > 1 && symbol <= max_symbol) {
        if (prev_is_zero) {
            for (;;) {
                if (bit_pos + 2U > total_bits) return false;
                uint32_t r = stone_zstd_fwd_peek(data, len, bit_pos, 2U);
                bit_pos += 2U;
                symbol += (size_t)r;
                if (r < 3U) break;
            }
            if (symbol > max_symbol) return false;
        }
        int32_t max_val = 2 * threshold - 1 - remaining;
        uint32_t raw = stone_zstd_fwd_peek(data, len, bit_pos, nb_bits);
        int32_t low = (int32_t)(raw & (uint32_t)(threshold - 1));
        int32_t count_p1;
        if (low < max_val) {
            count_p1 = low;
            bit_pos += (size_t)(nb_bits - 1U);
        } else {
            int32_t v = (int32_t)raw;
            if (v >= threshold) v -= max_val;
            count_p1 = v;
            bit_pos += (size_t)nb_bits;
        }
        if (bit_pos > total_bits) return false;

        int32_t count = count_p1 - 1;
        int32_t abs_c = (count < 0) ? -count : count;
        if (abs_c >= remaining) return false;
        norm[symbol++] = (int16_t)count;
        remaining -= abs_c;
        prev_is_zero = (count == 0);

        while (remaining < threshold) {
            nb_bits--;
            threshold >>= 1;
        }
    }
    if (remaining != 1) return false;
    size_t consumed = (bit_pos + 7U) / 8U;
    if (consumed > len) return false;
    if (!stone_fse_build(out_tbl, norm, symbol, al)) return false;
    *out_consumed = consumed;
    return true;
}

/* --- 4. Backward Bitstream Reader & Writer --- */
typedef struct {
    const uint8_t *buf;
    size_t len;
    int64_t bits_rem;
} StoneBwdReader;

static bool stone_bwd_init(StoneBwdReader *r, const uint8_t *buf, size_t len) {
    if (len == 0) return false;
    uint8_t last = buf[len - 1U];
    if (last == 0) return false;
    uint8_t hb = stone_zstd_high_bit32((uint32_t)last);
    r->buf = buf;
    r->len = len;
    r->bits_rem = (int64_t)((len - 1U) * 8U + (size_t)hb);
    return true;
}

static inline uint32_t stone_bwd_extract(const StoneBwdReader *r, size_t bit_pos, uint8_t nb) {
    if (nb == 0) return 0;
    size_t byte_idx = bit_pos >> 3U;
    uint32_t bit_off = (uint32_t)(bit_pos & 7U);
    uint64_t raw = 0;
    size_t avail = r->len - byte_idx;
    if (avail > 8U) avail = 8U;
    for (size_t k = 0; k < avail; k++) {
        raw |= (uint64_t)r->buf[byte_idx + k] << (k * 8U);
    }
    return (uint32_t)((raw >> bit_off) & ((UINT64_C(1) << nb) - 1U));
}

static inline bool stone_bwd_read(StoneBwdReader *r, uint8_t nb, uint32_t *out) {
    if (nb == 0) { *out = 0; return true; }
    r->bits_rem -= (int64_t)nb;
    if (r->bits_rem < 0) return false;
    *out = stone_bwd_extract(r, (size_t)r->bits_rem, nb);
    return true;
}

static inline bool stone_bwd_read_opt(StoneBwdReader *r, uint8_t nb, uint32_t *out) {
    r->bits_rem -= (int64_t)nb;
    if (r->bits_rem < 0) return false;
    *out = (nb == 0) ? 0U : stone_bwd_extract(r, (size_t)r->bits_rem, nb);
    return true;
}

static inline size_t stone_bwd_peek_huff(const StoneBwdReader *r, uint8_t max_bits) {
    int64_t mb = (int64_t)max_bits;
    if (r->bits_rem >= mb) {
        return (size_t)stone_bwd_extract(r, (size_t)(r->bits_rem - mb), max_bits);
    } else if (r->bits_rem > 0) {
        uint8_t rem = (uint8_t)r->bits_rem;
        size_t v = (size_t)stone_bwd_extract(r, 0U, rem);
        return v << (max_bits - rem);
    }
    return 0;
}

typedef struct {
    StoneZstdBuf buf;
    uint64_t bit_buf;
    uint32_t bit_cnt;
} StoneBwdWriter;

static bool stone_bw_write(StoneBwdWriter *w, uint32_t val, uint8_t nb) {
    if (nb == 0) return true;
    uint64_t mask = (UINT64_C(1) << nb) - 1U;
    w->bit_buf |= ((uint64_t)val & mask) << w->bit_cnt;
    w->bit_cnt += (uint32_t)nb;
    while (w->bit_cnt >= 8U) {
        if (!stone_zstd_buf_push(&w->buf, (uint8_t)(w->bit_buf & 0xFFU))) return false;
        w->bit_buf >>= 8U;
        w->bit_cnt -= 8U;
    }
    return true;
}

static bool stone_bw_finish(StoneBwdWriter *w) {
    if (!stone_bw_write(w, 1U, 1U)) return false;
    if (w->bit_cnt > 0U) {
        if (!stone_zstd_buf_push(&w->buf, (uint8_t)(w->bit_buf & 0xFFU))) return false;
    }
    return true;
}

/* --- 5. Huffman Table & Literals Decoder --- */
typedef struct {
    uint8_t symbol;
    uint8_t num_bits;
} StoneHuffEntry;

typedef struct {
    uint8_t max_bits;
    bool valid;
    StoneHuffEntry entries[2048]; /* max_bits <= 11 -> 2048 entries */
} StoneHuffTable;

static bool stone_huff_from_weights(StoneHuffTable *t, const uint8_t *weights, size_t n_weights) {
    if (n_weights == 0 || n_weights > 255U) return false;
    uint32_t weight_sum = 0;
    for (size_t i = 0; i < n_weights; i++) {
        if (weights[i] > 11U) return false;
        if (weights[i] > 0U) weight_sum += (1U << (weights[i] - 1U));
    }
    if (weight_sum == 0) return false;
    uint8_t max_bits = (uint8_t)(stone_zstd_high_bit32(weight_sum) + 1U);
    if (max_bits > 11U) return false;
    uint32_t total_pow = 1U << max_bits;
    uint32_t left_over = total_pow - weight_sum;
    if (left_over == 0 || (left_over & (left_over - 1U)) != 0U) return false;
    uint8_t last_w = (uint8_t)(stone_zstd_ctz32(left_over) + 1U);

    uint8_t all_w[256];
    memcpy(all_w, weights, n_weights);
    all_w[n_weights] = last_w;
    size_t n_sym = n_weights + 1U;

    size_t rank_cnt[13];
    size_t rank_idx[13];
    memset(rank_cnt, 0, sizeof(rank_cnt));
    for (size_t i = 0; i < n_sym; i++) {
        if (all_w[i] > max_bits) return false;
        if (all_w[i] > 0U) rank_cnt[all_w[i]]++;
    }
    size_t cur = 0;
    for (uint8_t w = 1U; w <= max_bits; w++) {
        rank_idx[w] = cur;
        cur += rank_cnt[w] * ((size_t)1U << (w - 1U));
    }
    size_t table_size = (size_t)1U << max_bits;
    if (cur != table_size) return false;

    for (size_t s = 0; s < n_sym; s++) {
        uint8_t w = all_w[s];
        if (w > 0U) {
            uint8_t nb = (uint8_t)(max_bits + 1U - w);
            size_t span = (size_t)1U << (w - 1U);
            size_t start = rank_idx[w];
            for (size_t k = 0; k < span; k++) {
                t->entries[start + k].symbol = (uint8_t)s;
                t->entries[start + k].num_bits = nb;
            }
            rank_idx[w] = start + span;
        }
    }
    t->max_bits = max_bits;
    t->valid = true;
    return true;
}

static bool stone_huff_read_table(
    const uint8_t *data,
    size_t len,
    StoneHuffTable *t,
    size_t *out_consumed
) {
    if (len == 0) return false;
    uint8_t hdr = data[0];
    uint8_t weights[256];
    if (hdr >= 128U) {
        size_t nw = (size_t)(hdr - 127U);
        size_t wbytes = (nw + 1U) / 2U;
        size_t tot = 1U + wbytes;
        if (tot > len) return false;
        for (size_t i = 0; i < nw; i++) {
            uint8_t b = data[1U + (i >> 1U)];
            weights[i] = ((i & 1U) == 0U) ? (uint8_t)(b >> 4U) : (uint8_t)(b & 0x0FU);
        }
        if (!stone_huff_from_weights(t, weights, nw)) return false;
        *out_consumed = tot;
        return true;
    } else {
        size_t fse_sz = (size_t)hdr;
        size_t tot = 1U + fse_sz;
        if (fse_sz == 0 || tot > len) return false;
        const uint8_t *fse_data = data + 1U;
        StoneFseTable ft;
        size_t hdr_len = 0;
        if (!stone_fse_read_table(fse_data, fse_sz, 12U, 6U, &ft, &hdr_len)) return false;
        if (hdr_len >= fse_sz) return false;
        StoneBwdReader br;
        if (!stone_bwd_init(&br, fse_data + hdr_len, fse_sz - hdr_len)) return false;
        uint32_t st1 = 0, st2 = 0;
        if (!stone_bwd_read(&br, ft.accuracy_log, &st1)) return false;
        if (!stone_bwd_read(&br, ft.accuracy_log, &st2)) return false;
        size_t nw = 0;
        for (;;) {
            if (nw >= 255U) return false;
            StoneFseEntry e1 = ft.entries[st1];
            weights[nw++] = e1.symbol;
            uint32_t low = 0;
            if (!stone_bwd_read_opt(&br, e1.num_bits, &low)) {
                if (nw >= 255U) return false;
                weights[nw++] = ft.entries[st2].symbol;
                break;
            }
            st1 = (uint32_t)e1.baseline + low;

            if (nw >= 255U) return false;
            StoneFseEntry e2 = ft.entries[st2];
            weights[nw++] = e2.symbol;
            if (!stone_bwd_read_opt(&br, e2.num_bits, &low)) {
                if (nw >= 255U) return false;
                weights[nw++] = ft.entries[st1].symbol;
                break;
            }
            st2 = (uint32_t)e2.baseline + low;
        }
        if (!stone_huff_from_weights(t, weights, nw)) return false;
        *out_consumed = tot;
        return true;
    }
}

static bool stone_huff_decode_stream(
    const StoneHuffTable *t,
    const uint8_t *src,
    size_t src_len,
    size_t expected_len,
    StoneZstdBuf *out
) {
    if (expected_len == 0) {
        if (src_len == 0) return true;
        StoneBwdReader br;
        return stone_bwd_init(&br, src, src_len) && br.bits_rem == 0;
    }
    StoneBwdReader br;
    if (!stone_bwd_init(&br, src, src_len)) return false;
    if (!stone_zstd_buf_reserve(out, expected_len)) return false;
    uint8_t mb = t->max_bits;
    for (size_t i = 0; i < expected_len; i++) {
        size_t idx = stone_bwd_peek_huff(&br, mb);
        StoneHuffEntry e = t->entries[idx];
        if (e.num_bits == 0 || (int64_t)e.num_bits > br.bits_rem) return false;
        br.bits_rem -= (int64_t)e.num_bits;
        out->data[out->len++] = e.symbol;
    }
    return br.bits_rem == 0;
}

/* --- 6. Legacy STZ2 Fallback Decoder (inline zero-dep SHA3-256) --- */
static void stone_zstd_keccak_f1600(uint64_t st[25]) {
    static const uint64_t rc[24] = {
        UINT64_C(0x0000000000000001), UINT64_C(0x0000000000008082),
        UINT64_C(0x800000000000808A), UINT64_C(0x8000000080008000),
        UINT64_C(0x000000000000808B), UINT64_C(0x0000000080000001),
        UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008009),
        UINT64_C(0x000000000000008A), UINT64_C(0x0000000000000088),
        UINT64_C(0x0000000080008009), UINT64_C(0x000000008000000A),
        UINT64_C(0x000000008000808B), UINT64_C(0x800000000000008B),
        UINT64_C(0x8000000000008089), UINT64_C(0x8000000000008003),
        UINT64_C(0x8000000000008002), UINT64_C(0x8000000000000080),
        UINT64_C(0x000000000000800A), UINT64_C(0x800000008000000A),
        UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008080),
        UINT64_C(0x0000000080000001), UINT64_C(0x8000000080008008)
    };
    static const unsigned rotc[24] = {
        1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14,
        27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44
    };
    static const size_t piln[24] = {
        10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4,
        15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1
    };
    for (int r = 0; r < 24; r++) {
        uint64_t bc[5];
        for (int i = 0; i < 5; i++)
            bc[i] = st[i] ^ st[i + 5] ^ st[i + 10] ^ st[i + 15] ^ st[i + 20];
        for (int i = 0; i < 5; i++) {
            uint64_t t = bc[(i + 4) % 5] ^ stone_zstd_rotl64(bc[(i + 1) % 5], 1U);
            for (int j = 0; j < 25; j += 5) st[j + i] ^= t;
        }
        uint64_t t = st[1];
        for (int i = 0; i < 24; i++) {
            size_t j = piln[i];
            uint64_t tmp = st[j];
            st[j] = stone_zstd_rotl64(t, rotc[i]);
            t = tmp;
        }
        for (int j = 0; j < 25; j += 5) {
            for (int i = 0; i < 5; i++) bc[i] = st[j + i];
            for (int i = 0; i < 5; i++)
                st[j + i] ^= (~bc[(i + 1) % 5]) & bc[(i + 2) % 5];
        }
        st[0] ^= rc[r];
    }
}

static void stone_zstd_sha3_256(const uint8_t *data, size_t len, uint8_t out[32]) {
    uint64_t st[25];
    memset(st, 0, sizeof(st));
    size_t off = 0;
    while (off + 136U <= len) {
        for (size_t i = 0; i < 17U; i++) st[i] ^= stone_zstd_le64(data + off + i * 8U);
        stone_zstd_keccak_f1600(st);
        off += 136U;
    }
    uint8_t blk[136];
    memset(blk, 0, sizeof(blk));
    size_t rem = len - off;
    if (rem > 0) memcpy(blk, data + off, rem);
    blk[rem] = 0x06U;
    blk[135] |= 0x80U;
    for (size_t i = 0; i < 17U; i++) st[i] ^= stone_zstd_le64(blk + i * 8U);
    stone_zstd_keccak_f1600(st);
    for (size_t i = 0; i < 4U; i++) {
        uint64_t v = st[i];
        for (size_t k = 0; k < 8U; k++) out[i * 8U + k] = (uint8_t)((v >> (k * 8U)) & 0xFFU);
    }
}

static bool stone_zstd_decode_stz2(
    const uint8_t *src,
    size_t src_len,
    uint8_t **out_ptr,
    size_t *out_len,
    const char **err_msg
) {
    if (src_len < 12U) {
        if (err_msg) *err_msg = "Zstd.decompress: truncated STZ2 frame";
        return false;
    }
    uint32_t exp_len = stone_zstd_le32(src + 4U);
    if (exp_len > STONE_ZSTD_MAX_DECOMPRESS) {
        if (err_msg) *err_msg = "Zstd.decompress: STZ2 frame exceeds 64 MiB limit";
        return false;
    }
    size_t cap_hint = (src_len <= (SIZE_MAX / 8U)) ? (src_len * 8U) : SIZE_MAX;
    if (cap_hint < 65536U) cap_hint = 65536U;
    size_t init_cap = ((size_t)exp_len < cap_hint) ? (size_t)exp_len : cap_hint;
    if (init_cap == 0U) init_cap = 1U;
    StoneZstdBuf out = { NULL, 0, 0 };
    if (!stone_zstd_buf_reserve(&out, init_cap)) {
        if (err_msg) *err_msg = "Zstd.decompress: out of memory";
        return false;
    }
    size_t i = 12U;
    bool ok = true;
    while (i < src_len && ok) {
        uint8_t tag = src[i++];
        if ((tag & 0x80U) == 0U) {
            size_t len = (size_t)tag + 1U;
            if (i + len > src_len || out.len + len > (size_t)exp_len) { ok = false; break; }
            if (!stone_zstd_buf_append(&out, src + i, len)) { ok = false; break; }
            i += len;
        } else if ((tag & 0xC0U) == 0x80U) {
            size_t len = (size_t)(tag & 0x3FU) + 4U;
            if (i >= src_len || out.len + len > (size_t)exp_len) { ok = false; break; }
            if (!stone_zstd_buf_append_rep(&out, src[i++], len)) { ok = false; break; }
        } else {
            size_t len = 0;
            if (tag == 0xFFU) {
                if (i >= src_len) { ok = false; break; }
                len = 67U + (size_t)src[i++];
            } else {
                len = (size_t)(tag & 0x3FU) + 4U;
            }
            if (i + 2U > src_len || out.len + len > (size_t)exp_len) { ok = false; break; }
            size_t dist = (size_t)stone_zstd_le16(src + i);
            i += 2U;
            if (dist == 0 || dist > out.len) { ok = false; break; }
            if (!stone_zstd_buf_reserve(&out, len)) { ok = false; break; }
            for (size_t k = 0; k < len; k++) {
                out.data[out.len] = out.data[out.len - dist];
                out.len++;
            }
        }
    }
    if (!ok || out.len != (size_t)exp_len) {
        free(out.data);
        if (err_msg) *err_msg = "Zstd.decompress: malformed STZ2 stream";
        return false;
    }
    uint8_t digest[32];
    stone_zstd_sha3_256(out.data, out.len, digest);
    if (memcmp(digest, src + 8U, 4U) != 0) {
        free(out.data);
        if (err_msg) *err_msg = "Zstd.decompress: STZ2 SHA3-256 checksum mismatch";
        return false;
    }
    *out_ptr = out.data;
    *out_len = out.len;
    return true;
}

/* --- 7. Full RFC 8878 Decoder --- */
typedef struct {
    size_t rep[3];
    StoneHuffTable huff;
    StoneFseTable ll_tbl;
    StoneFseTable of_tbl;
    StoneFseTable ml_tbl;
} StoneZstdFrameState;

static bool stone_zstd_decode_literals(
    const uint8_t *blk,
    size_t blk_len,
    StoneZstdFrameState *st,
    StoneZstdBuf *lits,
    size_t *out_pos
) {
    if (blk_len == 0) return false;
    lits->len = 0;
    uint8_t b0 = blk[0];
    uint8_t lit_type = b0 & 3U;
    uint8_t size_fmt = (b0 >> 2U) & 3U;

    if (lit_type == 0U || lit_type == 1U) {
        size_t regen = 0, hdr_len = 0;
        if (size_fmt == 0U || size_fmt == 2U) {
            regen = (size_t)(b0 >> 3U);
            hdr_len = 1U;
        } else if (size_fmt == 1U) {
            if (blk_len < 2U) return false;
            regen = (size_t)(b0 >> 4U) | ((size_t)blk[1] << 4U);
            hdr_len = 2U;
        } else {
            if (blk_len < 3U) return false;
            regen = (size_t)(b0 >> 4U) | ((size_t)blk[1] << 4U) | ((size_t)blk[2] << 12U);
            hdr_len = 3U;
        }
        if (regen > STONE_ZSTD_BLOCK_MAX) return false;
        if (lit_type == 0U) {
            if (hdr_len + regen > blk_len) return false;
            if (!stone_zstd_buf_append(lits, blk + hdr_len, regen)) return false;
            *out_pos = hdr_len + regen;
            return true;
        } else {
            if (hdr_len + 1U > blk_len) return false;
            if (!stone_zstd_buf_append_rep(lits, blk[hdr_len], regen)) return false;
            *out_pos = hdr_len + 1U;
            return true;
        }
    } else {
        size_t regen = 0, comp = 0, hdr_len = 0;
        bool four_streams = false;
        if (size_fmt == 0U || size_fmt == 1U) {
            if (blk_len < 3U) return false;
            uint32_t v = (uint32_t)b0 | ((uint32_t)blk[1] << 8U) | ((uint32_t)blk[2] << 16U);
            regen = (size_t)((v >> 4U) & 0x3FFU);
            comp = (size_t)((v >> 14U) & 0x3FFU);
            hdr_len = 3U;
            four_streams = (size_fmt == 1U);
        } else if (size_fmt == 2U) {
            if (blk_len < 4U) return false;
            uint32_t v = stone_zstd_le32(blk);
            regen = (size_t)((v >> 4U) & 0x3FFFU);
            comp = (size_t)((v >> 18U) & 0x3FFFU);
            hdr_len = 4U;
            four_streams = true;
        } else {
            if (blk_len < 5U) return false;
            uint64_t v = (uint64_t)stone_zstd_le32(blk) | ((uint64_t)blk[4] << 32U);
            regen = (size_t)((v >> 4U) & 0x3FFFFU);
            comp = (size_t)((v >> 22U) & 0x3FFFFU);
            hdr_len = 5U;
            four_streams = true;
        }
        if (regen > STONE_ZSTD_BLOCK_MAX || hdr_len + comp > blk_len) return false;
        const uint8_t *payload = blk + hdr_len;
        const uint8_t *sdata = payload;
        size_t sdata_len = comp;
        if (lit_type == 2U) {
            size_t tree_len = 0;
            if (!stone_huff_read_table(payload, comp, &st->huff, &tree_len)) return false;
            sdata = payload + tree_len;
            sdata_len = comp - tree_len;
        } else {
            if (!st->huff.valid) return false;
        }
        if (!four_streams) {
            if (!stone_huff_decode_stream(&st->huff, sdata, sdata_len, regen, lits)) return false;
        } else {
            if (sdata_len < 6U) return false;
            size_t s1 = (size_t)stone_zstd_le16(sdata);
            size_t s2 = (size_t)stone_zstd_le16(sdata + 2U);
            size_t s3 = (size_t)stone_zstd_le16(sdata + 4U);
            if (6U + s1 + s2 + s3 > sdata_len) return false;
            size_t r1 = (regen + 3U) / 4U;
            if (3U * r1 > regen) return false;
            size_t r4 = regen - 3U * r1;
            size_t p1 = 6U;
            size_t p2 = p1 + s1;
            size_t p3 = p2 + s2;
            size_t p4 = p3 + s3;
            if (!stone_huff_decode_stream(&st->huff, sdata + p1, s1, r1, lits)) return false;
            if (!stone_huff_decode_stream(&st->huff, sdata + p2, s2, r1, lits)) return false;
            if (!stone_huff_decode_stream(&st->huff, sdata + p3, s3, r1, lits)) return false;
            if (!stone_huff_decode_stream(&st->huff, sdata + p4, sdata_len - p4, r4, lits)) return false;
        }
        *out_pos = hdr_len + comp;
        return true;
    }
}

static bool stone_zstd_select_fse(
    uint8_t mode,
    const uint8_t *blk,
    size_t blk_len,
    size_t *pos,
    const int16_t *def_dist,
    size_t def_n,
    uint8_t def_al,
    size_t max_sym,
    uint8_t max_al,
    StoneFseTable *tbl
) {
    if (mode == 0U) {
        return stone_fse_build(tbl, def_dist, def_n, def_al);
    } else if (mode == 1U) {
        if (*pos >= blk_len) return false;
        uint8_t sym = blk[(*pos)++];
        if ((size_t)sym > max_sym) return false;
        stone_fse_make_rle(tbl, sym);
        return true;
    } else if (mode == 2U) {
        size_t consumed = 0;
        if (!stone_fse_read_table(blk + *pos, blk_len - *pos, max_sym, max_al, tbl, &consumed))
            return false;
        *pos += consumed;
        return true;
    } else {
        return tbl->valid;
    }
}

static bool stone_zstd_decode_comp_block(
    const uint8_t *blk,
    size_t blk_len,
    StoneZstdFrameState *st,
    size_t frame_start,
    size_t max_block_out,
    size_t max_offset,
    StoneZstdBuf *out
) {
    StoneZstdBuf lits = { NULL, 0, 0 };
    size_t pos = 0;
    if (!stone_zstd_decode_literals(blk, blk_len, st, &lits, &pos)) {
        free(lits.data);
        return false;
    }
    if (pos >= blk_len) { free(lits.data); return false; }
    size_t b0 = (size_t)blk[pos++];
    size_t num_seq = 0;
    if (b0 == 0U) {
        num_seq = 0U;
    } else if (b0 < 128U) {
        num_seq = b0;
    } else if (b0 < 255U) {
        if (pos >= blk_len) { free(lits.data); return false; }
        num_seq = ((b0 - 128U) << 8U) + (size_t)blk[pos++];
    } else {
        if (pos + 2U > blk_len) { free(lits.data); return false; }
        size_t b1 = (size_t)blk[pos++];
        size_t b2 = (size_t)blk[pos++];
        num_seq = b1 + (b2 << 8U) + 0x7F00U;
    }

    size_t block_start = out->len;
    if (num_seq == 0U) {
        bool ok = (pos == blk_len)
            && (lits.len <= max_block_out)
            && (out->len + lits.len <= STONE_ZSTD_MAX_DECOMPRESS)
            && stone_zstd_buf_append(out, lits.data, lits.len);
        free(lits.data);
        return ok;
    }

    if (pos >= blk_len) { free(lits.data); return false; }
    uint8_t modes = blk[pos++];
    if ((modes & 3U) != 0U) { free(lits.data); return false; }
    uint8_t ll_mode = (modes >> 6U) & 3U;
    uint8_t of_mode = (modes >> 4U) & 3U;
    uint8_t ml_mode = (modes >> 2U) & 3U;

    if (!stone_zstd_select_fse(ll_mode, blk, blk_len, &pos, stone_ll_def_dist, 36U, 6U, 35U, 9U, &st->ll_tbl)
        || !stone_zstd_select_fse(of_mode, blk, blk_len, &pos, stone_of_def_dist, 29U, 5U, 31U, 8U, &st->of_tbl)
        || !stone_zstd_select_fse(ml_mode, blk, blk_len, &pos, stone_ml_def_dist, 53U, 6U, 52U, 9U, &st->ml_tbl))
    {
        free(lits.data);
        return false;
    }

    StoneBwdReader br;
    if (pos >= blk_len || !stone_bwd_init(&br, blk + pos, blk_len - pos)) {
        free(lits.data);
        return false;
    }

    uint32_t ll_st = 0, of_st = 0, ml_st = 0;
    if (!stone_bwd_read(&br, st->ll_tbl.accuracy_log, &ll_st)
        || !stone_bwd_read(&br, st->of_tbl.accuracy_log, &of_st)
        || !stone_bwd_read(&br, st->ml_tbl.accuracy_log, &ml_st))
    {
        free(lits.data);
        return false;
    }

    size_t lit_pos = 0;
    for (size_t s = 0; s < num_seq; s++) {
        StoneFseEntry ll_e = st->ll_tbl.entries[ll_st];
        StoneFseEntry of_e = st->of_tbl.entries[of_st];
        StoneFseEntry ml_e = st->ml_tbl.entries[ml_st];
        uint8_t ll_code = ll_e.symbol;
        uint8_t of_code = of_e.symbol;
        uint8_t ml_code = ml_e.symbol;
        if (ll_code > 35U || of_code > 31U || ml_code > 52U) {
            free(lits.data);
            return false;
        }

        uint32_t of_ex = 0, ml_ex = 0, ll_ex = 0;
        if (!stone_bwd_read(&br, of_code, &of_ex)
            || !stone_bwd_read(&br, stone_ml_bits[ml_code], &ml_ex)
            || !stone_bwd_read(&br, stone_ll_bits[ll_code], &ll_ex))
        {
            free(lits.data);
            return false;
        }
        uint64_t offset_val = (UINT64_C(1) << of_code) + (uint64_t)of_ex;
        size_t match_len = (size_t)stone_ml_base[ml_code] + (size_t)ml_ex;
        size_t lit_len = (size_t)stone_ll_base[ll_code] + (size_t)ll_ex;

        if (s + 1U < num_seq) {
            uint32_t ll_b = 0, ml_b = 0, of_b = 0;
            if (!stone_bwd_read(&br, ll_e.num_bits, &ll_b)
                || !stone_bwd_read(&br, ml_e.num_bits, &ml_b)
                || !stone_bwd_read(&br, of_e.num_bits, &of_b))
            {
                free(lits.data);
                return false;
            }
            ll_st = (uint32_t)ll_e.baseline + ll_b;
            ml_st = (uint32_t)ml_e.baseline + ml_b;
            of_st = (uint32_t)of_e.baseline + of_b;
        }

        size_t offset = 0;
        if (offset_val > 3U) {
            offset = (size_t)(offset_val - 3U);
            st->rep[2] = st->rep[1];
            st->rep[1] = st->rep[0];
            st->rep[0] = offset;
        } else {
            size_t ridx = (size_t)offset_val - 1U;
            if (lit_len == 0U) ridx++;
            if (ridx == 0U) {
                offset = st->rep[0];
            } else if (ridx == 1U) {
                offset = st->rep[1];
                st->rep[1] = st->rep[0];
                st->rep[0] = offset;
            } else if (ridx == 2U) {
                offset = st->rep[2];
                st->rep[2] = st->rep[1];
                st->rep[1] = st->rep[0];
                st->rep[0] = offset;
            } else {
                if (st->rep[0] <= 1U) { free(lits.data); return false; }
                offset = st->rep[0] - 1U;
                st->rep[2] = st->rep[1];
                st->rep[1] = st->rep[0];
                st->rep[0] = offset;
            }
        }

        if (lit_pos + lit_len > lits.len) { free(lits.data); return false; }
        if (lit_len > STONE_ZSTD_BLOCK_MAX || match_len > STONE_ZSTD_BLOCK_MAX) {
            free(lits.data);
            return false;
        }
        size_t added = lit_len + match_len;
        if ((out->len - block_start) + added > max_block_out
            || out->len + added > STONE_ZSTD_MAX_DECOMPRESS)
        {
            free(lits.data);
            return false;
        }

        if (!stone_zstd_buf_reserve(out, added)) { free(lits.data); return false; }
        if (lit_len > 0U) {
            memcpy(out->data + out->len, lits.data + lit_pos, lit_len);
            out->len += lit_len;
            lit_pos += lit_len;
        }
        size_t frame_prod = out->len - frame_start;
        if (offset == 0U || offset > frame_prod || offset > max_offset) { free(lits.data); return false; }
        if (offset >= match_len) {
            memcpy(out->data + out->len, out->data + (out->len - offset), match_len);
            out->len += match_len;
        } else {
            for (size_t k = 0; k < match_len; k++) {
                out->data[out->len] = out->data[out->len - offset];
                out->len++;
            }
        }
    }

    if (br.bits_rem != 0) { free(lits.data); return false; }

    size_t rem_lits = lits.len - lit_pos;
    if ((out->len - block_start) + rem_lits > max_block_out
        || out->len + rem_lits > STONE_ZSTD_MAX_DECOMPRESS)
    {
        free(lits.data);
        return false;
    }
    bool ok = stone_zstd_buf_append(out, lits.data + lit_pos, rem_lits);
    free(lits.data);
    return ok;
}

static bool stone_zstd_decompress_buf(
    const uint8_t *in,
    size_t in_len,
    uint8_t **out_ptr,
    size_t *out_len,
    const char **err_msg
) {
    if (err_msg) *err_msg = NULL;
    if (in_len == 0 || !in) {
        if (err_msg) *err_msg = "Zstd.decompress: empty input";
        return false;
    }
    if (in_len >= 4U && in[0] == 'S' && in[1] == 'T' && in[2] == 'Z' && in[3] == '2') {
        return stone_zstd_decode_stz2(in, in_len, out_ptr, out_len, err_msg);
    }

    StoneZstdBuf out = { NULL, 0, 0 };
    StoneZstdFrameState *fst = (StoneZstdFrameState *)malloc(sizeof(StoneZstdFrameState));
    if (!fst) {
        if (err_msg) *err_msg = "Zstd.decompress: out of memory";
        return false;
    }

    size_t pos = 0;
    while (pos < in_len) {
        if (pos + 4U > in_len) {
            if (err_msg) *err_msg = "Zstd.decompress: truncated magic number";
            goto fail;
        }
        uint32_t magic = stone_zstd_le32(in + pos);
        pos += 4U;

        if ((magic & STONE_ZSTD_SKIP_MASK) == STONE_ZSTD_SKIP_BASE) {
            if (pos + 4U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated skippable frame";
                goto fail;
            }
            size_t skip = (size_t)stone_zstd_le32(in + pos);
            pos += 4U;
            if (skip > in_len - pos) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated skippable payload";
                goto fail;
            }
            pos += skip;
            continue;
        }

        if (magic != STONE_ZSTD_MAGIC) {
            if (err_msg) *err_msg = "Zstd.decompress: invalid Zstandard magic";
            goto fail;
        }

        if (pos >= in_len) {
            if (err_msg) *err_msg = "Zstd.decompress: truncated frame header descriptor";
            goto fail;
        }
        uint8_t fhd = in[pos++];
        if ((fhd & 0x08U) != 0U) {
            if (err_msg) *err_msg = "Zstd.decompress: reserved bit set in frame header";
            goto fail;
        }
        uint8_t fcs_flag = (fhd >> 6U) & 3U;
        bool single_seg = ((fhd >> 5U) & 1U) != 0U;
        bool has_chk = ((fhd >> 2U) & 1U) != 0U;
        uint8_t did_flag = fhd & 3U;

        uint64_t win_sz = 0;
        if (!single_seg) {
            if (pos >= in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated window descriptor";
                goto fail;
            }
            uint8_t wd = in[pos++];
            uint32_t exp = (uint32_t)(wd >> 3U);
            uint64_t mant = (uint64_t)(wd & 7U);
            uint64_t base = UINT64_C(1) << (10U + exp);
            win_sz = base + (base / 8U) * mant;
        }

        size_t did_bytes = (did_flag == 3U) ? 4U : (size_t)did_flag;
        if (did_bytes > 0U) {
            if (pos + did_bytes > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated dictionary ID";
                goto fail;
            }
            uint32_t did = 0;
            for (size_t k = 0; k < did_bytes; k++) did |= (uint32_t)in[pos + k] << (k * 8U);
            pos += did_bytes;
            if (did != 0U) {
                if (err_msg) *err_msg = "Zstd.decompress: external Dictionary_ID not supported";
                goto fail;
            }
        }

        bool has_fcs = false;
        uint64_t fcs = 0;
        if (fcs_flag == 0U) {
            if (single_seg) {
                if (pos >= in_len) {
                    if (err_msg) *err_msg = "Zstd.decompress: truncated 1-byte FCS";
                    goto fail;
                }
                fcs = (uint64_t)in[pos++];
                has_fcs = true;
            }
        } else if (fcs_flag == 1U) {
            if (pos + 2U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated 2-byte FCS";
                goto fail;
            }
            fcs = (uint64_t)stone_zstd_le16(in + pos) + 256U;
            pos += 2U;
            has_fcs = true;
        } else if (fcs_flag == 2U) {
            if (pos + 4U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated 4-byte FCS";
                goto fail;
            }
            fcs = (uint64_t)stone_zstd_le32(in + pos);
            pos += 4U;
            has_fcs = true;
        } else {
            if (pos + 8U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated 8-byte FCS";
                goto fail;
            }
            fcs = stone_zstd_le64(in + pos);
            pos += 8U;
            has_fcs = true;
        }

        if (has_fcs) {
            if (fcs > (uint64_t)STONE_ZSTD_MAX_DECOMPRESS
                || (uint64_t)out.len + fcs > (uint64_t)STONE_ZSTD_MAX_DECOMPRESS)
            {
                if (err_msg) *err_msg = "Zstd.decompress: Frame_Content_Size exceeds 64 MiB limit";
                goto fail;
            }
            size_t cap_hint = (in_len <= (SIZE_MAX / 8U)) ? (in_len * 8U) : SIZE_MAX;
            if (cap_hint < 65536U) cap_hint = 65536U;
            size_t init_res = ((size_t)fcs < cap_hint) ? (size_t)fcs : cap_hint;
            if (init_res > 0U && !stone_zstd_buf_reserve(&out, init_res)) {
                if (err_msg) *err_msg = "Zstd.decompress: out of memory";
                goto fail;
            }
        }

        uint64_t max_blk_u64 = single_seg ? (has_fcs ? fcs : (uint64_t)STONE_ZSTD_BLOCK_MAX) : win_sz;
        if (max_blk_u64 > (uint64_t)STONE_ZSTD_BLOCK_MAX) max_blk_u64 = (uint64_t)STONE_ZSTD_BLOCK_MAX;
        size_t max_blk_out = (size_t)max_blk_u64;

        uint64_t max_off_u64 = single_seg ? (has_fcs ? fcs : (uint64_t)STONE_ZSTD_MAX_DECOMPRESS) : win_sz;
        if (max_off_u64 > (uint64_t)STONE_ZSTD_MAX_DECOMPRESS) max_off_u64 = (uint64_t)STONE_ZSTD_MAX_DECOMPRESS;
        size_t max_offset = (size_t)max_off_u64;

        size_t frame_start = out.len;
        memset(fst, 0, sizeof(*fst));
        fst->rep[0] = 1U;
        fst->rep[1] = 4U;
        fst->rep[2] = 8U;

        for (;;) {
            if (pos + 3U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated block header";
                goto fail;
            }
            uint32_t bh = (uint32_t)in[pos]
                | ((uint32_t)in[pos + 1U] << 8U)
                | ((uint32_t)in[pos + 2U] << 16U);
            pos += 3U;

            bool last_blk = (bh & 1U) != 0U;
            uint32_t btype = (bh >> 1U) & 3U;
            size_t bsize = (size_t)(bh >> 3U);

            if (btype == 0U) {
                if (bsize > max_blk_out || out.len + bsize > STONE_ZSTD_MAX_DECOMPRESS
                    || bsize > in_len - pos)
                {
                    if (err_msg) *err_msg = "Zstd.decompress: invalid or truncated raw block";
                    goto fail;
                }
                if (!stone_zstd_buf_append(&out, in + pos, bsize)) {
                    if (err_msg) *err_msg = "Zstd.decompress: out of memory";
                    goto fail;
                }
                pos += bsize;
            } else if (btype == 1U) {
                if (bsize > max_blk_out || out.len + bsize > STONE_ZSTD_MAX_DECOMPRESS
                    || pos >= in_len)
                {
                    if (err_msg) *err_msg = "Zstd.decompress: invalid or truncated RLE block";
                    goto fail;
                }
                if (!stone_zstd_buf_append_rep(&out, in[pos++], bsize)) {
                    if (err_msg) *err_msg = "Zstd.decompress: out of memory";
                    goto fail;
                }
            } else if (btype == 2U) {
                if (bsize > STONE_ZSTD_BLOCK_MAX || bsize > in_len - pos) {
                    if (err_msg) *err_msg = "Zstd.decompress: invalid or truncated compressed block";
                    goto fail;
                }
                if (!stone_zstd_decode_comp_block(in + pos, bsize, fst, frame_start, max_blk_out, max_offset, &out)) {
                    if (err_msg) *err_msg = "Zstd.decompress: corrupted compressed block";
                    goto fail;
                }
                pos += bsize;
            } else {
                if (err_msg) *err_msg = "Zstd.decompress: invalid reserved Block_Type 3";
                goto fail;
            }

            if (last_blk) break;
        }

        size_t frame_len = out.len - frame_start;
        if (has_fcs && (uint64_t)frame_len != fcs) {
            if (err_msg) *err_msg = "Zstd.decompress: Frame_Content_Size mismatch";
            goto fail;
        }
        if (has_chk) {
            if (pos + 4U > in_len) {
                if (err_msg) *err_msg = "Zstd.decompress: truncated Content_Checksum";
                goto fail;
            }
            uint32_t exp_chk = stone_zstd_le32(in + pos);
            pos += 4U;
            const uint8_t *fptr = (frame_len > 0U) ? (out.data + frame_start) : (const uint8_t *)"";
            uint32_t act_chk = (uint32_t)(stone_zstd_xxh64(fptr, frame_len, 0U) & UINT64_C(0xFFFFFFFF));
            if (act_chk != exp_chk) {
                if (err_msg) *err_msg = "Zstd.decompress: XXH64 Content_Checksum mismatch";
                goto fail;
            }
        }
    }

    free(fst);
    if (!out.data) {
        out.data = (uint8_t *)malloc(1U);
        if (!out.data) {
            if (err_msg) *err_msg = "Zstd.decompress: out of memory";
            return false;
        }
    }
    *out_ptr = out.data;
    *out_len = out.len;
    return true;

fail:
    free(fst);
    free(out.data);
    return false;
}

/* --- 8. RFC 8878 Encoder --- */
typedef struct {
    StoneFseTable dtable;
    uint16_t states[64][4]; /* max count in predefined LL/OF/ML tables is 4 */
    uint8_t counts[64];
} StonePredefEnc;

static void stone_predef_enc_init(StonePredefEnc *e, const int16_t *dist, size_t n, uint8_t al) {
    memset(e, 0, sizeof(*e));
    stone_fse_build(&e->dtable, dist, n, al);
    size_t tsz = (size_t)1U << al;
    for (size_t st = 0; st < tsz; st++) {
        uint8_t sym = e->dtable.entries[st].symbol;
        e->states[sym][e->counts[sym]++] = (uint16_t)st;
    }
}

static inline void stone_predef_enc_step(
    const StonePredefEnc *e,
    uint8_t sym,
    uint16_t target,
    uint16_t *out_prev,
    uint32_t *out_bits,
    uint8_t *out_nb
) {
    uint8_t cnt = e->counts[sym];
    for (uint8_t i = 0; i < cnt; i++) {
        uint16_t st = e->states[sym][i];
        StoneFseEntry ent = e->dtable.entries[st];
        uint16_t lo = ent.baseline;
        uint16_t span = (uint16_t)(1U << ent.num_bits);
        if (target >= lo && target < (uint16_t)(lo + span)) {
            *out_prev = st;
            *out_bits = (uint32_t)(target - lo);
            *out_nb = ent.num_bits;
            return;
        }
    }
    *out_prev = 0;
    *out_bits = 0;
    *out_nb = 0;
}

typedef struct {
    uint8_t ll_code;
    uint8_t of_code;
    uint8_t ml_code;
    uint32_t ll_extra;
    uint32_t of_extra;
    uint32_t ml_extra;
} StoneEncSeq;

static inline void stone_enc_ll(uint32_t ll, uint8_t *code, uint32_t *extra) {
    if (ll < 16U) { *code = (uint8_t)ll; *extra = 0U; return; }
    for (uint8_t c = 16U; c < 36U; c++) {
        uint32_t base = stone_ll_base[c];
        uint32_t span = 1U << stone_ll_bits[c];
        if (ll < base + span) { *code = c; *extra = ll - base; return; }
    }
    *code = 35U;
    *extra = ll - stone_ll_base[35];
}

static inline void stone_enc_ml(uint32_t ml, uint8_t *code, uint32_t *extra) {
    if (ml <= 34U) { *code = (uint8_t)(ml - 3U); *extra = 0U; return; }
    for (uint8_t c = 32U; c < 53U; c++) {
        uint32_t base = stone_ml_base[c];
        uint32_t span = 1U << stone_ml_bits[c];
        if (ml < base + span) { *code = c; *extra = ml - base; return; }
    }
    *code = 52U;
    *extra = ml - stone_ml_base[52];
}

static inline void stone_enc_of(uint32_t offset_val, uint8_t *code, uint32_t *extra) {
    uint8_t c = stone_zstd_high_bit32(offset_val);
    *code = c;
    *extra = offset_val - (1U << c);
}

static inline size_t stone_zstd_hash4(const uint8_t *data, size_t pos) {
    uint32_t v = stone_zstd_le32(data + pos);
    return (size_t)(((v * 2654435761U) >> 18U) & 0x3FFFU);
}

static bool stone_zstd_push_bh(StoneZstdBuf *out, bool last, uint32_t btype, size_t bsize) {
    uint32_t bh = (last ? 1U : 0U) | (btype << 1U) | ((uint32_t)bsize << 3U);
    uint8_t b[3] = {
        (uint8_t)(bh & 0xFFU),
        (uint8_t)((bh >> 8U) & 0xFFU),
        (uint8_t)((bh >> 16U) & 0xFFU)
    };
    return stone_zstd_buf_append(out, b, 3U);
}

static bool stone_zstd_push_lits(StoneZstdBuf *dst, const uint8_t *lits, size_t n) {
    bool is_rle = false;
    if (n >= 4U) {
        is_rle = true;
        uint8_t first = lits[0];
        for (size_t i = 1; i < n; i++) {
            if (lits[i] != first) { is_rle = false; break; }
        }
    }
    uint32_t ltype = is_rle ? 1U : 0U;
    if (n < 32U) {
        if (!stone_zstd_buf_push(dst, (uint8_t)(ltype | ((uint32_t)n << 3U)))) return false;
    } else if (n < 4096U) {
        uint32_t h = ltype | (1U << 2U) | ((uint32_t)n << 4U);
        uint8_t b[2] = { (uint8_t)(h & 0xFFU), (uint8_t)((h >> 8U) & 0xFFU) };
        if (!stone_zstd_buf_append(dst, b, 2U)) return false;
    } else {
        uint32_t h = ltype | (3U << 2U) | ((uint32_t)n << 4U);
        uint8_t b[3] = {
            (uint8_t)(h & 0xFFU),
            (uint8_t)((h >> 8U) & 0xFFU),
            (uint8_t)((h >> 16U) & 0xFFU)
        };
        if (!stone_zstd_buf_append(dst, b, 3U)) return false;
    }
    if (is_rle) return stone_zstd_buf_push(dst, lits[0]);
    return stone_zstd_buf_append(dst, lits, n);
}

static void stone_zstd_find_match(
    const uint8_t *data,
    size_t blk_end,
    size_t p,
    const uint32_t *head,
    const uint32_t *prev,
    const size_t rep[3],
    size_t max_chain,
    size_t *out_len,
    size_t *out_dist
) {
    size_t best_len = 0, best_dist = 0;
    size_t max_m = blk_end - p;
    if (max_m >= 3U && p >= rep[0] && rep[0] <= STONE_ZSTD_BLOCK_MAX) {
        size_t cpos = p - rep[0];
        if (data[cpos] == data[p] && data[cpos + 1U] == data[p + 1U] && data[cpos + 2U] == data[p + 2U]) {
            size_t m = 3U;
            while (m < max_m && data[cpos + m] == data[p + m]) m++;
            best_len = m;
            best_dist = rep[0];
        }
    }
    if (p + 4U <= blk_end) {
        size_t h = stone_zstd_hash4(data, p);
        uint32_t cand = head[h];
        size_t steps = 0;
        while (cand != 0xFFFFFFFFU && steps < max_chain) {
            size_t cpos = (size_t)cand;
            size_t dist = p - cpos;
            if (dist == 0U || dist > STONE_ZSTD_BLOCK_MAX) break;
            if (data[cpos] == data[p]
                && data[cpos + 1U] == data[p + 1U]
                && data[cpos + 2U] == data[p + 2U]
                && data[cpos + 3U] == data[p + 3U])
            {
                size_t m = 4U;
                while (m < max_m && data[cpos + m] == data[p + m]) m++;
                if (m > best_len) {
                    best_len = m;
                    best_dist = dist;
                    if (best_len == max_m || best_len >= 258U) break;
                }
            }
            uint32_t next_c = prev[cpos & (STONE_ZSTD_BLOCK_MAX - 1U)];
            if (next_c >= cand) break;
            cand = next_c;
            steps++;
        }
    }
    *out_len = best_len;
    *out_dist = best_dist;
}

static bool stone_zstd_compress_buf(
    const uint8_t *in,
    size_t in_len,
    int level,
    uint8_t **out_ptr,
    size_t *out_len
) {
    int lvl = level;
    if (lvl < 1) lvl = 1;
    if (lvl > 19) lvl = 19;
    size_t max_chain = (lvl <= 1) ? 4U : (lvl <= 3) ? 12U : (lvl <= 9) ? 32U : 64U;
    bool use_lazy = (lvl >= 3);

    StoneZstdBuf out = { NULL, 0, 0 };
    if (!stone_zstd_buf_reserve(&out, (in_len < 65536U ? in_len : 65536U) + 32U)) return false;

    uint8_t magic[4] = { 0x28U, 0xB5U, 0x2FU, 0xFDU };
    if (!stone_zstd_buf_append(&out, magic, 4U)) goto fail_early;

    uint64_t len64 = (uint64_t)in_len;
    if (len64 < 256U) {
        uint8_t h[2] = { 0x24U, (uint8_t)len64 };
        if (!stone_zstd_buf_append(&out, h, 2U)) goto fail_early;
    } else if (len64 <= 65791U) {
        uint16_t v = (uint16_t)(len64 - 256U);
        uint8_t h[3] = { 0x64U, (uint8_t)(v & 0xFFU), (uint8_t)((v >> 8U) & 0xFFU) };
        if (!stone_zstd_buf_append(&out, h, 3U)) goto fail_early;
    } else if (len64 <= UINT64_C(0xFFFFFFFF)) {
        uint32_t v = (uint32_t)len64;
        uint8_t h[5] = {
            0xA4U,
            (uint8_t)(v & 0xFFU),
            (uint8_t)((v >> 8U) & 0xFFU),
            (uint8_t)((v >> 16U) & 0xFFU),
            (uint8_t)((v >> 24U) & 0xFFU)
        };
        if (!stone_zstd_buf_append(&out, h, 5U)) goto fail_early;
    } else {
        uint8_t h[9];
        h[0] = 0xE4U;
        for (size_t k = 0; k < 8U; k++) h[1U + k] = (uint8_t)((len64 >> (k * 8U)) & 0xFFU);
        if (!stone_zstd_buf_append(&out, h, 9U)) goto fail_early;
    }

    if (in_len == 0U) {
        if (!stone_zstd_push_bh(&out, true, 0U, 0U)) goto fail_early;
        uint32_t chk = (uint32_t)(stone_zstd_xxh64((const uint8_t *)"", 0U, 0U) & UINT64_C(0xFFFFFFFF));
        uint8_t cb[4] = {
            (uint8_t)(chk & 0xFFU), (uint8_t)((chk >> 8U) & 0xFFU),
            (uint8_t)((chk >> 16U) & 0xFFU), (uint8_t)((chk >> 24U) & 0xFFU)
        };
        if (!stone_zstd_buf_append(&out, cb, 4U)) goto fail_early;
        *out_ptr = out.data;
        *out_len = out.len;
        return true;
    }

    StonePredefEnc *encs = (StonePredefEnc *)malloc(3U * sizeof(StonePredefEnc));
    uint32_t *head = (uint32_t *)malloc(16384U * sizeof(uint32_t));
    uint32_t *prev = (uint32_t *)malloc(STONE_ZSTD_BLOCK_MAX * sizeof(uint32_t));
    StoneEncSeq *seqs = (StoneEncSeq *)malloc(43692U * sizeof(StoneEncSeq)); /* max 131072/3 seqs */
    StoneZstdBuf lits = { NULL, 0, 0 };
    StoneZstdBuf comp_blk = { NULL, 0, 0 };
    if (!encs || !head || !prev || !seqs) {
        free(encs); free(head); free(prev); free(seqs); free(out.data);
        return false;
    }
    stone_predef_enc_init(&encs[0], stone_ll_def_dist, 36U, 6U);
    stone_predef_enc_init(&encs[1], stone_of_def_dist, 29U, 5U);
    stone_predef_enc_init(&encs[2], stone_ml_def_dist, 53U, 6U);
    memset(head, 0xFF, 16384U * sizeof(uint32_t));
    memset(prev, 0xFF, STONE_ZSTD_BLOCK_MAX * sizeof(uint32_t));

    size_t rep[3] = { 1U, 4U, 8U };
    size_t blk_start = 0;
    bool ok = true;

    while (blk_start < in_len && ok) {
        size_t blk_end = blk_start + STONE_ZSTD_BLOCK_MAX;
        if (blk_end > in_len) blk_end = in_len;
        size_t blk_len = blk_end - blk_start;
        bool is_last = (blk_end == in_len);

        bool all_same = (blk_len >= 4U);
        uint8_t first_b = in[blk_start];
        if (all_same) {
            for (size_t i = blk_start + 1U; i < blk_end; i++) {
                if (in[i] != first_b) { all_same = false; break; }
            }
        }
        if (all_same) {
            ok = stone_zstd_push_bh(&out, is_last, 1U, blk_len)
              && stone_zstd_buf_push(&out, first_b);
            size_t ins_s = (blk_end > 64U && blk_end - 64U > blk_start) ? (blk_end - 64U) : blk_start;
            for (size_t p = ins_s; p < blk_end; p++) {
                if (p + 4U <= in_len) {
                    size_t h = stone_zstd_hash4(in, p);
                    prev[p & (STONE_ZSTD_BLOCK_MAX - 1U)] = head[h];
                    head[h] = (uint32_t)p;
                }
            }
            blk_start = blk_end;
            continue;
        }

        if (blk_len < 16U) {
            ok = stone_zstd_push_bh(&out, is_last, 0U, blk_len)
              && stone_zstd_buf_append(&out, in + blk_start, blk_len);
            blk_start = blk_end;
            continue;
        }

        size_t saved_rep[3] = { rep[0], rep[1], rep[2] };
        lits.len = 0;
        size_t nseq = 0;
        size_t pos = blk_start;
        size_t lit_anchor = blk_start;

        while (pos < blk_end && ok) {
            size_t mlen = 0, mdist = 0;
            stone_zstd_find_match(in, blk_end, pos, head, prev, rep, max_chain, &mlen, &mdist);

            if (pos + 4U <= in_len) {
                size_t h = stone_zstd_hash4(in, pos);
                prev[pos & (STONE_ZSTD_BLOCK_MAX - 1U)] = head[h];
                head[h] = (uint32_t)pos;
            }

            if (use_lazy && mlen >= 3U && mlen < 128U && pos + 1U < blk_end) {
                size_t nlen = 0, ndist = 0;
                stone_zstd_find_match(in, blk_end, pos + 1U, head, prev, rep, max_chain, &nlen, &ndist);
                if (nlen >= mlen + 2U) {
                    pos++;
                    if (pos + 4U <= in_len) {
                        size_t h = stone_zstd_hash4(in, pos);
                        prev[pos & (STONE_ZSTD_BLOCK_MAX - 1U)] = head[h];
                        head[h] = (uint32_t)pos;
                    }
                    mlen = nlen;
                    mdist = ndist;
                }
            }

            if (mlen >= 3U && mdist > 0U) {
                size_t ll = pos - lit_anchor;
                if (!stone_zstd_buf_append(&lits, in + lit_anchor, ll)) { ok = false; break; }

                uint32_t offset_val;
                if (ll > 0U) {
                    if (mdist == rep[0]) {
                        offset_val = 1U;
                    } else if (mdist == rep[1]) {
                        size_t tmp = rep[1]; rep[1] = rep[0]; rep[0] = tmp;
                        offset_val = 2U;
                    } else if (mdist == rep[2]) {
                        size_t tmp = rep[2]; rep[2] = rep[1]; rep[1] = rep[0]; rep[0] = tmp;
                        offset_val = 3U;
                    } else {
                        rep[2] = rep[1]; rep[1] = rep[0]; rep[0] = mdist;
                        offset_val = (uint32_t)(mdist + 3U);
                    }
                } else {
                    if (mdist == rep[1]) {
                        size_t tmp = rep[1]; rep[1] = rep[0]; rep[0] = tmp;
                        offset_val = 1U;
                    } else if (mdist == rep[2]) {
                        size_t tmp = rep[2]; rep[2] = rep[1]; rep[1] = rep[0]; rep[0] = tmp;
                        offset_val = 2U;
                    } else if (rep[0] > 1U && mdist == rep[0] - 1U) {
                        size_t off = rep[0] - 1U;
                        rep[2] = rep[1]; rep[1] = rep[0]; rep[0] = off;
                        offset_val = 3U;
                    } else {
                        rep[2] = rep[1]; rep[1] = rep[0]; rep[0] = mdist;
                        offset_val = (uint32_t)(mdist + 3U);
                    }
                }

                StoneEncSeq *sq = &seqs[nseq++];
                stone_enc_ll((uint32_t)ll, &sq->ll_code, &sq->ll_extra);
                stone_enc_of(offset_val, &sq->of_code, &sq->of_extra);
                stone_enc_ml((uint32_t)mlen, &sq->ml_code, &sq->ml_extra);

                size_t match_end = pos + mlen;
                size_t ins_lim = pos + 65U;
                if (ins_lim > match_end) ins_lim = match_end;
                for (size_t p = pos + 1U; p < ins_lim; p++) {
                    if (p + 4U <= in_len) {
                        size_t h = stone_zstd_hash4(in, p);
                        prev[p & (STONE_ZSTD_BLOCK_MAX - 1U)] = head[h];
                        head[h] = (uint32_t)p;
                    }
                }
                pos = match_end;
                lit_anchor = pos;
            } else {
                pos++;
            }
        }
        if (ok) ok = stone_zstd_buf_append(&lits, in + lit_anchor, blk_end - lit_anchor);

        bool emitted_comp = false;
        if (ok && nseq > 0U) {
            comp_blk.len = 0;
            ok = stone_zstd_push_lits(&comp_blk, lits.data, lits.len);
            if (ok) {
                if (nseq < 128U) {
                    ok = stone_zstd_buf_push(&comp_blk, (uint8_t)nseq);
                } else if (nseq < 32512U) {
                    uint8_t ns[2] = { (uint8_t)((nseq >> 8U) + 128U), (uint8_t)(nseq & 0xFFU) };
                    ok = stone_zstd_buf_append(&comp_blk, ns, 2U);
                } else {
                    size_t adj = nseq - 0x7F00U;
                    uint8_t ns[3] = { 255U, (uint8_t)(adj & 0xFFU), (uint8_t)((adj >> 8U) & 0xFFU) };
                    ok = stone_zstd_buf_append(&comp_blk, ns, 3U);
                }
            }
            if (ok) ok = stone_zstd_buf_push(&comp_blk, 0x00U); /* Predefined LL/OF/ML */

            if (ok) {
                StoneBwdWriter bw = { { NULL, 0, 0 }, 0U, 0U };
                StoneEncSeq last_s = seqs[nseq - 1U];
                uint16_t ll_st = encs[0].states[last_s.ll_code][0];
                uint16_t of_st = encs[1].states[last_s.of_code][0];
                uint16_t ml_st = encs[2].states[last_s.ml_code][0];

                ok = stone_bw_write(&bw, last_s.ll_extra, stone_ll_bits[last_s.ll_code])
                  && stone_bw_write(&bw, last_s.ml_extra, stone_ml_bits[last_s.ml_code])
                  && stone_bw_write(&bw, last_s.of_extra, last_s.of_code);

                for (size_t i = nseq - 1U; i > 0U && ok; i--) {
                    StoneEncSeq s = seqs[i - 1U];
                    uint16_t ll_p, ml_p, of_p;
                    uint32_t ll_u, ml_u, of_u;
                    uint8_t ll_nb, ml_nb, of_nb;
                    stone_predef_enc_step(&encs[0], s.ll_code, ll_st, &ll_p, &ll_u, &ll_nb);
                    stone_predef_enc_step(&encs[2], s.ml_code, ml_st, &ml_p, &ml_u, &ml_nb);
                    stone_predef_enc_step(&encs[1], s.of_code, of_st, &of_p, &of_u, &of_nb);
                    ll_st = ll_p; ml_st = ml_p; of_st = of_p;

                    ok = stone_bw_write(&bw, of_u, of_nb)
                      && stone_bw_write(&bw, ml_u, ml_nb)
                      && stone_bw_write(&bw, ll_u, ll_nb)
                      && stone_bw_write(&bw, s.ll_extra, stone_ll_bits[s.ll_code])
                      && stone_bw_write(&bw, s.ml_extra, stone_ml_bits[s.ml_code])
                      && stone_bw_write(&bw, s.of_extra, s.of_code);
                }

                if (ok) {
                    ok = stone_bw_write(&bw, (uint32_t)ml_st, 6U)
                      && stone_bw_write(&bw, (uint32_t)of_st, 5U)
                      && stone_bw_write(&bw, (uint32_t)ll_st, 6U)
                      && stone_bw_finish(&bw)
                      && stone_zstd_buf_append(&comp_blk, bw.buf.data, bw.buf.len);
                }
                free(bw.buf.data);
            }

            if (ok && comp_blk.len < blk_len) {
                ok = stone_zstd_push_bh(&out, is_last, 2U, comp_blk.len)
                  && stone_zstd_buf_append(&out, comp_blk.data, comp_blk.len);
                emitted_comp = true;
            }
        }

        if (ok && !emitted_comp) {
            rep[0] = saved_rep[0];
            rep[1] = saved_rep[1];
            rep[2] = saved_rep[2];
            ok = stone_zstd_push_bh(&out, is_last, 0U, blk_len)
              && stone_zstd_buf_append(&out, in + blk_start, blk_len);
        }
        blk_start = blk_end;
    }

    free(encs);
    free(head);
    free(prev);
    free(seqs);
    free(lits.data);
    free(comp_blk.data);

    if (!ok) {
        free(out.data);
        return false;
    }

    uint32_t chk = (uint32_t)(stone_zstd_xxh64(in, in_len, 0U) & UINT64_C(0xFFFFFFFF));
    uint8_t cb[4] = {
        (uint8_t)(chk & 0xFFU), (uint8_t)((chk >> 8U) & 0xFFU),
        (uint8_t)((chk >> 16U) & 0xFFU), (uint8_t)((chk >> 24U) & 0xFFU)
    };
    if (!stone_zstd_buf_append(&out, cb, 4U)) {
        free(out.data);
        return false;
    }
    *out_ptr = out.data;
    *out_len = out.len;
    return true;

fail_early:
    free(out.data);
    return false;
}

#ifdef STONE_USE_COMPRESS
STONE_RT_FN StoneVal stone_zstd_version(void) {
    return stone_str_cstr("Stone-Zstd 1.5 (RFC 8878 Standard Zstandard, pure Rust/C11, zero-deps)");
}

STONE_RT_FN StoneVal stone_zstd_compress_hex(StoneVal data_v, int64_t level) {
    size_t _tp = stone_tmp_top;
    StoneStr *ds = stone_val_to_str(data_v);
    size_t n = ds->len;
    uint8_t *in = (uint8_t *)malloc(n > 0U ? n : 1U);
    if (n > 0U && in) memcpy(in, ds->data, n);
    stone_tmp_flush(_tp);
    if (!in) stone_fail_typed("CompressionError", "Zstd.compress_hex: out of memory");

    uint8_t *out = NULL;
    size_t olen = 0;
    bool ok = stone_zstd_compress_buf(in, n, (int)level, &out, &olen);
    free(in);
    if (!ok) {
        free(out);
        stone_fail_typed("CompressionError", "Zstd.compress_hex: compression failed");
    }
    StoneVal res = stone_bytes_to_hex_str(out, olen);
    free(out);
    return res;
}

STONE_RT_FN StoneVal stone_zstd_decompress_hex(StoneVal hex_v) {
    size_t _tp = stone_tmp_top;
    StoneStr *hs = stone_val_to_str(hex_v);
    uint8_t *src = NULL;
    size_t src_len = 0;
    bool hex_ok = stone_hex_decode_raw(hs->data, hs->len, &src, &src_len);
    stone_tmp_flush(_tp);

    if (!hex_ok) {
        free(src);
        stone_fail_typed("CompressionError", "Zstd.decompress_hex: invalid hex payload");
    }

    uint8_t *dst = NULL;
    size_t out_len = 0;
    const char *err = NULL;
    bool ok = stone_zstd_decompress_buf(src, src_len, &dst, &out_len, &err);
    free(src);
    if (!ok) {
        free(dst);
        stone_fail_typed("CompressionError", err ? err : "Zstd.decompress_hex: invalid Zstandard frame");
    }

    StoneVal res = stone_str((const char *)dst, out_len);
    free(dst);
    return res;
}
#endif

#endif


/* ============================================================================
 * Stone Direct LLVM 23 Native Runtime ABI Shim (`stone_ll_*`)
 * ============================================================================ */
#include <stddef.h>

#define STONE_LL_API
#if (defined(__GNUC__) || defined(__clang__)) && !defined(_WIN32)
#define STONE_LL_WEAK __attribute__((weak))
#else
#define STONE_LL_WEAK
#endif

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__wasm__) && (UINTPTR_MAX == 0xffffffffffffffffULL)
_Static_assert(sizeof(StoneVal) == 16, "StoneVal must match LLVM %StoneVal = { i8, [7 x i8], i64 }");
_Static_assert(offsetof(StoneVal, as) == 8, "StoneVal.as must be at byte offset 8");
_Static_assert(sizeof(StoneObjHdr) == 32, "StoneObjHdr must match LLVM %StoneObjHdr");
_Static_assert(sizeof(StoneStr) == 56, "StoneStr must match LLVM %StoneBufObj");
_Static_assert(sizeof(StoneVec) == 56, "StoneVec must match LLVM %StoneBufObj");
_Static_assert(sizeof(StoneI64Vec) == 56, "StoneI64Vec must match LLVM %StoneBufObj");
_Static_assert(sizeof(StoneF64Vec) == 56, "StoneF64Vec must match LLVM %StoneBufObj");
_Static_assert(sizeof(StonePodVec) == 88, "StonePodVec must match LLVM %StonePodVec");
#endif

/* Weak default covenant operator dispatchers so stone_rt_ll links standalone
 * when a module defines no struct operator overloads. */
STONE_LL_WEAK StoneVal stone_dispatch_struct_binop(int op, StoneVal a, StoneVal b, bool *handled) {
    (void)op;
    (void)a;
    (void)b;
    if (handled) *handled = false;
    return stone_unit();
}

STONE_LL_WEAK StoneVal stone_dispatch_struct_neg(StoneVal a, bool *handled) {
    (void)a;
    if (handled) *handled = false;
    return stone_unit();
}

STONE_LL_WEAK bool stone_dispatch_struct_eq(StoneVal a, StoneVal b, bool *handled) {
    (void)a;
    (void)b;
    if (handled) *handled = false;
    return false;
}

STONE_LL_WEAK StoneVal stone_dispatch_struct_index(StoneVal a, StoneVal idx, bool *handled) {
    (void)a;
    (void)idx;
    if (handled) *handled = false;
    return stone_unit();
}

/* --- Lifecycle / Init / GC / Scope / Tmp --- */

static bool stone_ll_inited = false;

static void stone_ll_rt_init(void) {
    if (stone_ll_inited) return;
    stone_ll_inited = true;
#ifndef STONE_NO_CYCLE_GC
    {
        const char *_ngc = getenv("STONE_NO_CYCLE_GC");
        if (_ngc && _ngc[0] == '1') stone_cycle_gc_enabled = false;
    }
#endif
    atexit(stone_gc_shutdown);
}

#if (defined(__GNUC__) || defined(__clang__)) && !defined(__wasm__)
__attribute__((constructor))
static void stone_ll_auto_init(void) {
    stone_ll_rt_init();
}
#endif

STONE_LL_API void stone_ll_init(int32_t argc, char **argv) {
    stone_argc = (int)argc;
    stone_argv = argv;
    stone_ll_rt_init();
}

STONE_LL_API int64_t stone_ll_scope_top(void) {
    return (int64_t)stone_scope_top;
}

STONE_LL_API void stone_ll_scope_push(StoneVal *v) {
    if (v) stone_scope_push(v);
}

STONE_LL_API void stone_ll_scope_drop(int64_t mark) {
    stone_scope_drop(mark > 0 ? (size_t)mark : 0);
}

STONE_LL_API int64_t stone_ll_tmp_top(void) {
    return (int64_t)stone_tmp_top;
}

STONE_LL_API void stone_ll_tmp_push(const StoneVal *v) {
    if (v) stone_tmp_push_val(*v);
}

STONE_LL_API void stone_ll_tmp_flush(int64_t mark) {
    stone_tmp_flush(mark > 0 ? (size_t)mark : 0);
}

STONE_LL_API void stone_ll_gc_maybe(void) {
    stone_gc_maybe_collect();
}

STONE_LL_API void stone_ll_gc_add_global_root(StoneVal *slot) {
    if (slot) stone_gc_add_global_root(slot);
}

STONE_LL_API void stone_ll_make_immortal(const StoneVal *v) {
    if (v) stone_make_immortal(*v);
}

STONE_LL_API void stone_ll_retain(const StoneVal *v) {
    if (v) stone_retain(*v);
}

STONE_LL_API void stone_ll_release(const StoneVal *v) {
    if (v) stone_release(*v);
}

STONE_LL_API void stone_ll_assign(StoneVal *dst, const StoneVal *src) {
    if (dst && src) stone_assign(dst, *src);
}

STONE_LL_API void stone_ll_clone(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = v ? stone_clone(*v) : stone_unit();
}

STONE_LL_API void stone_ll_copy_place(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = v ? stone_copy_place(*v) : stone_unit();
}

STONE_LL_API void stone_ll_unshare_str(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = v ? stone_unshare_immortal_str(*v) : stone_unit();
}

STONE_LL_API void stone_ll_ensure_mut_str_slot(StoneVal *slot) {
    if (slot) stone_ensure_mut_str_slot(slot);
}

STONE_LL_API STONE_NORETURN void stone_ll_bounds_fail(const char *kind, int64_t idx, int64_t len) {
    stone_bounds_fail(kind ? kind : "index", idx, len > 0 ? (size_t)len : 0);
}

STONE_LL_API STONE_NORETURN void stone_ll_panic(const char *msg) {
    fprintf(stderr, "Stone panic: %s\n", msg ? msg : "");
    exit(1);
}

STONE_LL_API STONE_NORETURN void stone_ll_panic_val(const StoneVal *v) {
    stone_panic(v ? *v : stone_unit());
    exit(1);
}

/* --- Value Constructors & Extractors --- */

STONE_LL_API void stone_ll_unit(StoneVal *out) {
    if (out) *out = stone_unit();
}

STONE_LL_API void stone_ll_bool(StoneVal *out, bool b) {
    if (out) *out = stone_bool(b);
}

STONE_LL_API void stone_ll_int(StoneVal *out, int64_t i) {
    if (out) *out = stone_int(i);
}

STONE_LL_API void stone_ll_uint(StoneVal *out, uint64_t u) {
    if (out) *out = stone_uint(u);
}

STONE_LL_API void stone_ll_float(StoneVal *out, double f) {
    if (out) *out = stone_float(f);
}

STONE_LL_API void stone_ll_char(StoneVal *out, int64_t cp) {
    if (out) *out = stone_char(cp);
}

STONE_LL_API int64_t stone_ll_as_i64(const StoneVal *v) {
    return v ? stone_as_i64(*v) : 0LL;
}

STONE_LL_API uint64_t stone_ll_as_u64(const StoneVal *v) {
    return v ? stone_as_u64(*v) : 0ULL;
}

STONE_LL_API double stone_ll_as_f64(const StoneVal *v) {
    return v ? stone_as_f64(*v) : 0.0;
}

STONE_LL_API bool stone_ll_as_bool(const StoneVal *v) {
    return v ? stone_as_bool(*v) : false;
}

/* --- Dynamic Arithmetic / Compare / Format / ToStr --- */

STONE_LL_API void stone_ll_add(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_val_add(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_sub(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_val_sub(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_mul(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_val_mul(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_div(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_val_div(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_rem(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_val_rem(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_neg(StoneVal *out, const StoneVal *a) {
    if (!out) return;
    *out = stone_val_neg(a ? *a : stone_unit());
}

STONE_LL_API bool stone_ll_eq(const StoneVal *a, const StoneVal *b) {
    return stone_val_eq(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API int64_t stone_ll_cmp(const StoneVal *a, const StoneVal *b) {
    return (int64_t)stone_val_cmp(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API int64_t stone_ll_cmp_ord(const StoneVal *a, const StoneVal *b) {
    return (int64_t)stone_val_cmp_ord(a ? *a : stone_unit(), b ? *b : stone_unit());
}

STONE_LL_API void stone_ll_to_str(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = stone_to_str_method(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_i64_to_str(StoneVal *out, int64_t x) {
    if (!out) return;
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRId64, x);
    *out = stone_str(buf, n > 0 ? (size_t)n : 0);
}

STONE_LL_API void stone_ll_u64_to_str(StoneVal *out, uint64_t x) {
    if (!out) return;
    *out = stone_u64_to_str(x);
}

STONE_LL_API void stone_ll_f64_to_str(StoneVal *out, double x) {
    if (!out) return;
    *out = stone_val_to_str_val(stone_float(x));
}

STONE_LL_API void stone_ll_bool_to_str(StoneVal *out, bool b) {
    if (!out) return;
    *out = b ? stone_str("true", 4) : stone_str("false", 5);
}

STONE_LL_API void stone_ll_char_to_str(StoneVal *out, int64_t cp) {
    if (!out) return;
    *out = stone_val_to_str_val(stone_char(cp));
}

STONE_LL_API void stone_ll_fmt(StoneVal *out, const StoneVal *tmpl, const StoneVal *args, int64_t argc) {
    if (!out) return;
    *out = stone_fmt(tmpl ? *tmpl : stone_str("", 0), (StoneVal*)args, argc > 0 ? (size_t)argc : 0);
}

/* --- Strings --- */

STONE_LL_API void stone_ll_str_new(StoneVal *out, const char *data, int64_t len) {
    if (!out) return;
    *out = stone_str(data ? data : "", len > 0 ? (size_t)len : 0);
}

STONE_LL_API void stone_ll_str_with_cap(StoneVal *out, int64_t cap) {
    if (!out) return;
    *out = stone_str_with_cap(cap > 0 ? (size_t)cap : 0);
}

STONE_LL_API void stone_ll_str_lit_val(StoneVal *out, void *immortal_str_ptr) {
    if (!out) return;
    *out = stone_lit_str_val((StoneStr*)immortal_str_ptr);
}

STONE_LL_API void stone_ll_str_concat(StoneVal *out, const StoneVal *a, const StoneVal *b) {
    if (!out) return;
    *out = stone_str_concat(a ? *a : stone_str("", 0), b ? *b : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_append_raw(const StoneVal *dst, const char *data, int64_t len) {
    if (dst && dst->tag == SV_STR && dst->as.ptr && data && len > 0) {
        stone_str_append_raw((StoneStr*)dst->as.ptr, data, (size_t)len);
    }
}

STONE_LL_API void stone_ll_str_append_val(const StoneVal *dst, const StoneVal *v) {
    if (dst && dst->tag == SV_STR && dst->as.ptr && v) {
        stone_str_append_val((StoneStr*)dst->as.ptr, *v);
    }
}

STONE_LL_API void stone_ll_str_push_str(const StoneVal *dst, const StoneVal *s) {
    if (dst && s) stone_push_str(*dst, *s);
}

STONE_LL_API void stone_ll_str_push_slice_bytes(const StoneVal *dst, const StoneVal *src, int64_t a, int64_t b) {
    if (dst && src) stone_push_slice_bytes(*dst, *src, a, b);
}

STONE_LL_API void stone_ll_str_slice_bytes(StoneVal *out, const StoneVal *s, int64_t a, int64_t b) {
    if (!out) return;
    *out = s ? stone_str_slice_bytes(*s, a, b) : stone_str("", 0);
}

STONE_LL_API void stone_ll_str_slice(StoneVal *out, const StoneVal *s, int64_t a, int64_t b) {
    if (!out) return;
    *out = s ? stone_slice(*s, a, b) : stone_str("", 0);
}

STONE_LL_API int64_t stone_ll_str_byte(const StoneVal *s, int64_t idx) {
    return s ? stone_str_byte(*s, idx) : 0LL;
}

STONE_LL_API void stone_ll_str_as_bytes(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_to_bytes(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_from_utf8(StoneVal *out, const StoneVal *b) {
    if (!out) return;
    *out = stone_bytes_to_utf8(b ? *b : stone_bytes_new());
}

STONE_LL_API bool stone_ll_str_starts_with(const StoneVal *s, const StoneVal *p) {
    if (!s || !p) return false;
    return stone_str_starts_with(*s, *p);
}

STONE_LL_API bool stone_ll_str_ends_with(const StoneVal *s, const StoneVal *p) {
    if (!s || !p) return false;
    return stone_str_ends_with(*s, *p);
}

STONE_LL_API bool stone_ll_str_contains(const StoneVal *s, const StoneVal *sub) {
    if (!s || !sub) return false;
    return stone_contains(*s, *sub);
}

STONE_LL_API int64_t stone_ll_str_find_from(const StoneVal *s, const StoneVal *needle, int64_t from) {
    if (!s || !needle) return -1LL;
    return stone_bytes_find_from(*s, *needle, from);
}

STONE_LL_API void stone_ll_str_trim(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_trim(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_trim_start(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_trim_start(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_trim_end(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_trim_end(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_split(StoneVal *out, const StoneVal *s, const StoneVal *sep) {
    if (!out) return;
    *out = stone_str_split(s ? *s : stone_str("", 0), sep ? *sep : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_lines(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_lines(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_chars(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_chars(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_replace(StoneVal *out, const StoneVal *s, const StoneVal *from, const StoneVal *to) {
    if (!out) return;
    *out = stone_str_replace(
        s ? *s : stone_str("", 0),
        from ? *from : stone_str("", 0),
        to ? *to : stone_str("", 0)
    );
}

STONE_LL_API void stone_ll_str_to_lower(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_to_lower(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_to_upper(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_str_to_upper(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_parse_i64(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_parse_i64(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_parse_f64(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_parse_f64(s ? *s : stone_str("", 0));
}

STONE_LL_API void stone_ll_str_repeat(StoneVal *out, const StoneVal *s, int64_t n) {
    if (!out) return;
    *out = stone_str_repeat(s ? *s : stone_str("", 0), n);
}

STONE_LL_API void stone_ll_str_join(StoneVal *out, const StoneVal *vec, const StoneVal *sep) {
    if (!out) return;
    *out = stone_vec_join(vec ? *vec : stone_vec_new(), sep ? *sep : stone_str("", 0));
}

STONE_LL_API int64_t stone_ll_str_char_count(const StoneVal *s) {
    return s ? stone_str_char_count(*s) : 0LL;
}

STONE_LL_API void stone_ll_str_char_at(StoneVal *out, const StoneVal *s, int64_t idx) {
    if (!out) return;
    size_t _tp = stone_tmp_top;
    StoneStr *st = (s && s->tag == SV_STR && s->as.ptr)
        ? (StoneStr*)s->as.ptr
        : stone_val_to_str(s ? *s : stone_str("", 0));
    StoneVal res = stone_str_char_at(st, idx);
    stone_tmp_flush(_tp);
    *out = res;
}

STONE_LL_API const char *stone_ll_str_cstr(const StoneVal *s) {
    if (!s) return "";
    if (s->tag == SV_STR && s->as.ptr) {
        StoneStr *st = (StoneStr*)s->as.ptr;
        return st->data ? st->data : "";
    }
    StoneStr *st = stone_val_to_str(*s);
    return (st && st->data) ? st->data : "";
}

/* --- Vectors (Generic, I64, F64, POD) & Bytes --- */

static StoneVal stone_ll_default_pod_box(const void *elem) {
    (void)elem;
    return stone_unit();
}

static void stone_ll_default_pod_unbox(StoneVal v, void *out) {
    (void)v;
    (void)out;
}

STONE_LL_API void stone_ll_vec_new(StoneVal *out) {
    if (out) *out = stone_vec_new();
}

STONE_LL_API void stone_ll_vec_with_cap(StoneVal *out, int64_t cap) {
    if (out) *out = stone_vec_with_cap(cap > 0 ? (size_t)cap : 0);
}

STONE_LL_API void stone_ll_i64vec_new(StoneVal *out) {
    if (out) *out = stone_i64vec_new();
}

STONE_LL_API void stone_ll_i64vec_with_cap(StoneVal *out, int64_t cap) {
    if (out) *out = stone_i64vec_with_cap(cap > 0 ? (size_t)cap : 0);
}

STONE_LL_API void stone_ll_f64vec_new(StoneVal *out) {
    if (out) *out = stone_f64vec_new();
}

STONE_LL_API void stone_ll_f64vec_with_cap(StoneVal *out, int64_t cap) {
    if (out) *out = stone_f64vec_with_cap(cap > 0 ? (size_t)cap : 0);
}

STONE_LL_API void stone_ll_podvec_new(
    StoneVal *out,
    const char *type_name,
    int64_t elem_size,
    int64_t cap,
    void *box_fn,
    void *unbox_fn
) {
    if (!out) return;
    size_t es = elem_size > 0 ? (size_t)elem_size : 1;
    size_t c = cap > 0 ? (size_t)cap : 8;
    union { void *p; StonePodBoxFn f; } bconv;
    union { void *p; StonePodUnboxFn f; } uconv;
    bconv.p = box_fn;
    uconv.p = unbox_fn;
    StonePodBoxFn bf = box_fn ? bconv.f : stone_ll_default_pod_box;
    StonePodUnboxFn uf = unbox_fn ? uconv.f : stone_ll_default_pod_unbox;
    *out = stone_podvec_with_cap(type_name ? type_name : "Pod", es, bf, uf, c);
}

STONE_LL_API void stone_ll_bytes_new(StoneVal *out) {
    if (out) *out = stone_bytes_new();
}

STONE_LL_API void stone_ll_bytes_with_cap(StoneVal *out, int64_t cap) {
    if (!out) return;
    size_t c = cap > 0 ? (size_t)cap : 16;
    StoneBytes *b = stone_bytes_alloc(c, false);
    StoneVal v;
    v.tag = SV_BYTES;
    v.as.ptr = b;
    *out = v;
}

STONE_LL_API int64_t stone_ll_len(const StoneVal *v) {
    return v ? stone_len(*v) : 0LL;
}

STONE_LL_API bool stone_ll_is_empty(const StoneVal *v) {
    return !v || stone_len(*v) == 0;
}

STONE_LL_API void stone_ll_push(const StoneVal *col, const StoneVal *item) {
    if (col && item) stone_push(*col, *item);
}

STONE_LL_API void stone_ll_i64vec_push(const StoneVal *v, int64_t x) {
    if (v) stone_i64vec_push(*v, x);
}

STONE_LL_API void stone_ll_f64vec_push(const StoneVal *v, double x) {
    if (v) stone_f64vec_push(*v, x);
}

STONE_LL_API void stone_ll_podvec_push(const StoneVal *v, const void *elem_ptr) {
    if (v && elem_ptr) stone_podvec_push_raw(*v, elem_ptr);
}

STONE_LL_API void stone_ll_bytes_push(const StoneVal *v, int64_t b) {
    if (v) stone_bytes_push(*v, (uint8_t)(b & 0xff));
}

STONE_LL_API void stone_ll_pop(StoneVal *out, const StoneVal *col) {
    if (!out) return;
    *out = col ? stone_pop(*col) : stone_none();
}

STONE_LL_API void stone_ll_clear(const StoneVal *col) {
    if (col) stone_clear(*col);
}

STONE_LL_API void stone_ll_reverse(StoneVal *out, const StoneVal *col) {
    if (!out) return;
    *out = col ? stone_reverse(*col) : stone_unit();
}

STONE_LL_API void stone_ll_extend(const StoneVal *dst, const StoneVal *src) {
    if (dst && src) stone_extend(*dst, *src);
}

STONE_LL_API void stone_ll_vec_resize(const StoneVal *v, int64_t n, const StoneVal *fill) {
    if (v && fill) stone_vec_resize(*v, n, *fill);
}

STONE_LL_API void stone_ll_vec_truncate(const StoneVal *v, int64_t n) {
    if (v) stone_vec_truncate(*v, n);
}

STONE_LL_API void stone_ll_vec_get_checked(StoneVal *out, const StoneVal *v, int64_t idx) {
    if (!out) return;
    *out = stone_vec_get_checked(v ? *v : stone_unit(), stone_int(idx));
}

STONE_LL_API void stone_ll_vec_set_checked(const StoneVal *v, int64_t idx, const StoneVal *val) {
    if (v && val) stone_index_set_checked(*v, stone_int(idx), *val);
}

STONE_LL_API int64_t stone_ll_i64vec_get_checked(const StoneVal *v, int64_t idx) {
    return v ? stone_int_vec_get_checked(*v, idx) : 0LL;
}

STONE_LL_API void stone_ll_i64vec_set_checked(const StoneVal *v, int64_t idx, int64_t val) {
    if (v) stone_int_vec_set_checked(*v, idx, val);
}

STONE_LL_API double stone_ll_f64vec_get_checked(const StoneVal *v, int64_t idx) {
    return v ? stone_f64vec_get_checked(*v, idx) : 0.0;
}

STONE_LL_API void stone_ll_f64vec_set_checked(const StoneVal *v, int64_t idx, double val) {
    if (v) stone_f64vec_set_checked(*v, idx, val);
}

STONE_LL_API void *stone_ll_podvec_ptr_checked(const StoneVal *v, int64_t idx) {
    if (!v || v->tag != SV_PODVEC || !v->as.ptr) {
        stone_invariant_fail("expected PodVec");
    }
    StonePodVec *pv = (StonePodVec*)v->as.ptr;
    if (STONE_UNLIKELY((uint64_t)idx >= (uint64_t)pv->len)) {
        stone_bounds_fail("Vec<Pod>", idx, pv->len);
    }
    return (void*)(pv->data + (size_t)idx * pv->elem_size);
}

STONE_LL_API void stone_ll_podvec_set_checked(const StoneVal *v, int64_t idx, const void *elem_ptr) {
    if (!v || v->tag != SV_PODVEC || !v->as.ptr || !elem_ptr) {
        stone_invariant_fail("expected PodVec");
    }
    StonePodVec *pv = (StonePodVec*)v->as.ptr;
    if (STONE_UNLIKELY((uint64_t)idx >= (uint64_t)pv->len)) {
        stone_bounds_fail("Vec<Pod>", idx, pv->len);
    }
    memcpy(pv->data + (size_t)idx * pv->elem_size, elem_ptr, pv->elem_size);
}

STONE_LL_API int64_t stone_ll_bytes_get_checked(const StoneVal *v, int64_t idx) {
    return v ? stone_bytes_get_checked(*v, idx) : 0LL;
}

STONE_LL_API void stone_ll_bytes_set_checked(const StoneVal *v, int64_t idx, int64_t val) {
    if (v) stone_bytes_set_checked(*v, idx, val);
}

STONE_LL_API void stone_ll_vec_slice(StoneVal *out, const StoneVal *v, int64_t a, int64_t b) {
    if (!out) return;
    *out = v ? stone_slice(*v, a, b) : stone_vec_new();
}

STONE_LL_API void stone_ll_vec_sort(const StoneVal *v) {
    if (v) stone_vec_sort(*v);
}

STONE_LL_API void stone_ll_vec_sort_by(const StoneVal *v, const StoneVal *cl) {
    if (v && cl) stone_vec_sort_by(*v, *cl);
}

STONE_LL_API void stone_ll_vec_map(StoneVal *out, const StoneVal *v, const StoneVal *cl) {
    if (!out) return;
    *out = (v && cl) ? stone_vec_map(*v, *cl) : stone_vec_new();
}

STONE_LL_API void stone_ll_vec_filter(StoneVal *out, const StoneVal *v, const StoneVal *cl) {
    if (!out) return;
    *out = (v && cl) ? stone_vec_filter(*v, *cl) : stone_vec_new();
}

STONE_LL_API void stone_ll_vec_fold(StoneVal *out, const StoneVal *v, const StoneVal *init, const StoneVal *cl) {
    if (!out) return;
    *out = (v && init && cl) ? stone_vec_fold(*v, *init, *cl) : (init ? *init : stone_unit());
}

STONE_LL_API bool stone_ll_vec_contains(const StoneVal *v, const StoneVal *item) {
    if (!v || !item) return false;
    return stone_contains(*v, *item);
}

STONE_LL_API void stone_ll_vec_first(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = v ? stone_vec_first(*v) : stone_none();
}

STONE_LL_API void stone_ll_vec_last(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = v ? stone_vec_last(*v) : stone_none();
}

STONE_LL_API void stone_ll_index_get(StoneVal *out, const StoneVal *base, const StoneVal *idx) {
    if (!out) return;
    *out = stone_vec_get_checked(base ? *base : stone_unit(), idx ? *idx : stone_int(0));
}

STONE_LL_API void stone_ll_index_set(const StoneVal *base, const StoneVal *idx, const StoneVal *val) {
    if (base && idx && val) stone_index_set_checked(*base, *idx, *val);
}

STONE_LL_API void stone_ll_range_new(StoneVal *out, int64_t start, int64_t end, bool inclusive) {
    if (out) *out = stone_range(start, end, inclusive);
}

STONE_LL_API int64_t stone_ll_iter_len(const StoneVal *col) {
    return col ? stone_iter_len(*col) : 0LL;
}

STONE_LL_API void stone_ll_iter_get(StoneVal *out, const StoneVal *col, int64_t idx) {
    if (!out) return;
    *out = col ? stone_iter_get(*col, idx) : stone_unit();
}

/* --- Maps & Sets --- */

STONE_LL_API void stone_ll_map_new(StoneVal *out) {
    if (out) *out = stone_map_new();
}

STONE_LL_API void stone_ll_set_new(StoneVal *out) {
    if (out) *out = stone_set_new();
}

STONE_LL_API void stone_ll_map_insert(StoneVal *out, const StoneVal *m, const StoneVal *k, const StoneVal *v) {
    StoneVal res = (m && k && v) ? stone_insert2(*m, *k, *v) : stone_unit();
    if (out) *out = res;
}

STONE_LL_API void stone_ll_map_get(StoneVal *out, const StoneVal *m, const StoneVal *k) {
    if (!out) return;
    *out = (m && k) ? stone_get(*m, *k) : stone_none();
}

STONE_LL_API void stone_ll_map_get_or(StoneVal *out, const StoneVal *m, const StoneVal *k, const StoneVal *def) {
    if (!out) return;
    *out = (m && k) ? stone_map_get_or(*m, *k, def ? *def : stone_unit()) : (def ? *def : stone_unit());
}

STONE_LL_API bool stone_ll_map_contains_key(const StoneVal *m, const StoneVal *k) {
    if (!m || !k) return false;
    return stone_contains(*m, *k);
}

STONE_LL_API void stone_ll_map_remove(StoneVal *out, const StoneVal *m, const StoneVal *k) {
    StoneVal res = (m && k) ? stone_remove(*m, *k) : stone_none();
    if (out) *out = res;
}

STONE_LL_API void stone_ll_map_keys(StoneVal *out, const StoneVal *m) {
    if (!out) return;
    *out = m ? stone_map_keys(*m) : stone_vec_new();
}

STONE_LL_API void stone_ll_map_values(StoneVal *out, const StoneVal *m) {
    if (!out) return;
    *out = m ? stone_map_values(*m) : stone_vec_new();
}

STONE_LL_API void stone_ll_map_entries(StoneVal *out, const StoneVal *m) {
    if (!out) return;
    *out = m ? stone_map_entries(*m) : stone_vec_new();
}

STONE_LL_API bool stone_ll_set_insert(const StoneVal *s, const StoneVal *k) {
    if (!s || !k) return false;
    return stone_set_insert(*s, *k);
}

STONE_LL_API bool stone_ll_set_contains(const StoneVal *s, const StoneVal *k) {
    if (!s || !k) return false;
    return stone_contains(*s, *k);
}

STONE_LL_API bool stone_ll_set_remove(const StoneVal *s, const StoneVal *k) {
    if (!s || !k || s->tag != SV_SET || !s->as.ptr) return false;
    return stone_map_remove_raw((StoneMap*)s->as.ptr, *k, NULL);
}

/* --- Structs, Tuples, Enums, Option, Result --- */

STONE_LL_API void stone_ll_struct_new(
    StoneVal *out,
    const char *type_name,
    const char **field_names,
    const StoneVal *vals,
    int64_t n
) {
    if (!out) return;
    *out = stone_struct_new(type_name ? type_name : "Struct", field_names, (StoneVal*)vals, n > 0 ? (size_t)n : 0);
}

STONE_LL_API void stone_ll_struct_get(StoneVal *out, const StoneVal *s, const char *field) {
    if (!out) return;
    *out = (s && field) ? stone_struct_get(*s, field) : stone_unit();
}

STONE_LL_API void stone_ll_struct_get_at(StoneVal *out, const StoneVal *s, int64_t idx, const char *field) {
    if (!out) return;
    *out = (s && field) ? stone_struct_get_at(*s, idx > 0 ? (size_t)idx : 0, field) : stone_unit();
}

STONE_LL_API int64_t stone_ll_struct_get_i64_at(const StoneVal *s, int64_t idx, const char *field) {
    return (s && field) ? stone_struct_get_i64_at(*s, idx > 0 ? (size_t)idx : 0, field) : 0LL;
}

STONE_LL_API uint64_t stone_ll_struct_get_u64_at(const StoneVal *s, int64_t idx, const char *field) {
    return (s && field) ? stone_struct_get_u64_at(*s, idx > 0 ? (size_t)idx : 0, field) : 0ULL;
}

STONE_LL_API double stone_ll_struct_get_f64_at(const StoneVal *s, int64_t idx, const char *field) {
    return (s && field) ? stone_struct_get_f64_at(*s, idx > 0 ? (size_t)idx : 0, field) : 0.0;
}

STONE_LL_API bool stone_ll_struct_get_bool_at(const StoneVal *s, int64_t idx, const char *field) {
    return (s && field) ? stone_struct_get_bool_at(*s, idx > 0 ? (size_t)idx : 0, field) : false;
}

STONE_LL_API void stone_ll_struct_set(const StoneVal *s, const char *field, const StoneVal *val) {
    if (s && field && val) stone_struct_set(*s, field, *val);
}

STONE_LL_API void stone_ll_struct_set_at(const StoneVal *s, int64_t idx, const char *field, const StoneVal *val) {
    if (s && field && val) stone_struct_set_at(*s, idx > 0 ? (size_t)idx : 0, field, *val);
}

STONE_LL_API void stone_ll_tuple_new(StoneVal *out, const StoneVal *vals, int64_t n) {
    if (!out) return;
    *out = stone_tuple((StoneVal*)vals, n > 0 ? (size_t)n : 0);
}

STONE_LL_API void stone_ll_tuple_get(StoneVal *out, const StoneVal *t, int64_t idx) {
    if (!out) return;
    *out = t ? stone_tuple_get(*t, idx > 0 ? (size_t)idx : 0) : stone_unit();
}

STONE_LL_API void stone_ll_tuple_set(const StoneVal *t, int64_t idx, const StoneVal *val) {
    if (t && val) stone_tuple_set(*t, idx > 0 ? (size_t)idx : 0, *val);
}

STONE_LL_API void stone_ll_enum_new(
    StoneVal *out,
    const char *ename,
    const char *vname,
    const char **fnames,
    const StoneVal *vals,
    int64_t n
) {
    if (!out) return;
    *out = stone_enum(
        ename ? ename : "Enum",
        vname ? vname : "",
        fnames,
        (StoneVal*)vals,
        n > 0 ? (size_t)n : 0
    );
}

STONE_LL_API bool stone_ll_enum_is(const StoneVal *v, const char *vname) {
    if (!v || !vname) return false;
    return stone_enum_is(*v, vname);
}

STONE_LL_API void stone_ll_enum_field(StoneVal *out, const StoneVal *v, int64_t idx) {
    if (!out) return;
    *out = v ? stone_enum_arg(*v, idx > 0 ? (size_t)idx : 0) : stone_unit();
}

STONE_LL_API void stone_ll_some(StoneVal *out, const StoneVal *v) {
    if (out) *out = stone_some(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_none(StoneVal *out) {
    if (out) *out = stone_none();
}

STONE_LL_API void stone_ll_ok(StoneVal *out, const StoneVal *v) {
    if (out) *out = stone_ok(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_err(StoneVal *out, const StoneVal *e) {
    if (out) *out = stone_err(e ? *e : stone_unit());
}

STONE_LL_API bool stone_ll_is_some(const StoneVal *v) {
    return v ? stone_enum_is(*v, "Some") : false;
}

STONE_LL_API bool stone_ll_is_none(const StoneVal *v) {
    return v ? stone_enum_is(*v, "None") : false;
}

STONE_LL_API bool stone_ll_is_ok(const StoneVal *v) {
    return v ? stone_enum_is(*v, "Ok") : false;
}

STONE_LL_API bool stone_ll_is_err(const StoneVal *v) {
    return v ? stone_enum_is(*v, "Err") : false;
}

STONE_LL_API void stone_ll_unwrap(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = stone_unwrap(v ? *v : stone_none());
}

STONE_LL_API void stone_ll_unwrap_or(StoneVal *out, const StoneVal *v, const StoneVal *def) {
    if (!out) return;
    *out = stone_unwrap_or(v ? *v : stone_none(), def ? *def : stone_unit());
}

STONE_LL_API void stone_ll_unwrap_err(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = stone_unwrap_err(v ? *v : stone_none());
}

STONE_LL_API void stone_ll_expect(StoneVal *out, const StoneVal *v, const StoneVal *msg) {
    if (!out) return;
    *out = stone_expect(v ? *v : stone_none(), msg ? *msg : stone_str("", 0));
}

STONE_LL_API void stone_ll_propagate(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = stone_propagate(v ? *v : stone_none());
}

/* --- Closures & Parallelism --- */

typedef void (*StoneLlClosureFn)(StoneVal *out, const StoneVal *env, const StoneVal *args, int64_t argc);

static StoneVal stone_ll_closure_trampoline(StoneVal *_env, StoneVal *_args, size_t _argc) {
    union { uintptr_t u; StoneLlClosureFn f; } conv;
    conv.u = (uintptr_t)(uint64_t)_env[0].as.i;
    StoneVal res = stone_unit();
    conv.f(&res, _env + 1, _args, (int64_t)_argc);
    return res;
}

STONE_LL_API void stone_ll_closure_new(
    StoneVal *out,
    void *ll_fn,
    const StoneVal *env,
    int64_t env_len,
    bool borrowed
) {
    if (!out) return;
    size_t n = env_len > 0 ? (size_t)env_len : 0;
    StoneVal stack_env[16];
    StoneVal *full_env = (n + 1 <= 16) ? stack_env : (StoneVal*)malloc(sizeof(StoneVal) * (n + 1));
    full_env[0] = stone_int((int64_t)(uint64_t)(uintptr_t)ll_fn);
    if (n > 0 && env) {
        memcpy(full_env + 1, env, sizeof(StoneVal) * n);
    }
    *out = borrowed
        ? stone_closure_new_borrowed(stone_ll_closure_trampoline, full_env, n + 1)
        : stone_closure_new(stone_ll_closure_trampoline, full_env, n + 1);
    if (full_env != stack_env) free(full_env);
}

STONE_LL_API void stone_ll_closure_call(StoneVal *out, const StoneVal *cl, const StoneVal *args, int64_t argc) {
    StoneVal res = stone_closure_call(cl ? *cl : stone_unit(), (StoneVal*)args, argc > 0 ? (size_t)argc : 0);
    if (out) *out = res;
}

STONE_LL_API int64_t stone_ll_parallel_num_threads(void) {
#ifdef STONE_THREADS
    return stone_parallel_num_threads();
#else
    return 1LL;
#endif
}

STONE_LL_API int64_t stone_ll_parallel_reduce_i64(int64_t start, int64_t end, const StoneVal *cl) {
    if (!cl || end <= start || cl->tag != SV_CLOSURE) return 0LL;
#ifdef STONE_THREADS
    return stone_parallel_reduce_i64(start, end, *cl);
#else
    int64_t acc = 0;
    StoneClosure *c = (StoneClosure*)cl->as.ptr;
    for (int64_t i = start; i < end; i++) {
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_int(i);
        StoneVal res = c->fn(c->env, &arg, 1);
        acc = (int64_t)((uint64_t)acc + (uint64_t)stone_as_i64(res));
        stone_tmp_flush(_tp);
    }
    return acc;
#endif
}

STONE_LL_API double stone_ll_parallel_reduce_f64(int64_t start, int64_t end, const StoneVal *cl) {
    if (!cl || end <= start || cl->tag != SV_CLOSURE) return 0.0;
#ifdef STONE_THREADS
    return stone_parallel_reduce_f64(start, end, *cl);
#else
    double acc = 0.0;
    StoneClosure *c = (StoneClosure*)cl->as.ptr;
    for (int64_t i = start; i < end; i++) {
        size_t _tp = stone_tmp_top;
        StoneVal arg = stone_int(i);
        StoneVal res = c->fn(c->env, &arg, 1);
        acc += stone_as_f64(res);
        stone_tmp_flush(_tp);
    }
    return acc;
#endif
}

STONE_LL_API void stone_ll_parallel_chunk_collect(StoneVal *out, int64_t total, int64_t chunks, const StoneVal *cl) {
    if (!out) return;
    if (!cl || total <= 0 || cl->tag != SV_CLOSURE) {
        *out = stone_vec_new();
        return;
    }
#ifdef STONE_THREADS
    *out = stone_parallel_chunk_collect(total, chunks, *cl);
#else
    int64_t actual_chunks = chunks > 0 ? chunks : 1;
    if (actual_chunks > total) actual_chunks = total;
    size_t nc = (size_t)actual_chunks;
    StoneClosure *c = (StoneClosure*)cl->as.ptr;
    StoneVal *results = (StoneVal*)calloc(nc, sizeof(StoneVal));
    if (!results) {
        *out = stone_vec_new();
        return;
    }
    uint64_t q = (uint64_t)total / (uint64_t)nc;
    uint64_t r = (uint64_t)total % (uint64_t)nc;
    for (size_t ci = 0; ci < nc; ci++) {
        uint64_t lo = (uint64_t)ci * q + ((uint64_t)ci < r ? (uint64_t)ci : r);
        uint64_t hi = lo + q + ((uint64_t)ci < r ? 1ULL : 0ULL);
        size_t _tp = stone_tmp_top;
        StoneVal args[2] = { stone_int((int64_t)lo), stone_int((int64_t)hi) };
        StoneVal res = c->fn(c->env, args, 2);
        stone_retain(res);
        stone_tmp_flush(_tp);
        results[ci] = res;
    }
    bool all_f64 = true, all_i64 = true, all_pod = true;
    StonePodVec *pod_proto = NULL;
    size_t total_elems = 0;
    for (size_t ci = 0; ci < nc; ci++) {
        StoneVal cv = results[ci];
        if (cv.tag == SV_F64VEC) {
            all_i64 = false; all_pod = false;
            total_elems += ((StoneF64Vec*)cv.as.ptr)->len;
        } else if (cv.tag == SV_I64VEC) {
            all_f64 = false; all_pod = false;
            total_elems += ((StoneI64Vec*)cv.as.ptr)->len;
        } else if (cv.tag == SV_PODVEC) {
            all_f64 = false; all_i64 = false;
            StonePodVec *pv = (StonePodVec*)cv.as.ptr;
            if (!pod_proto) pod_proto = pv;
            else if (pod_proto->elem_size != pv->elem_size || pod_proto->box_elem != pv->box_elem) all_pod = false;
            total_elems += pv->len;
        } else if (cv.tag == SV_VEC) {
            all_f64 = false; all_i64 = false; all_pod = false;
            total_elems += ((StoneVec*)cv.as.ptr)->len;
        } else {
            all_f64 = false; all_i64 = false; all_pod = false;
            total_elems += 1;
        }
    }
    StoneVal merged;
    if (all_pod && pod_proto) {
        merged = stone_podvec_with_cap(pod_proto->type_name, pod_proto->elem_size, pod_proto->box_elem, pod_proto->unbox_elem, total_elems > 0 ? total_elems : 1);
        StonePodVec *ov = (StonePodVec*)merged.as.ptr;
        size_t pos = 0;
        for (size_t ci = 0; ci < nc; ci++) {
            StonePodVec *pv = (StonePodVec*)results[ci].as.ptr;
            if (pv->len > 0) {
                memcpy(ov->data + pos * ov->elem_size, pv->data, pv->len * ov->elem_size);
                pos += pv->len;
            }
        }
        ov->len = pos;
    } else if (all_f64) {
        merged = stone_f64vec_with_cap(total_elems > 0 ? total_elems : 1);
        StoneF64Vec *ov = (StoneF64Vec*)merged.as.ptr;
        size_t pos = 0;
        for (size_t ci = 0; ci < nc; ci++) {
            StoneF64Vec *fv = (StoneF64Vec*)results[ci].as.ptr;
            if (fv->len > 0) {
                memcpy(ov->data + pos, fv->data, fv->len * sizeof(double));
                pos += fv->len;
            }
        }
        ov->len = pos;
    } else if (all_i64) {
        merged = stone_i64vec_with_cap(total_elems > 0 ? total_elems : 1);
        StoneI64Vec *ov = (StoneI64Vec*)merged.as.ptr;
        size_t pos = 0;
        for (size_t ci = 0; ci < nc; ci++) {
            StoneI64Vec *iv = (StoneI64Vec*)results[ci].as.ptr;
            if (iv->len > 0) {
                memcpy(ov->data + pos, iv->data, iv->len * sizeof(int64_t));
                pos += iv->len;
            }
        }
        ov->len = pos;
    } else {
        merged = stone_vec_with_cap(total_elems > 0 ? total_elems : 1);
        for (size_t ci = 0; ci < nc; ci++) {
            StoneVal cv = results[ci];
            if (stone_is_any_vec(cv.tag)) {
                size_t clen = stone_any_vec_len(cv);
                for (size_t j = 0; j < clen; j++) {
                    size_t _tp = stone_tmp_top;
                    stone_vec_push(merged, stone_any_vec_get_val(cv, j));
                    stone_tmp_flush(_tp);
                }
            } else {
                stone_vec_push(merged, cv);
            }
        }
    }
    for (size_t ci = 0; ci < nc; ci++) stone_release(results[ci]);
    free(results);
    *out = merged;
#endif
}

/* --- Offices: Stdio, Fs, Env, Clock, Process, Random, Json --- */

STONE_LL_API void stone_ll_println(const StoneVal *v) {
    stone_println(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_print(const StoneVal *v) {
    stone_print(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_eprintln(const StoneVal *v) {
    stone_eprintln(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_eprint(const StoneVal *v) {
    stone_eprint(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_read_line(StoneVal *out) {
    if (out) *out = stone_stdio_read_line();
}

STONE_LL_API void stone_ll_fs_read_text(StoneVal *out, const StoneVal *path) {
    StoneVal res = stone_fs_read_text(path ? *path : stone_str("", 0));
    if (out) *out = res;
}

STONE_LL_API void stone_ll_fs_write_text(StoneVal *out, const StoneVal *path, const StoneVal *content) {
    bool ok = stone_fs_write_text(path ? *path : stone_str("", 0), content ? *content : stone_str("", 0));
    if (out) *out = stone_bool(ok);
}

STONE_LL_API void stone_ll_fs_append_text(StoneVal *out, const StoneVal *path, const StoneVal *content) {
    bool ok = stone_fs_append_text(path ? *path : stone_str("", 0), content ? *content : stone_str("", 0));
    if (out) *out = stone_bool(ok);
}

STONE_LL_API void stone_ll_fs_read_bytes(StoneVal *out, const StoneVal *path) {
    StoneVal res = stone_fs_read_bytes(path ? *path : stone_str("", 0));
    if (out) *out = res;
}

STONE_LL_API void stone_ll_fs_write_bytes(StoneVal *out, const StoneVal *path, const StoneVal *bytes) {
    bool ok = stone_fs_write_bytes(path ? *path : stone_str("", 0), bytes ? *bytes : stone_bytes_new());
    if (out) *out = stone_bool(ok);
}

STONE_LL_API bool stone_ll_fs_exists(const StoneVal *path) {
    return path ? stone_fs_exists(*path) : false;
}

STONE_LL_API bool stone_ll_fs_is_dir(const StoneVal *path) {
    return path ? stone_fs_is_dir(*path) : false;
}

STONE_LL_API bool stone_ll_fs_is_file(const StoneVal *path) {
    return path ? stone_fs_is_file(*path) : false;
}

STONE_LL_API void stone_ll_fs_mkdir_all(StoneVal *out, const StoneVal *path) {
    bool ok = path ? stone_fs_mkdir_all(*path) : false;
    if (out) *out = stone_bool(ok);
}

STONE_LL_API void stone_ll_fs_remove(StoneVal *out, const StoneVal *path) {
    bool ok = path ? stone_fs_remove(*path) : false;
    if (out) *out = stone_bool(ok);
}

STONE_LL_API bool stone_ll_fs_rename(const StoneVal *old_path, const StoneVal *new_path) {
    if (!old_path || !new_path) return false;
    return stone_fs_rename(*old_path, *new_path);
}

STONE_LL_API void stone_ll_fs_list_dir(StoneVal *out, const StoneVal *path) {
    if (!out) return;
    *out = path ? stone_fs_list_dir(*path) : stone_vec_new();
}

STONE_LL_API void stone_ll_memfs_push(const char *root) {
    stone_memfs_push(root);
}

STONE_LL_API void stone_ll_memfs_pop(void) {
    stone_memfs_pop();
}

STONE_LL_API void stone_ll_env_args(StoneVal *out) {
    if (out) *out = stone_env_args();
}

STONE_LL_API void stone_ll_env_var(StoneVal *out, const StoneVal *name) {
    if (!out) return;
    *out = name ? stone_env_get(*name) : stone_none();
}

STONE_LL_API void stone_ll_env_set(const StoneVal *name, const StoneVal *val) {
    if (name && val) stone_env_set(*name, *val);
}

STONE_LL_API void stone_ll_env_cwd(StoneVal *out) {
    if (out) *out = stone_env_cwd();
}

STONE_LL_API int64_t stone_ll_clock_monotonic_ns(void) {
    return stone_clock_monotonic_ns();
}

STONE_LL_API int64_t stone_ll_clock_unix_ms(void) {
    return stone_clock_now_ms();
}

STONE_LL_API void stone_ll_clock_sleep_ms(int64_t ms) {
    stone_clock_sleep_ms(ms);
}

STONE_LL_API void stone_ll_clock_push_fixed(int64_t ms) {
    stone_clock_push_fixed(ms);
}

STONE_LL_API void stone_ll_clock_pop_fixed(void) {
    stone_clock_pop_fixed();
}

STONE_LL_API void stone_ll_clock_advance_ms(int64_t delta_ms) {
    stone_clock_advance_ms(delta_ms);
}

STONE_LL_API STONE_NORETURN void stone_ll_process_exit(int64_t code) {
    exit((int)code);
}

STONE_LL_API int64_t stone_ll_rand_seed_new(int64_t seed) {
    stone_rng_state = (seed != 0) ? (uint64_t)seed : 0x243f6a8885a308d3ULL;
    return seed;
}

STONE_LL_API uint64_t stone_ll_rand_next_u64(void) {
    return (uint64_t)stone_rand_i64();
}

STONE_LL_API void stone_ll_json_encode(StoneVal *out, const StoneVal *v) {
    if (!out) return;
    *out = stone_json_encode(v ? *v : stone_unit());
}

STONE_LL_API void stone_ll_json_decode(StoneVal *out, const StoneVal *s) {
    if (!out) return;
    *out = stone_json_decode(s ? *s : stone_str("null", 4));
}

/* --- Try / Catch / Throw (C-side setjmp trampoline + low-level frame API) --- */

typedef void (*StoneLlTryBodyFn)(void *ctx, StoneVal *out_val);

STONE_LL_API bool stone_ll_try_invoke(void *body_fn, void *ctx, StoneVal *out_val, StoneVal *out_err) {
    StoneVal * volatile v_out_err = out_err;
    StoneTryFrame frame;
    frame.error = stone_unit();
    frame.saved_scope_top = stone_scope_top;
    frame.saved_tmp_top = stone_tmp_top;
    frame.saved_unwind_top = stone_unwind_top;
    frame.prev = stone_try_top;
    stone_try_top = &frame;
    if (setjmp(frame.buf) == 0) {
        union { void *p; StoneLlTryBodyFn f; } conv;
        conv.p = body_fn;
        StoneVal dummy = stone_unit();
        conv.f(ctx, out_val ? out_val : &dummy);
        stone_try_top = frame.prev;
        stone_release(frame.error);
        return true;
    } else {
        stone_try_top = frame.prev;
        StoneVal *err_dst = v_out_err;
        if (err_dst) {
            *err_dst = frame.error;
            stone_tmp_push_val(*err_dst);
        } else {
            stone_release(frame.error);
        }
        return false;
    }
}

STONE_LL_API void stone_ll_try_push(void *frame_buf) {
    StoneTryFrame *frame = (StoneTryFrame*)frame_buf;
    if (!frame) return;
    frame->error = stone_unit();
    frame->saved_scope_top = stone_scope_top;
    frame->saved_tmp_top = stone_tmp_top;
    frame->saved_unwind_top = stone_unwind_top;
    frame->prev = stone_try_top;
    stone_try_top = frame;
}

STONE_LL_API void stone_ll_try_pop(void) {
    StoneTryFrame *frame = stone_try_top;
    if (!frame) return;
    stone_try_top = frame->prev;
    stone_release(frame->error);
    frame->error = stone_unit();
}

STONE_LL_API STONE_NORETURN void stone_ll_throw(const StoneVal *err) {
    stone_fail(err ? *err : stone_unit());
    exit(1);
}

STONE_LL_API void stone_ll_take_err(StoneVal *out) {
    StoneTryFrame *frame = stone_try_top;
    if (!frame) {
        if (out) *out = stone_unit();
        return;
    }
    StoneVal e = frame->error;
    frame->error = stone_unit();
    if (out) {
        *out = e;
        stone_tmp_push_val(*out);
    } else {
        stone_release(e);
    }
}


/* ============================================================================
 * Stone Pure Self-Hosted Runtime Extensions (Process, LSP I/O, FS, Tape, PQC/TLS/Zstd)
 * ============================================================================ */
#ifdef _WIN32
#include <process.h>
#include <io.h>
#else
#include <sys/types.h>
#include <sys/wait.h>
#include <dirent.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

static char **stone_ll_build_argv(const char *cmd_c, const StoneVal *args_v, size_t *out_argc) {
    size_t n = 0;
    StoneVec *vec = NULL;
    if (args_v && args_v->tag == SV_VEC && args_v->as.ptr) {
        vec = (StoneVec *)args_v->as.ptr;
        n = vec->len;
    }
    char **argv = (char **)calloc(n + 2, sizeof(char *));
    if (!argv) return NULL;
    argv[0] = (char *)malloc(strlen(cmd_c) + 1);
    if (argv[0]) strcpy(argv[0], cmd_c);
    for (size_t i = 0; i < n; i++) {
        StoneStr *s = stone_val_to_str(vec->data[i]);
        argv[i + 1] = (char *)malloc(s->len + 1);
        if (argv[i + 1]) {
            if (s->len > 0) memcpy(argv[i + 1], s->data, s->len);
            argv[i + 1][s->len] = '\0';
        }
    }
    argv[n + 1] = NULL;
    if (out_argc) *out_argc = n + 1;
    return argv;
}

static void stone_ll_free_argv(char **argv, size_t argc) {
    if (!argv) return;
    for (size_t i = 0; i < argc; i++) free(argv[i]);
    free(argv);
}

STONE_LL_API int64_t stone_ll_process_run(const StoneVal *cmd, const StoneVal *args) {
    size_t _tp = stone_tmp_top;
    StoneStr *cs = cmd ? stone_val_to_str(*cmd) : (StoneStr *)stone_str("", 0).as.ptr;
    char *cmd_c = (char *)malloc(cs->len + 1);
    if (!cmd_c) { stone_tmp_flush(_tp); return -1; }
    if (cs->len > 0) memcpy(cmd_c, cs->data, cs->len);
    cmd_c[cs->len] = '\0';
    size_t argc = 0;
    char **argv = stone_ll_build_argv(cmd_c, args, &argc);
    stone_tmp_flush(_tp);
    if (!argv) { free(cmd_c); return -1; }
    int64_t rc = -1;
#ifdef _WIN32
    rc = (int64_t)_spawnvp(_P_WAIT, cmd_c, (const char *const *)argv);
#else
    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid == 0) {
        execvp(cmd_c, argv);
        _exit(127);
    } else if (pid > 0) {
        int status = 0;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) break;
        }
        if (WIFEXITED(status)) rc = (int64_t)WEXITSTATUS(status);
        else if (WIFSIGNALED(status)) rc = (int64_t)(128 + WTERMSIG(status));
    }
#endif
    stone_ll_free_argv(argv, argc);
    free(cmd_c);
    return rc;
}

/* Runs command capturing combined stdout+stderr; returns string "<rc>\n<output>" */
STONE_LL_API void stone_ll_process_capture(StoneVal *out, const StoneVal *cmd, const StoneVal *args) {
    if (!out) return;
    size_t _tp = stone_tmp_top;
    StoneStr *cs = cmd ? stone_val_to_str(*cmd) : (StoneStr *)stone_str("", 0).as.ptr;
    char *cmd_c = (char *)malloc(cs->len + 1);
    if (!cmd_c) { stone_tmp_flush(_tp); *out = stone_str("-1\n", 3); return; }
    if (cs->len > 0) memcpy(cmd_c, cs->data, cs->len);
    cmd_c[cs->len] = '\0';
    size_t argc = 0;
    char **argv = stone_ll_build_argv(cmd_c, args, &argc);
    stone_tmp_flush(_tp);
    if (!argv) { free(cmd_c); *out = stone_str("-1\n", 3); return; }

    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    int64_t rc = -1;
#ifndef _WIN32
    int pipefd[2];
    if (pipe(pipefd) == 0) {
        fflush(stdout);
        fflush(stderr);
        pid_t pid = fork();
        if (pid == 0) {
            close(pipefd[0]);
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[1]);
            execvp(cmd_c, argv);
            _exit(127);
        } else if (pid > 0) {
            close(pipefd[1]);
            for (;;) {
                if (len + 4096 > cap) {
                    cap *= 2;
                    char *nb = (char *)realloc(buf, cap);
                    if (!nb) break;
                    buf = nb;
                }
                ssize_t n = read(pipefd[0], buf + len, cap - len - 1);
                if (n > 0) len += (size_t)n;
                else if (n < 0 && errno == EINTR) continue;
                else break;
            }
            close(pipefd[0]);
            int status = 0;
            while (waitpid(pid, &status, 0) < 0) {
                if (errno != EINTR) break;
            }
            if (WIFEXITED(status)) rc = (int64_t)WEXITSTATUS(status);
            else if (WIFSIGNALED(status)) rc = (int64_t)(128 + WTERMSIG(status));
        } else {
            close(pipefd[0]);
            close(pipefd[1]);
        }
    }
#else
    rc = (int64_t)_spawnvp(_P_WAIT, cmd_c, (const char *const *)argv);
#endif
    char hdr[64];
    int hlen = snprintf(hdr, sizeof(hdr), "%lld\n", (long long)rc);
    if (hlen < 0) hlen = 0;
    char *res = (char *)malloc((size_t)hlen + len + 1);
    if (res) {
        memcpy(res, hdr, (size_t)hlen);
        if (len > 0 && buf) memcpy(res + hlen, buf, len);
        res[(size_t)hlen + len] = '\0';
        *out = stone_str(res, (size_t)hlen + len);
        free(res);
    } else {
        *out = stone_str("-1\n", 3);
    }
    free(buf);
    stone_ll_free_argv(argv, argc);
    free(cmd_c);
}

STONE_LL_API int64_t stone_ll_getpid(void) {
#ifdef _WIN32
    return (int64_t)_getpid();
#else
    return (int64_t)getpid();
#endif
}

STONE_LL_API void stone_ll_env_exe_path(StoneVal *out) {
    if (!out) return;
    char buf[4096];
    buf[0] = '\0';
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)sizeof(buf));
    if (n > 0 && n < sizeof(buf)) {
        *out = stone_str(buf, (size_t)n);
        return;
    }
#elif defined(__APPLE__)
    uint32_t sz = (uint32_t)sizeof(buf);
    if (_NSGetExecutablePath(buf, &sz) == 0) {
        *out = stone_str(buf, strlen(buf));
        return;
    }
#else
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        *out = stone_str(buf, (size_t)n);
        return;
    }
#endif
    *out = stone_str("", 0);
}

STONE_LL_API void stone_ll_stdio_flush(void) {
    fflush(stdout);
    fflush(stderr);
}

STONE_LL_API void stone_ll_stdio_read_exact(StoneVal *out, int64_t n) {
    if (!out) return;
    if (n <= 0) { *out = stone_str("", 0); return; }
    size_t want = (size_t)n;
    char *buf = (char *)malloc(want + 1);
    if (!buf) { *out = stone_str("", 0); return; }
    size_t got = 0;
    while (got < want) {
        size_t r = fread(buf + got, 1, want - got, stdin);
        if (r == 0) break;
        got += r;
    }
    buf[got] = '\0';
    *out = stone_str(buf, got);
    free(buf);
}

#ifndef _WIN32
static bool stone_ll_rm_rf_c(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(path);
        if (d) {
            struct dirent *ent;
            while ((ent = readdir(d)) != NULL) {
                if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
                size_t pl = strlen(path), nl = strlen(ent->d_name);
                char *sub = (char *)malloc(pl + nl + 2);
                if (sub) {
                    memcpy(sub, path, pl);
                    sub[pl] = '/';
                    memcpy(sub + pl + 1, ent->d_name, nl + 1);
                    stone_ll_rm_rf_c(sub);
                    free(sub);
                }
            }
            closedir(d);
        }
        return rmdir(path) == 0;
    }
    return unlink(path) == 0;
}
#endif

STONE_LL_API bool stone_ll_fs_remove_all(const StoneVal *path) {
    if (!path) return false;
    size_t _tp = stone_tmp_top;
    StoneStr *ps = stone_val_to_str(*path);
    char *pc = (char *)malloc(ps->len + 1);
    if (!pc) { stone_tmp_flush(_tp); return false; }
    if (ps->len > 0) memcpy(pc, ps->data, ps->len);
    pc[ps->len] = '\0';
    stone_tmp_flush(_tp);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(pc, rbuf, sizeof(rbuf));
#ifndef _WIN32
    bool ok = stone_ll_rm_rf_c(rp);
#else
    bool ok = (remove(rp) == 0);
#endif
    free(pc);
    return ok;
}

STONE_LL_API int64_t stone_ll_fs_mtime_ns(const StoneVal *path) {
    if (!path) return -1;
    size_t _tp = stone_tmp_top;
    StoneStr *ps = stone_val_to_str(*path);
    char *pc = (char *)malloc(ps->len + 1);
    if (!pc) { stone_tmp_flush(_tp); return -1; }
    if (ps->len > 0) memcpy(pc, ps->data, ps->len);
    pc[ps->len] = '\0';
    stone_tmp_flush(_tp);
    char rbuf[4096];
    const char *rp = stone_memfs_resolve(pc, rbuf, sizeof(rbuf));
    struct stat st;
    int64_t res = -1;
    if (stat(rp, &st) == 0) {
#if defined(__APPLE__)
        res = (int64_t)st.st_mtimespec.tv_sec * 1000000000LL + (int64_t)st.st_mtimespec.tv_nsec;
#elif defined(_WIN32)
        res = (int64_t)st.st_mtime * 1000000000LL;
#else
        res = (int64_t)st.st_mtim.tv_sec * 1000000000LL + (int64_t)st.st_mtim.tv_nsec;
#endif
    }
    free(pc);
    return res;
}

STONE_LL_API void stone_ll_bytes_zeros(StoneVal *out, int64_t n) {
    if (!out) return;
    *out = stone_bytes_zeros(n);
}

/* === Property Testing Tape ABI === */
STONE_LL_API void stone_ll_tape_new(StoneVal *out, int64_t seed) {
    if (out) *out = stone_tape_new((uint64_t)seed);
}
STONE_LL_API int64_t stone_ll_tape_next_u64(const StoneVal *t) {
    return t ? (int64_t)stone_tape_next_u64(*t) : 0;
}
STONE_LL_API double stone_ll_tape_next_f64(const StoneVal *t) {
    return t ? stone_tape_next_f64(*t) : 0.0;
}
STONE_LL_API int64_t stone_ll_tape_range_i64(const StoneVal *t, int64_t lo, int64_t hi) {
    return t ? stone_tape_range_i64(*t, lo, hi) : lo;
}
STONE_LL_API int64_t stone_ll_tape_range_inclusive(const StoneVal *t, int64_t lo, int64_t hi) {
    return t ? stone_tape_range_inclusive(*t, lo, hi) : lo;
}
STONE_LL_API int64_t stone_ll_tape_range_u64(const StoneVal *t, int64_t lo, int64_t hi) {
    return t ? (int64_t)stone_tape_range_u64(*t, (uint64_t)lo, (uint64_t)hi) : lo;
}
STONE_LL_API int64_t stone_ll_tape_choose_index(const StoneVal *t, int64_t n) {
    return t ? stone_tape_choose_index(*t, n) : 0;
}
STONE_LL_API void stone_ll_tape_choose(StoneVal *out, const StoneVal *t, const StoneVal *arr) {
    if (out) *out = (t && arr) ? stone_tape_choose(*t, *arr) : stone_unit();
}
STONE_LL_API int64_t stone_ll_tape_seed(const StoneVal *t) {
    return t ? stone_tape_seed(*t) : 0;
}
STONE_LL_API void stone_ll_tape_bytes(StoneVal *out, const StoneVal *t, int64_t n) {
    if (out) *out = t ? stone_tape_bytes(*t, n) : stone_bytes_zeros(0);
}
STONE_LL_API void stone_ll_tape_str(StoneVal *out, const StoneVal *t, int64_t max_len) {
    if (out) *out = t ? stone_tape_str(*t, max_len) : stone_str("", 0);
}

/* === Crypto, Post-Quantum TLS 1.3, & Zstd RFC 8878 ABI === */
#ifdef STONE_USE_PQC
STONE_LL_API void stone_ll_crypto_provider_name(StoneVal *out) { if (out) *out = stone_crypto_provider_name(); }
STONE_LL_API void stone_ll_crypto_sha256(StoneVal *out, const StoneVal *d) { if (out) *out = stone_crypto_sha256(d ? *d : stone_unit()); }
STONE_LL_API void stone_ll_crypto_sha512(StoneVal *out, const StoneVal *d) { if (out) *out = stone_crypto_sha512(d ? *d : stone_unit()); }
STONE_LL_API void stone_ll_crypto_hmac_sha256(StoneVal *out, const StoneVal *k, const StoneVal *d) { if (out) *out = stone_crypto_hmac_sha256(k ? *k : stone_unit(), d ? *d : stone_unit()); }
STONE_LL_API void stone_ll_crypto_sha3_256(StoneVal *out, const StoneVal *d) { if (out) *out = stone_crypto_sha3_256(d ? *d : stone_unit()); }
STONE_LL_API void stone_ll_crypto_shake256_hex(StoneVal *out, const StoneVal *d, int64_t n) { if (out) *out = stone_crypto_shake256_hex(d ? *d : stone_unit(), n); }
STONE_LL_API void stone_ll_crypto_mlkem768_keygen(StoneVal *out) { if (out) *out = stone_crypto_mlkem768_keygen(); }
STONE_LL_API void stone_ll_crypto_mlkem768_encaps(StoneVal *out, const StoneVal *pk) { if (out) *out = stone_crypto_mlkem768_encaps(pk ? *pk : stone_unit()); }
STONE_LL_API void stone_ll_crypto_mlkem768_decaps(StoneVal *out, const StoneVal *sk, const StoneVal *ct) { if (out) *out = stone_crypto_mlkem768_decaps(sk ? *sk : stone_unit(), ct ? *ct : stone_unit()); }
STONE_LL_API void stone_ll_crypto_pq_sig_keygen(StoneVal *out) { if (out) *out = stone_crypto_pq_sig_keygen(); }
STONE_LL_API void stone_ll_crypto_pq_sig_sign(StoneVal *out, const StoneVal *sk, const StoneVal *m) { if (out) *out = stone_crypto_pq_sig_sign(sk ? *sk : stone_unit(), m ? *m : stone_unit()); }
STONE_LL_API bool stone_ll_crypto_pq_sig_verify(const StoneVal *pk, const StoneVal *m, const StoneVal *sig) { return stone_crypto_pq_sig_verify(pk ? *pk : stone_unit(), m ? *m : stone_unit(), sig ? *sig : stone_unit()); }
STONE_LL_API void stone_ll_crypto_aes256_gcm_encrypt(StoneVal *out, const StoneVal *k, const StoneVal *n, const StoneVal *a, const StoneVal *p) { if (out) *out = stone_crypto_aes256_gcm_encrypt(k ? *k : stone_unit(), n ? *n : stone_unit(), a ? *a : stone_unit(), p ? *p : stone_unit()); }
STONE_LL_API void stone_ll_crypto_aes256_gcm_decrypt(StoneVal *out, const StoneVal *k, const StoneVal *n, const StoneVal *a, const StoneVal *s) { if (out) *out = stone_crypto_aes256_gcm_decrypt(k ? *k : stone_unit(), n ? *n : stone_unit(), a ? *a : stone_unit(), s ? *s : stone_unit()); }
STONE_LL_API void stone_ll_crypto_random_hex(StoneVal *out, int64_t n) { if (out) *out = stone_crypto_random_hex(n); }
STONE_LL_API bool stone_ll_crypto_ct_eq(const StoneVal *a, const StoneVal *b) { return stone_crypto_ct_eq(a ? *a : stone_unit(), b ? *b : stone_unit()); }
STONE_LL_API void stone_ll_tls_version(StoneVal *out) { if (out) *out = stone_tls_version(); }
STONE_LL_API void stone_ll_tls_loopback_handshake(StoneVal *out, const StoneVal *p) { if (out) *out = stone_tls_loopback_handshake(p ? *p : stone_unit()); }
STONE_LL_API void stone_ll_tls_connect_https_get(StoneVal *out, const StoneVal *h, int64_t port, const StoneVal *path) { if (out) *out = stone_tls_connect_https_get(h ? *h : stone_unit(), port, path ? *path : stone_unit()); }
#endif

#ifdef STONE_USE_COMPRESS
STONE_LL_API void stone_ll_zstd_version(StoneVal *out) { if (out) *out = stone_zstd_version(); }
STONE_LL_API void stone_ll_zstd_compress_hex(StoneVal *out, const StoneVal *d, int64_t level) { if (out) *out = stone_zstd_compress_hex(d ? *d : stone_unit(), level); }
STONE_LL_API void stone_ll_zstd_decompress_hex(StoneVal *out, const StoneVal *h) { if (out) *out = stone_zstd_decompress_hex(h ? *h : stone_unit()); }
#endif

