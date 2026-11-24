#ifndef LF_BENCHMARK_H
#define LF_BENCHMARK_H

#include "benchmark_types.h"
#include "common.h"
#include "queue.h"
#include "stack.h"

#include <stdint.h>
#include <stdio.h>

#define LF_BENCH_NAME_LEN 48U
#define LF_BENCH_LATENCY_BUCKETS 64U
#define LF_BENCH_MAX_THREADS 64U

typedef enum {
    LF_PIN_NONE = 0,
    LF_PIN_SEQUENTIAL = 1,
    LF_PIN_SPREAD = 2
} lf_pin_mode_t;

typedef union {
    lf_queue_handle_t queue;
    lf_stack_t stack;
} lf_bench_object_t;

typedef struct {
    const char *name;
    const char *structure;
    int is_queue;
    lf_status_t (*init)(lf_bench_object_t *object);
    lf_status_t (*insert)(lf_bench_object_t *object, uintptr_t value);
    lf_status_t (*remove)(lf_bench_object_t *object, uintptr_t *value);
    void (*destroy)(lf_bench_object_t *object);
} lf_bench_impl_t;

typedef struct {
    const char *implementation;
    unsigned threads;
    unsigned ops_per_thread;
    unsigned initial_size;
    unsigned seed;
    unsigned warmups;
    unsigned repetitions;
    lf_workload_t workload;
    lf_pin_mode_t pin;
    const char *output_path;
    int write_header;
    const char *label;
} lf_bench_config_t;

typedef struct {
    char implementation[LF_BENCH_NAME_LEN];
    char structure[LF_BENCH_NAME_LEN];
    char workload[LF_BENCH_NAME_LEN];
    char label[LF_BENCH_NAME_LEN];
    char platform[LF_BENCH_NAME_LEN];
    char compiler[LF_BENCH_NAME_LEN];
    char pin_mode[LF_BENCH_NAME_LEN];
    unsigned threads;
    unsigned ops_per_thread;
    unsigned initial_size;
    unsigned seed;
    unsigned warmup;
    unsigned repetition;
    uint64_t timestamp_unix;
    unsigned logical_cpus;
    unsigned cache_line_bytes;
    unsigned atomic128_lock_free;
    uint64_t total_operations;
    uint64_t elapsed_ns;
    uint64_t cpu_ns;
    double throughput_ops_s;
    double cpu_utilization;
    int cpu_utilization_available;
    uint64_t latency_min_ns;
    uint64_t latency_max_ns;
    uint64_t latency_samples;
    uint64_t latency_histogram[LF_BENCH_LATENCY_BUCKETS];
    double latency_p50_ns;
    double latency_p90_ns;
    double latency_p95_ns;
    double latency_p99_ns;
    double latency_p999_ns;
    uint64_t cpu_min_ns;
    uint64_t cpu_max_ns;
    double cpu_cv;
    uint64_t empty_removes;
    uint64_t peak_rss_kb;
    int context_switches_available;
    uint64_t context_switches_voluntary;
    uint64_t context_switches_nonvoluntary;
    const char *cas_count;
    const char *cache_miss_count;
} lf_bench_result_t;

int lf_bench_list(FILE *out);
const lf_bench_impl_t *lf_bench_find_impl(const char *name);
const char *lf_bench_pin_name(lf_pin_mode_t pin);
lf_status_t lf_bench_run(const lf_bench_config_t *config,
                         lf_bench_result_t *result);
int lf_bench_write_csv_header(FILE *out);
int lf_bench_write_csv_row(FILE *out, const lf_bench_result_t *result);

#endif
