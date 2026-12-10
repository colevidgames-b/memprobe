/* ===========================================================================
 * line.c -- cache line size by stride sweep.   YOU IMPLEMENT cmd_line.
 *
 * IDEA: allocate a buffer bigger than the last-level cache. Chase it with
 * node spacing (stride) of 4, 8, 16 ... 1024 bytes. While the stride is
 * SMALLER than a cache line, several nodes share one line and one miss, so
 * the cost per access is low. Once the stride reaches the line size, every
 * access needs its own line. The curve flattens there.
 *
 * WHAT YOU EXPECT TO SEE: a rise that levels off at 64 bytes on x86-64 and
 * on most Arm server parts, and at 128 bytes on Apple Silicon. Do not
 * assume -- measure it, then compare with what `memprobe verify` reports.
 *
 * WRITE one CSV row per stride:   stride_bytes,ns_per_access,reps
 * ======================================================================== */
#include "memprobe.h"
#include <stdlib.h>

int cmd_line(const char *csv_path) {
    FILE *csv = open_csv(csv_path, "stride_bytes,ns_per_access,reps");
    if (csv_path && !csv) return 1;

    pin_to_first_core();

    /* Larger than typical LLCs (e.g. 64 MiB) so working sets exceed cache */
    const size_t buf_size = 64u * 1024u * 1024u;
    const size_t align = 4096u;
    const int reps = 5;

    void *buf = alloc_aligned(align, buf_size);
    if (!buf) {
        fprintf(stderr, "cmd_line: alloc_aligned failed\n");
        if (csv) fclose(csv);
        return 1;
    }

    for (size_t stride = 4; stride <= 1024; stride *= 2) {
        size_t n_nodes = buf_size / stride;
        if (n_nodes < 2) break;

        void *start = build_chain(buf, n_nodes, stride);
        if (!start) {
            fprintf(stderr, "cmd_line: build_chain failed for stride %zu\n", stride);
            free_aligned(buf);
            if (csv) fclose(csv);
            return 1;
        }

        /* Keep access count substantial and proportional to nodes */
        size_t n_accesses = n_nodes;
        if (n_accesses < (1u << 20)) {
            n_accesses = (1u << 20);
        }

        double ns = chase_ns_per_access(start, n_accesses);
        printf("%zu,%.4f,%d\n", stride, ns, reps);
        if (csv) {
            fprintf(csv, "%zu,%.6f,%d\n", stride, ns, reps);
        }
    }

    free_aligned(buf);
    if (csv) fclose(csv);
    return 0;
}
