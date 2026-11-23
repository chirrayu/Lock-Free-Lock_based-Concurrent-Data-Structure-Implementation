#ifndef LF_BENCHMARK_TYPES_H
#define LF_BENCHMARK_TYPES_H

typedef enum {
    LF_WORKLOAD_BALANCED = 0,
    LF_WORKLOAD_PRODUCER_HEAVY,
    LF_WORKLOAD_CONSUMER_HEAVY
} lf_workload_t;

const char *lf_workload_name(lf_workload_t workload);

#endif
