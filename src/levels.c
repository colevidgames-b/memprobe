/* ===========================================================================
 * levels.c -- cache capacities and latencies.  YOU IMPLEMENT cmd_levels.
 *
 * IDEA: fix the node spacing at one cache line. Sweep the WORKING SET from
 * about 1 KiB up to 256 MiB, multiplying by 1.25 each step (doubling is too
 * coarse to locate a 32 KiB L1). Plot ns per access against working set.
 *
 * WHAT YOU EXPECT TO SEE: flat PLATEAUS where the working set still fits in
 * a level, separated by KNEES where it stops fitting. Plateau height is
 * that level's latency; knee position is roughly that level's capacity.
 *
 * A REAL HIERARCHY SPANS A LARGE RANGE -- roughly 1 ns in L1 up to 80-100 ns
 * in DRAM. If your fastest and slowest differ by less than about 3x, the
 * prefetcher is still winning and your chain is probably not random.
 *
 * WRITE:  working_set_bytes,ns_per_access,cycles_per_access,reps
 * (cycles = ns * assumed_GHz; state the frequency you assumed in REPORT.md)
 * ======================================================================== */
#include "memprobe.h"
#include <stdlib.h>

int cmd_levels(const char *csv_path) {
    FILE *csv = open_csv(csv_path,
        "working_set_bytes,ns_per_access,cycles_per_access,reps");
    if (csv_path && !csv) return 1;

    pin_to_first_core();

    const size_t min_ws = 1024u;
    const size_t max_ws = 256u * 1024u * 1024u;
    const size_t stride = 64u;
    const size_t align = 4096u;
    const int reps = 5;
    const double assumed_ghz = 2.5;

    void *buf = alloc_aligned(align, max_ws);
    if (!buf) {
        fprintf(stderr, "cmd_levels: alloc_aligned failed\n");
        if (csv) fclose(csv);
        return 1;
    }

    size_t prev_ws = 0;
    for (size_t ws = min_ws; ws <= max_ws; ) {
        size_t n_nodes = ws / stride;
        if (n_nodes < 2) {
            n_nodes = 2;
        }

        void *start = build_chain(buf, n_nodes, stride);
        if (!start) {
            fprintf(stderr, "cmd_levels: build_chain failed for ws %zu\n", ws);
            free_aligned(buf);
            if (csv) fclose(csv);
            return 1;
        }

        size_t n_accesses = n_nodes * 16u;
        if (n_accesses < 65536u) {
            n_accesses = 65536u;
        }

        double ns = chase_ns_per_access(start, n_accesses);
        double cycles = ns * assumed_ghz;

        printf("%zu,%.4f,%.4f,%d\n", ws, ns, cycles, reps);
        if (csv) {
            fprintf(csv, "%zu,%.6f,%.6f,%d\n", ws, ns, cycles, reps);
        }

        prev_ws = ws;
        size_t next_ws = (size_t)((double)ws * 1.25);
        if (next_ws <= prev_ws) {
            next_ws = prev_ws + 1u;
        }
        if (prev_ws == max_ws) {
            break;
        }
        if (next_ws > max_ws) {
            ws = max_ws;
        } else {
            ws = next_ws;
        }
    }

    free_aligned(buf);
    if (csv) fclose(csv);
    return 0;
}
