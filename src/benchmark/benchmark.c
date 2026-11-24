#define _GNU_SOURCE 1
#include "benchmark.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lock_based.h"
#include "lock_free.h"
#include "locks.h"
#include "two_lock_queue.h"

#if defined(__linux__)
#include <sched.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

#define INSERT_THRESHOLD_BALANCED 500U
#define INSERT_THRESHOLD_PRODUCER 750U
#define INSERT_THRESHOLD_CONSUMER 250U

static lf_status_t queue_insert(lf_bench_object_t *object, uintptr_t value) {
    return lf_queue_enqueue(&object->queue, value);
}

static lf_status_t queue_remove(lf_bench_object_t *object, uintptr_t *value) {
    return lf_queue_dequeue(&object->queue, value);
}

static void queue_destroy(lf_bench_object_t *object) {
    lf_queue_destroy(&object->queue);
}

static lf_status_t stack_insert(lf_bench_object_t *object, uintptr_t value) {
    return lf_stack_push(&object->stack, value);
}

static lf_status_t stack_remove(lf_bench_object_t *object, uintptr_t *value) {
    return lf_stack_pop(&object->stack, value);
}

static void stack_destroy(lf_bench_object_t *object) {
    lf_stack_destroy(&object->stack);
}

#define DEFINE_QUEUE_INIT(name, constructor)                                  \
    static lf_status_t name(lf_bench_object_t *object) {                      \
        return constructor(&object->queue);                                   \
    }

#define DEFINE_STACK_INIT(name, constructor)                                  \
    static lf_status_t name(lf_bench_object_t *object) {                      \
        return constructor(&object->stack);                                   \
    }

DEFINE_QUEUE_INIT(init_mutex_queue, lf_mutex_queue_init)
DEFINE_STACK_INIT(init_mutex_stack, lf_mutex_stack_init)
DEFINE_QUEUE_INIT(init_ttas_queue, lf_ttas_queue_init)
DEFINE_STACK_INIT(init_ttas_stack, lf_ttas_stack_init)
DEFINE_QUEUE_INIT(init_ttas_backoff_queue, lf_ttas_backoff_queue_init)
DEFINE_STACK_INIT(init_ttas_backoff_stack, lf_ttas_backoff_stack_init)
DEFINE_QUEUE_INIT(init_two_lock_queue, lf_two_lock_queue_init)
DEFINE_STACK_INIT(init_treiber_deferred, lf_treiber_stack_init)
DEFINE_STACK_INIT(init_treiber_hp, lf_hp_treiber_stack_init)
DEFINE_STACK_INIT(init_tagged_treiber, lf_tagged_treiber_stack_init)
DEFINE_STACK_INIT(init_tagged_treiber_hp, lf_tagged_hp_treiber_stack_init)
DEFINE_QUEUE_INIT(init_ms_deferred, lf_ms_queue_init)
DEFINE_QUEUE_INIT(init_ms_hp, lf_hp_ms_queue_init)
DEFINE_QUEUE_INIT(init_tagged_ms, lf_tagged_ms_queue_init)
DEFINE_QUEUE_INIT(init_tagged_ms_hp, lf_tagged_hp_ms_queue_init)

static const lf_bench_impl_t impls[] = {
    {"mutex-queue", "queue", 1, init_mutex_queue, queue_insert, queue_remove,
     queue_destroy},
    {"mutex-stack", "stack", 0, init_mutex_stack, stack_insert, stack_remove,
     stack_destroy},
    {"ttas-queue", "queue", 1, init_ttas_queue, queue_insert, queue_remove,
     queue_destroy},
    {"ttas-stack", "stack", 0, init_ttas_stack, stack_insert, stack_remove,
     stack_destroy},
    {"ttas-backoff-queue", "queue", 1, init_ttas_backoff_queue, queue_insert,
     queue_remove, queue_destroy},
    {"ttas-backoff-stack", "stack", 0, init_ttas_backoff_stack, stack_insert,
     stack_remove, stack_destroy},
    {"two-lock-queue", "queue", 1, init_two_lock_queue, queue_insert,
     queue_remove, queue_destroy},
    {"treiber-deferred", "stack", 0, init_treiber_deferred, stack_insert,
     stack_remove, stack_destroy},
    {"treiber-hp", "stack", 0, init_treiber_hp, stack_insert, stack_remove,
     stack_destroy},
    {"tagged-treiber", "stack", 0, init_tagged_treiber, stack_insert,
     stack_remove, stack_destroy},
    {"tagged-treiber-hp", "stack", 0, init_tagged_treiber_hp, stack_insert,
     stack_remove, stack_destroy},
    {"ms-deferred", "queue", 1, init_ms_deferred, queue_insert, queue_remove,
     queue_destroy},
    {"ms-hp", "queue", 1, init_ms_hp, queue_insert, queue_remove,
     queue_destroy},
    {"tagged-ms", "queue", 1, init_tagged_ms, queue_insert, queue_remove,
     queue_destroy},
    {"tagged-ms-hp", "queue", 1, init_tagged_ms_hp, queue_insert, queue_remove,
     queue_destroy}
};

int lf_bench_list(FILE *out) {
    size_t i;

    for (i = 0U; i < sizeof(impls) / sizeof(impls[0]); ++i) {
        (void)fprintf(out, "  %-22s %s\n", impls[i].name, impls[i].structure);
    }
    return 0;
}

const lf_bench_impl_t *lf_bench_find_impl(const char *name) {
    size_t i;

    if (name == NULL) {
        return NULL;
    }
    for (i = 0U; i < sizeof(impls) / sizeof(impls[0]); ++i) {
        if (strcmp(impls[i].name, name) == 0) {
            return &impls[i];
        }
    }
    return NULL;
}

const char *lf_bench_pin_name(lf_pin_mode_t pin) {
    switch (pin) {
    case LF_PIN_NONE: return "none";
    case LF_PIN_SEQUENTIAL: return "sequential";
    case LF_PIN_SPREAD: return "spread";
    default: return "unknown";
    }
}

static unsigned insert_threshold(lf_workload_t workload) {
    switch (workload) {
    case LF_WORKLOAD_PRODUCER_HEAVY: return INSERT_THRESHOLD_PRODUCER;
    case LF_WORKLOAD_CONSUMER_HEAVY: return INSERT_THRESHOLD_CONSUMER;
    case LF_WORKLOAD_BALANCED:
    default: return INSERT_THRESHOLD_BALANCED;
    }
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9E3779B97F4A7C15));

    z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31);
}

static int pin_thread(unsigned thread_id, unsigned threads,
                      lf_pin_mode_t mode, unsigned cpus) {
    unsigned cpu;

    if (mode == LF_PIN_NONE || cpus == 0U || threads == 0U) {
        return 0;
    }
    cpu = thread_id % cpus;
    if (mode == LF_PIN_SPREAD) {
        cpu = (unsigned)(((uint64_t)thread_id * (uint64_t)cpus) /
                         (uint64_t)threads) %
              cpus;
    }
#if defined(__linux__)
    {
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu, &set);
        return pthread_setaffinity_np(pthread_self(), sizeof(set), &set) == 0
                   ? 0
                   : -1;
    }
#elif defined(_WIN32)
    if (cpu >= 63U) {
        return -1;
    }
    return SetThreadAffinityMask(GetCurrentThread(),
                                 (DWORD_PTR)UINT64_C(1) << cpu) != 0
               ? 0
               : -1;
#else
    (void)cpu;
    return -1;
#endif
}

typedef struct {
    _Alignas(64) lf_bench_object_t *object;
    const lf_bench_impl_t *impl;
    _Atomic int *start_gate;
    _Atomic int *abort_gate;
    unsigned thread_id;
    unsigned threads;
    unsigned ops;
    uint64_t seed;
    lf_workload_t workload;
    lf_pin_mode_t pin;
    unsigned cpus;
    uint64_t rng_state;
    uint64_t start_ns;
    uint64_t end_ns;
    uint64_t start_cpu;
    uint64_t end_cpu;
    uint64_t latency_hist[LF_BENCH_LATENCY_BUCKETS];
    uint64_t latency_min;
    uint64_t latency_max;
    uint64_t latency_count;
    uint64_t empty_removes;
    int error;
} worker_arg_t;

static void record_latency(worker_arg_t *arg, uint64_t latency_ns) {
    uint64_t bucket = 0U;

    while (bucket + 1U < LF_BENCH_LATENCY_BUCKETS &&
           latency_ns >= (UINT64_C(1) << (bucket + 1U))) {
        ++bucket;
    }
    ++arg->latency_hist[(size_t)bucket];
    ++arg->latency_count;
    if (arg->latency_count == 1U || latency_ns < arg->latency_min) {
        arg->latency_min = latency_ns;
    }
    if (latency_ns > arg->latency_max) {
        arg->latency_max = latency_ns;
    }
}

static void *benchmark_worker(void *raw_arg) {
    worker_arg_t *arg = (worker_arg_t *)raw_arg;
    unsigned threshold = insert_threshold(arg->workload);
    uint64_t value_base = (UINT64_C(1) << 32) +
                          (uint64_t)arg->thread_id * (uint64_t)arg->ops;
    unsigned i;

    arg->rng_state = arg->seed ^ ((uint64_t)arg->thread_id + 1U) *
                                     UINT64_C(0x9E3779B97F4A7C15);
    if (pin_thread(arg->thread_id, arg->threads, arg->pin, arg->cpus) != 0) {
        arg->error = 1;
        return (void *)1;
    }

    while (atomic_load_explicit(arg->start_gate, memory_order_acquire) == 0) {
        if (atomic_load_explicit(arg->abort_gate, memory_order_acquire) != 0) {
            arg->error = 1;
            return (void *)1;
        }
        lf_cpu_relax();
    }
    arg->start_ns = lf_monotonic_ns();
    arg->start_cpu = lf_thread_cpu_ns();

    for (i = 0U; i < arg->ops; ++i) {
        uint64_t choice = splitmix64(&arg->rng_state) % 1000U;
        uintptr_t value = 0U;
        lf_status_t status;
        uint64_t started;
        uint64_t finished;

        if (choice < (uint64_t)threshold) {
            value = (uintptr_t)(value_base + (uint64_t)i);
            started = lf_monotonic_ns();
            status = arg->impl->insert(arg->object, value);
            finished = lf_monotonic_ns();
        } else {
            started = lf_monotonic_ns();
            status = arg->impl->remove(arg->object, &value);
            finished = lf_monotonic_ns();
            if (status == LF_EMPTY) {
                ++arg->empty_removes;
            }
        }

        record_latency(arg, finished > started ? finished - started : 0U);
        if (status != LF_OK && status != LF_EMPTY) {
            arg->error = 1;
            break;
        }
    }

    arg->end_cpu = lf_thread_cpu_ns();
    arg->end_ns = lf_monotonic_ns();
    return arg->error != 0 ? (void *)1 : NULL;
}

static double histogram_percentile(const uint64_t *histogram, uint64_t samples,
                                   double fraction) {
    uint64_t target;
    uint64_t cumulative = 0U;
    size_t bucket;

    if (samples == 0U) {
        return 0.0;
    }
    target = (uint64_t)ceil(fraction * (double)samples);
    if (target == 0U) {
        target = 1U;
    }
    for (bucket = 0U; bucket < LF_BENCH_LATENCY_BUCKETS; ++bucket) {
        uint64_t count = histogram[bucket];
        uint64_t low;
        uint64_t high;
        double position;

        if (target > cumulative + count) {
            cumulative += count;
            continue;
        }
        low = bucket == 0U ? 0U : (UINT64_C(1) << bucket);
        high = bucket >= LF_BENCH_LATENCY_BUCKETS - 1U
                   ? UINT64_MAX
                   : (UINT64_C(1) << (bucket + 1U));
        position = count == 0U ? 0.0
                               : (double)(target - cumulative) / (double)count;
        return (double)low + position * (double)(high - low);
    }
    return (double)samples;
}

static void set_environment(lf_bench_result_t *result) {
    result->logical_cpus = lf_logical_cpu_count();
    result->cache_line_bytes = lf_cache_line_size();
    result->atomic128_lock_free =
        lf_atomic_128_is_lock_free() != 0 ? 1U : 0U;
    result->timestamp_unix = (uint64_t)time(NULL);

#if defined(_WIN32)
    (void)snprintf(result->platform, sizeof(result->platform),
                   "Windows-MSYS2");
#elif defined(__linux__)
    (void)snprintf(result->platform, sizeof(result->platform), "Linux");
#else
    (void)snprintf(result->platform, sizeof(result->platform), "other");
#endif
    (void)snprintf(result->compiler, sizeof(result->compiler), "GCC %d.%d.%d",
                   __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
}

static lf_status_t run_once(const lf_bench_impl_t *impl,
                            const lf_bench_config_t *config, int record,
                            lf_bench_result_t *result) {
    lf_bench_object_t object;
    _Atomic int start_gate;
    _Atomic int abort_gate;
    worker_arg_t args[LF_BENCH_MAX_THREADS];
    pthread_t threads[LF_BENCH_MAX_THREADS];
    uint64_t context_before[2] = {0U, 0U};
    uint64_t context_after[2] = {0U, 0U};
    int context_available;
    int context_after_ok = 0;
    uint64_t min_start = UINT64_MAX;
    uint64_t max_end = 0U;
    uint64_t lat_min = UINT64_MAX;
    uint64_t lat_max = 0U;
    uint64_t total_cpu = 0U;
    uint64_t min_cpu = UINT64_MAX;
    uint64_t max_cpu = 0U;
    uint64_t samples = 0U;
    uint64_t empty_removes = 0U;
    double cpu_variance = 0.0;
    double cpu_mean;
    unsigned created = 0U;
    unsigned i;
    lf_status_t status;
    int ok = 1;

    if (config->threads == 0U || config->threads > LF_BENCH_MAX_THREADS ||
        config->ops_per_thread == 0U) {
        return LF_INVALID;
    }

    context_available = lf_process_context_switches(&context_before[0],
                                                     &context_before[1]) == 0;
    status = impl->init(&object);
    if (status != LF_OK) {
        return status;
    }
    for (i = 0U; i < config->initial_size; ++i) {
        status = impl->insert(&object, (uintptr_t)(i + 1U));
        if (status != LF_OK) {
            impl->destroy(&object);
            return status;
        }
    }

    atomic_init(&start_gate, 0);
    atomic_init(&abort_gate, 0);
    for (i = 0U; i < config->threads; ++i) {
        worker_arg_t *arg = &args[i];
        memset(arg, 0, sizeof(*arg));
        arg->object = &object;
        arg->impl = impl;
        arg->start_gate = &start_gate;
        arg->abort_gate = &abort_gate;
        arg->thread_id = i;
        arg->threads = config->threads;
        arg->ops = config->ops_per_thread;
        arg->seed = config->seed;
        arg->workload = config->workload;
        arg->pin = config->pin;
        arg->cpus = lf_logical_cpu_count();
        if (pthread_create(&threads[i], NULL, benchmark_worker, arg) != 0) {
            ok = 0;
            break;
        }
        ++created;
    }

    if (created == config->threads) {
        atomic_store_explicit(&start_gate, 1, memory_order_release);
    } else {
        atomic_store_explicit(&abort_gate, 1, memory_order_release);
    }

    for (i = 0U; i < created; ++i) {
        void *thread_result = NULL;
        if (pthread_join(threads[i], &thread_result) != 0 ||
            thread_result != NULL) {
            ok = 0;
        }
    }

    context_after_ok =
        lf_process_context_switches(&context_after[0], &context_after[1]) == 0;
    if (context_available && context_after_ok) {
        result->context_switches_voluntary =
            context_after[0] - context_before[0];
        result->context_switches_nonvoluntary =
            context_after[1] - context_before[1];
    }

    if (record && ok) {
        memset(result->latency_histogram, 0,
               sizeof(result->latency_histogram));
        result->latency_samples = 0U;
        result->empty_removes = 0U;
        result->cpu_cv = 0.0;
        result->cpu_utilization = 0.0;
        result->cpu_utilization_available = 0;
        result->peak_rss_kb = 0U;
        result->context_switches_available = 0;

        for (i = 0U; i < config->threads; ++i) {
            worker_arg_t *arg = &args[i];
            size_t bucket;

            if (arg->start_ns < min_start) {
                min_start = arg->start_ns;
            }
            if (arg->end_ns > max_end) {
                max_end = arg->end_ns;
            }
            if (arg->end_cpu >= arg->start_cpu) {
                uint64_t cpu = arg->end_cpu - arg->start_cpu;
                total_cpu += cpu;
                if (cpu < min_cpu) {
                    min_cpu = cpu;
                }
                if (cpu > max_cpu) {
                    max_cpu = cpu;
                }
            }
            if (arg->latency_count != 0U) {
                if (arg->latency_min < lat_min) {
                    lat_min = arg->latency_min;
                }
                if (arg->latency_max > lat_max) {
                    lat_max = arg->latency_max;
                }
            }
            for (bucket = 0U; bucket < LF_BENCH_LATENCY_BUCKETS; ++bucket) {
                result->latency_histogram[bucket] += arg->latency_hist[bucket];
            }
            samples += arg->latency_count;
            empty_removes += arg->empty_removes;
        }

        result->total_operations = (uint64_t)config->threads *
                                   (uint64_t)config->ops_per_thread;
        result->elapsed_ns = max_end > min_start ? max_end - min_start : 0U;
        result->cpu_ns = total_cpu;
        result->throughput_ops_s = result->elapsed_ns == 0U
                                       ? 0.0
                                       : (double)result->total_operations *
                                             1000000000.0 /
                                             (double)result->elapsed_ns;
        result->latency_samples = samples;
        result->latency_min_ns = lat_min == UINT64_MAX ? 0U : lat_min;
        result->latency_max_ns = lat_max;
        result->empty_removes = empty_removes;
        result->latency_p50_ns =
            histogram_percentile(result->latency_histogram, samples, 0.50);
        result->latency_p90_ns =
            histogram_percentile(result->latency_histogram, samples, 0.90);
        result->latency_p95_ns =
            histogram_percentile(result->latency_histogram, samples, 0.95);
        result->latency_p99_ns =
            histogram_percentile(result->latency_histogram, samples, 0.99);
        result->latency_p999_ns =
            histogram_percentile(result->latency_histogram, samples, 0.999);

        cpu_mean = config->threads == 0U
                       ? 0.0
                       : (double)total_cpu / (double)config->threads;
        if (cpu_mean > 0.0) {
            for (i = 0U; i < config->threads; ++i) {
                uint64_t cpu = args[i].end_cpu >= args[i].start_cpu
                                   ? args[i].end_cpu - args[i].start_cpu
                                   : 0U;
                double difference = (double)cpu - cpu_mean;
                cpu_variance += difference * difference;
            }
            cpu_variance /= (double)config->threads;
            result->cpu_cv = sqrt(cpu_variance) / cpu_mean;
        }
        result->cpu_min_ns = min_cpu == UINT64_MAX ? 0U : min_cpu;
        result->cpu_max_ns = max_cpu;
        if (result->elapsed_ns != 0U && total_cpu != 0U) {
            double utilization =
                (double)total_cpu /
                ((double)result->elapsed_ns * (double)config->threads);
            if (utilization >= 0.0 && utilization <= 1.0) {
                result->cpu_utilization = utilization;
                result->cpu_utilization_available = 1;
            }
        }
        {
            uint64_t peak_kb = 0U;
            if (lf_process_peak_rss_kb(&peak_kb) == 0) {
                result->peak_rss_kb = peak_kb;
            }
        }
        result->context_switches_available =
            context_available && context_after_ok ? 1 : 0;
    }

    impl->destroy(&object);
    return ok ? LF_OK : LF_ERROR;
}

lf_status_t lf_bench_run(const lf_bench_config_t *config,
                         lf_bench_result_t *result) {
    const lf_bench_impl_t *impl;
    unsigned i;

    if (config == NULL || result == NULL) {
        return LF_INVALID;
    }
    impl = lf_bench_find_impl(config->implementation);
    if (impl == NULL) {
        return LF_INVALID;
    }

    memset(result, 0, sizeof(*result));
    set_environment(result);
    (void)snprintf(result->implementation, sizeof(result->implementation),
                   "%s", impl->name);
    (void)snprintf(result->structure, sizeof(result->structure), "%s",
                   impl->structure);
    (void)snprintf(result->workload, sizeof(result->workload), "%s",
                   lf_workload_name(config->workload));
    (void)snprintf(result->label, sizeof(result->label), "%s",
                   config->label == NULL ? "unlabelled" : config->label);
    (void)snprintf(result->pin_mode, sizeof(result->pin_mode), "%s",
                   lf_bench_pin_name(config->pin));
    result->threads = config->threads;
    result->ops_per_thread = config->ops_per_thread;
    result->initial_size = config->initial_size;
    result->seed = config->seed;
    result->warmup = config->warmups;
    result->cas_count = "N/A";
    result->cache_miss_count = "N/A";

    for (i = 0U; i < config->warmups; ++i) {
        lf_status_t status = run_once(impl, config, 0, result);
        if (status != LF_OK) {
            return status;
        }
    }
    for (i = 0U; i < config->repetitions; ++i) {
        lf_status_t status = run_once(impl, config, 1, result);
        if (status != LF_OK) {
            return status;
        }
        result->repetition = i;
    }
    return LF_OK;
}

int lf_bench_write_csv_header(FILE *out) {
    int written = fprintf(out,
        "implementation,structure,workload,label,platform,compiler,pin_mode,"
        "threads,ops_per_thread,initial_size,seed,warmup,repetition,"
        "timestamp_unix,logical_cpus,cache_line_bytes,atomic128_lock_free,"
        "total_operations,elapsed_ns,cpu_ns,throughput_ops_s,cpu_utilization,"
        "latency_samples,latency_min_ns,latency_p50_ns,latency_p90_ns,"
        "latency_p95_ns,latency_p99_ns,latency_p999_ns,latency_max_ns,"
        "cpu_min_ns,cpu_max_ns,cpu_cv,empty_removes,peak_rss_kb,"
        "context_switches,cas_count,cache_miss_count\n");
    return written < 0 ? -1 : 0;
}

int lf_bench_write_csv_row(FILE *out, const lf_bench_result_t *r) {
    char context[80];
    char utilization[32];

    if (r->cpu_utilization_available) {
        (void)snprintf(utilization, sizeof(utilization), "%.6f",
                       r->cpu_utilization);
    } else {
        (void)snprintf(utilization, sizeof(utilization), "N/A");
    }

    if (r->context_switches_available) {
        (void)snprintf(context, sizeof(context), "vol:%llu/nonvol:%llu",
                       (unsigned long long)r->context_switches_voluntary,
                       (unsigned long long)r->context_switches_nonvoluntary);
    } else {
        (void)snprintf(context, sizeof(context), "N/A");
    }

    int written = fprintf(out,
        "%s,%s,%s,%s,%s,%s,%s,%u,%u,%u,%u,%u,%u,%llu,%u,%u,%u,"
        "%llu,%llu,%llu,%.3f,%s,%llu,%llu,%.1f,%.1f,%.1f,%.1f,%.1f,%llu,"
        "%llu,%llu,%.6f,%llu,%llu,%s,%s,%s\n",
        r->implementation, r->structure, r->workload, r->label, r->platform,
        r->compiler, r->pin_mode, r->threads, r->ops_per_thread,
        r->initial_size, r->seed, r->warmup, r->repetition,
        (unsigned long long)r->timestamp_unix, r->logical_cpus,
        r->cache_line_bytes, r->atomic128_lock_free,
        (unsigned long long)r->total_operations,
        (unsigned long long)r->elapsed_ns, (unsigned long long)r->cpu_ns,
        r->throughput_ops_s, utilization,
        (unsigned long long)r->latency_samples,
        (unsigned long long)r->latency_min_ns, r->latency_p50_ns,
        r->latency_p90_ns, r->latency_p95_ns, r->latency_p99_ns,
        r->latency_p999_ns, (unsigned long long)r->latency_max_ns,
        (unsigned long long)r->cpu_min_ns, (unsigned long long)r->cpu_max_ns,
        r->cpu_cv, (unsigned long long)r->empty_removes,
        (unsigned long long)r->peak_rss_kb, context, r->cas_count,
        r->cache_miss_count);
    return written < 0 ? -1 : 0;
}
