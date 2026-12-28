#define _POSIX_C_SOURCE 200809L

#include <dlfcn.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef int64_t (*abi_version_fn)(void);
typedef int64_t (*bench_drc_fn)(int64_t num_tracks, int64_t parallel_chunks);
typedef int64_t (*bench_edits_ns_fn)(int64_t num_tracks, int64_t num_edits);
typedef int64_t (*single_edit_check_fn)(
    double x1,
    double y1,
    double x2,
    double y2,
    double width,
    double ox1,
    double oy1,
    double ox2,
    double oy2,
    double owidth,
    double min_clr
);

static int64_t monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}

static int cmp_i64(const void *a, const void *b) {
    int64_t va = *(const int64_t *)a;
    int64_t vb = *(const int64_t *)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

static void *load_symbol(void *handle, const char *name) {
    dlerror();
    void *sym = dlsym(handle, name);
    const char *err = dlerror();
    if (err != NULL || sym == NULL) {
        fprintf(stderr, "ERROR: dlsym(%s) failed: %s\n", name, err ? err : "null symbol");
        return NULL;
    }
    return sym;
}

static double pct_us(const int64_t *sorted_ns, size_t n, double p) {
    if (n == 0) return 0.0;
    size_t idx = (size_t)((p / 100.0) * (double)(n - 1) + 0.5);
    if (idx >= n) idx = n - 1;
    return (double)sorted_ns[idx] / 1000.0;
}

int main(int argc, char **argv) {
    const char *so_path = (argc > 1) ? argv[1] : "./libstone_kicad.so";
    int64_t num_tracks = (argc > 2) ? strtoll(argv[2], NULL, 10) : 2000;
    int64_t num_edits = (argc > 3) ? strtoll(argv[3], NULL, 10) : 1000;
    if (num_tracks < 10) num_tracks = 10;
    if (num_edits < 10) num_edits = 10;

    void *handle = dlopen(so_path, RTLD_NOW);
    if (!handle && argc <= 1) {
        so_path = "../libstone_kicad.so";
        handle = dlopen(so_path, RTLD_NOW);
    }
    if (!handle) {
        fprintf(stderr, "ERROR: dlopen(%s) failed: %s\n", so_path, dlerror());
        return 1;
    }

    abi_version_fn abi_version = NULL;
    bench_drc_fn bench_drc = NULL;
    bench_edits_ns_fn bench_edits_ns = NULL;
    single_edit_check_fn single_edit_check = NULL;

    *(void **)(&abi_version) = load_symbol(handle, "stone_kicad_abi_version");
    *(void **)(&bench_drc) = load_symbol(handle, "stone_kicad_bench_drc_synthetic");
    *(void **)(&bench_edits_ns) = load_symbol(handle, "stone_kicad_bench_edits_ns");
    *(void **)(&single_edit_check) = load_symbol(handle, "stone_kicad_single_edit_check");

    if (!abi_version || !bench_drc || !bench_edits_ns || !single_edit_check) {
        dlclose(handle);
        return 2;
    }

    int64_t ver = abi_version();
    printf("[stone-kicad FFI] loaded %s (ABI version=%" PRId64 ")\n", so_path, ver);
    if (ver != 100200) {
        fprintf(stderr, "ERROR: expected ABI version 100200, got %" PRId64 "\n", ver);
        dlclose(handle);
        return 3;
    }

    /* 1. Scalar FFI clearance oracle sanity test */
    int64_t hit = single_edit_check(0.0, 0.0, 10.0, 0.0, 0.25, 0.0, 0.30, 10.0, 0.30, 0.25, 0.20);
    int64_t miss = single_edit_check(0.0, 0.0, 10.0, 0.0, 0.25, 0.0, 2.00, 10.0, 2.00, 0.25, 0.20);
    if (hit != 1 || miss != 0) {
        fprintf(
            stderr,
            "ERROR: stone_kicad_single_edit_check sanity failed (hit=%" PRId64 ", miss=%" PRId64 ")\n",
            hit,
            miss
        );
        dlclose(handle);
        return 4;
    }
    printf("[stone-kicad FFI] scalar clearance oracle OK (hit=%" PRId64 ", miss=%" PRId64 ")\n", hit, miss);

    /* 2. Synthetic DRC parity & multi-thread benchmark (1 thread vs 16 threads) */
    int64_t t0 = monotonic_ns();
    int64_t v_seq = bench_drc(num_tracks, 1);
    int64_t t1 = monotonic_ns();
    int64_t v_par = bench_drc(num_tracks, 16);
    int64_t t2 = monotonic_ns();

    double seq_ms = (double)(t1 - t0) / 1e6;
    double par_ms = (double)(t2 - t1) / 1e6;
    printf(
        "[stone-kicad FFI] synthetic DRC (%" PRId64 " tracks): 1T=%" PRId64 " violations (%.3f ms), 16T=%" PRId64 " violations (%.3f ms)\n",
        num_tracks,
        v_seq,
        seq_ms,
        v_par,
        par_ms
    );
    if (v_seq != v_par) {
        fprintf(
            stderr,
            "ERROR: DRC violation count mismatch between 1-thread (%" PRId64 ") and 16-thread (%" PRId64 ")\n",
            v_seq,
            v_par
        );
        dlclose(handle);
        return 5;
    }

    /* 3. Engine-internal batch interactive edits benchmark */
    int64_t engine_ns = bench_edits_ns(num_tracks, num_edits);
    double engine_ms = (double)engine_ns / 1e6;
    double engine_avg_us = (double)engine_ns / ((double)num_edits * 1000.0);
    printf(
        "[stone-kicad FFI] in-engine edits (%" PRId64 " tracks, %" PRId64 " edits): total=%.3f ms, mean=%.3f us/edit\n",
        num_tracks,
        num_edits,
        engine_ms,
        engine_avg_us
    );

    /* 4. Per-edit C->Stone FFI interactive drag + 16-neighbor local clearance tail latency */
    const int neighbors = 16;
    int64_t *lat_ns = (int64_t *)malloc((size_t)num_edits * sizeof(int64_t));
    if (!lat_ns) {
        fprintf(stderr, "ERROR: out of memory\n");
        dlclose(handle);
        return 6;
    }

    /* Warmup */
    volatile int64_t sink = 0;
    for (int w = 0; w < 100; w++) {
        sink += single_edit_check(
            10.0, 10.0 + 0.01 * w, 25.0, 10.0 + 0.01 * w, 0.25,
            10.0, 10.40, 25.0, 10.40, 0.25, 0.20
        );
    }

    int64_t violations_seen = 0;
    for (int64_t e = 0; e < num_edits; e++) {
        double dy = (double)(e % 40) * 0.025;
        double x1 = 10.0 + (double)(e % 10) * 0.5;
        double y1 = 20.0 + dy;
        double x2 = x1 + 15.0;
        double y2 = y1 + 0.5;

        int64_t s0 = monotonic_ns();
        int64_t local_hits = 0;
        for (int k = 0; k < neighbors; k++) {
            double oy = 19.6 + (double)k * 0.35;
            local_hits += single_edit_check(
                x1, y1, x2, y2, 0.25,
                10.0, oy, 26.0, oy, 0.25, 0.20
            );
        }
        int64_t s1 = monotonic_ns();
        lat_ns[e] = s1 - s0;
        violations_seen += local_hits;
    }
    sink += violations_seen;
    (void)sink;

    qsort(lat_ns, (size_t)num_edits, sizeof(int64_t), cmp_i64);
    double p50 = pct_us(lat_ns, (size_t)num_edits, 50.0);
    double p99 = pct_us(lat_ns, (size_t)num_edits, 99.0);
    double p999 = pct_us(lat_ns, (size_t)num_edits, 99.9);
    double pmax = (double)lat_ns[num_edits - 1] / 1000.0;

    printf(
        "[stone-kicad FFI] %" PRId64 " interactive FFI edits (x%d local checks): p50=%.3f us, p99=%.3f us, p99.9=%.3f us, max=%.3f us (hits=%" PRId64 ")\n",
        num_edits,
        neighbors,
        p50,
        p99,
        p999,
        pmax,
        violations_seen
    );

    free(lat_ns);
    dlclose(handle);
    return 0;
}
