/* ===========================================================================
 * chase.c  --  THE CORE OF THE PROJECT. THIS FILE IS YOURS TO WRITE.
 *
 * Two functions. Everything else in the repository already works.
 * ======================================================================== */
#include "memprobe.h"
#include <stdlib.h>

static size_t rand_below(size_t bound) {
    unsigned long r = (unsigned long)rand();
    return (size_t)(r % bound);
}

/* -----------------------------------------------------------------------
 * TODO 1 -- build_chain
 * -------------------------------------------------------------------- */
void *build_chain(void *buf, size_t n_nodes, size_t stride) {
    if (buf == NULL || n_nodes == 0) {
        return NULL;
    }

    if (n_nodes == 1) {
        *(void **)buf = buf;
        return buf;
    }

    size_t *order = malloc(n_nodes * sizeof(size_t));
    if (order == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < n_nodes; i++) {
        order[i] = i;
    }

    /* Sattolo's algorithm: swap index i with a random index strictly < i
     * so all n_nodes elements form a single cycle. */
    for (size_t i = n_nodes - 1; i > 0; i--) {
        size_t j = rand_below(i);
        size_t tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
    }

    char *base = (char *)buf;
    for (size_t k = 0; k < n_nodes; k++) {
        size_t curr_idx = order[k];
        size_t next_idx = order[(k + 1) % n_nodes];
        void **curr_ptr = (void **)(base + curr_idx * stride);
        void *next_addr = (void *)(base + next_idx * stride);
        *curr_ptr = next_addr;
    }

    void *start = (void *)(base + order[0] * stride);
    free(order);
    return start;
}

/* -----------------------------------------------------------------------
 * TODO 2 -- chase_ns_per_access
 * -------------------------------------------------------------------- */
double chase_ns_per_access(void *start, size_t n_accesses) {
    if (start == NULL || n_accesses == 0) {
        return 0.0;
    }

    /* 1. Warm up before timing to fault in pages / prime structures */
    void *warmup = start;
    for (size_t i = 0; i < n_accesses; i++) {
        warmup = *(void **)warmup;
    }
    __asm__ volatile("" : : "r"(warmup) : "memory");

    /* 2. Repeat at least 5 times and take the minimum ns/access */
    const int reps = 5;
    double best_ns = 0.0;

    for (int r = 0; r < reps; r++) {
        void *p = start;
        size_t n = n_accesses;

        double t0 = now_seconds();

        while (n--) {
            p = *(void **)p;
        }

        __asm__ volatile("" : : "r"(p) : "memory");
        double t1 = now_seconds();

        double ns = ((t1 - t0) * 1e9) / (double)n_accesses;
        if (r == 0 || ns < best_ns) {
            best_ns = ns;
        }
    }

    return best_ns;
}
