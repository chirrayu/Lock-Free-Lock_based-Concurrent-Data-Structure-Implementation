#include "common.h"

#include <stdio.h>

int main(void) {
    printf("LF environment:\n");
    printf("  compiler: GCC %d.%d.%d\n", __GNUC__, __GNUC_MINOR__,
           __GNUC_PATCHLEVEL__);
    printf("  logical CPUs: %u\n", lf_logical_cpu_count());
    printf("  cache line bytes: %u\n", lf_cache_line_size());
    printf("  128-bit atomics lock-free: %s\n",
           lf_atomic_128_is_lock_free() != 0 ? "yes" : "no");
    return 0;
}
