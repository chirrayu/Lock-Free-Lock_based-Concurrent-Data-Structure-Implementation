#include "benchmark.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *out) {
    (void)fprintf(out,
        "Usage: lf_benchmark [options]\n"
        "  --impl NAME        implementation name (use --list for names)\n"
        "  --threads N        worker threads (1..64)\n"
        "  --ops N            attempted operations per thread\n"
        "  --initial N        values inserted before workers start\n"
        "  --seed N           PRNG seed\n"
        "  --warmups N        warmup runs before measurements\n"
        "  --reps N           measured repetitions\n"
        "  --workload NAME    balanced|producer-heavy|consumer-heavy\n"
        "  --pin MODE         none|sequential|spread\n"
        "  --out PATH         CSV output path\n"
        "  --label TEXT       experiment label\n"
        "  --header           write CSV header (default)\n"
        "  --no-header        append without header\n"
        "  --list             list implementations and exit\n"
        "  --help             show this help\n");
}

static int parse_uint(const char *text, unsigned *value) {
    char *end = NULL;
    unsigned long parsed;

    if (text == NULL || *text == '\0') {
        return -1;
    }
    parsed = strtoul(text, &end, 10);
    if (end == text || *end != '\0' || parsed > 0xFFFFFFFFUL) {
        return -1;
    }
    *value = (unsigned)parsed;
    return 0;
}

static int parse_workload(const char *text, lf_workload_t *workload) {
    if (text == NULL) {
        return -1;
    }
    if (strcmp(text, "balanced") == 0) {
        *workload = LF_WORKLOAD_BALANCED;
    } else if (strcmp(text, "producer-heavy") == 0) {
        *workload = LF_WORKLOAD_PRODUCER_HEAVY;
    } else if (strcmp(text, "consumer-heavy") == 0) {
        *workload = LF_WORKLOAD_CONSUMER_HEAVY;
    } else {
        return -1;
    }
    return 0;
}

static int parse_pin(const char *text, lf_pin_mode_t *pin) {
    if (text == NULL) {
        return -1;
    }
    if (strcmp(text, "none") == 0) {
        *pin = LF_PIN_NONE;
    } else if (strcmp(text, "sequential") == 0) {
        *pin = LF_PIN_SEQUENTIAL;
    } else if (strcmp(text, "spread") == 0) {
        *pin = LF_PIN_SPREAD;
    } else {
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    lf_bench_config_t config;
    lf_bench_result_t result;
    const char *output_path = "results/raw/benchmark.csv";
    const char *label = "local";
    unsigned configured_warmups = 0U;
    unsigned configured_reps = 1U;
    unsigned rep;
    int write_header = 1;
    int list_only = 0;
    int i;

    memset(&config, 0, sizeof(config));
    config.implementation = "mutex-queue";
    config.threads = 1U;
    config.ops_per_thread = 10000U;
    config.initial_size = 1024U;
    config.seed = 12345U;
    config.warmups = 0U;
    config.repetitions = 1U;
    config.workload = LF_WORKLOAD_BALANCED;
    config.pin = LF_PIN_NONE;
    config.write_header = 1;
    config.label = label;

    for (i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (strcmp(arg, "--help") == 0) {
            usage(stdout);
            return EXIT_SUCCESS;
        }
        if (strcmp(arg, "--list") == 0) {
            list_only = 1;
            continue;
        }
        if (strcmp(arg, "--header") == 0) {
            write_header = 1;
            continue;
        }
        if (strcmp(arg, "--no-header") == 0) {
            write_header = 0;
            continue;
        }
        if (++i >= argc) {
            (void)fprintf(stderr, "lf_benchmark: missing value for %s\n", arg);
            return EXIT_FAILURE;
        }
        if (strcmp(arg, "--impl") == 0) {
            config.implementation = argv[i];
        } else if (strcmp(arg, "--threads") == 0) {
            if (parse_uint(argv[i], &config.threads) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad thread count\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--ops") == 0) {
            if (parse_uint(argv[i], &config.ops_per_thread) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad operation count\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--initial") == 0) {
            if (parse_uint(argv[i], &config.initial_size) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad initial size\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--seed") == 0) {
            if (parse_uint(argv[i], &config.seed) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad seed\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--warmups") == 0) {
            if (parse_uint(argv[i], &configured_warmups) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad warmup count\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--reps") == 0) {
            if (parse_uint(argv[i], &configured_reps) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad repetition count\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--workload") == 0) {
            if (parse_workload(argv[i], &config.workload) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad workload\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--pin") == 0) {
            if (parse_pin(argv[i], &config.pin) != 0) {
                (void)fprintf(stderr, "lf_benchmark: bad pin mode\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(arg, "--out") == 0) {
            output_path = argv[i];
        } else if (strcmp(arg, "--label") == 0) {
            label = argv[i];
        } else {
            (void)fprintf(stderr, "lf_benchmark: unknown option %s\n", arg);
            usage(stderr);
            return EXIT_FAILURE;
        }
    }

    if (list_only) {
        (void)lf_bench_list(stdout);
        return EXIT_SUCCESS;
    }
    if (configured_reps == 0U) {
        (void)fprintf(stderr, "lf_benchmark: --reps must be at least 1\n");
        return EXIT_FAILURE;
    }
    if (lf_bench_find_impl(config.implementation) == NULL) {
        (void)fprintf(stderr, "lf_benchmark: unknown implementation '%s'\n",
                      config.implementation);
        (void)lf_bench_list(stderr);
        return EXIT_FAILURE;
    }

    {
        FILE *out = fopen(output_path, write_header ? "w" : "a");
        lf_status_t status;

        if (out == NULL) {
            (void)fprintf(stderr, "lf_benchmark: cannot open %s\n",
                          output_path);
            return EXIT_FAILURE;
        }
        if (write_header && lf_bench_write_csv_header(out) != 0) {
            (void)fprintf(stderr, "lf_benchmark: CSV header write failed\n");
            (void)fclose(out);
            return EXIT_FAILURE;
        }

        config.label = label;
        if (configured_warmups != 0U) {
            config.warmups = configured_warmups;
            config.repetitions = 0U;
            status = lf_bench_run(&config, &result);
            if (status != LF_OK) {
                (void)fprintf(stderr,
                              "lf_benchmark: warmup failed (%s) for %s\n",
                              lf_status_name(status), config.implementation);
                (void)fclose(out);
                return EXIT_FAILURE;
            }
        }
        config.warmups = 0U;
        for (rep = 0U; rep < configured_reps; ++rep) {
            config.repetitions = 1U;
            status = lf_bench_run(&config, &result);
            if (status != LF_OK) {
                (void)fprintf(stderr,
                              "lf_benchmark: run failed (%s) for %s\n",
                              lf_status_name(status), config.implementation);
                (void)fclose(out);
                return EXIT_FAILURE;
            }
            result.repetition = rep;
            if (lf_bench_write_csv_row(out, &result) != 0) {
                (void)fprintf(stderr, "lf_benchmark: CSV row write failed\n");
                (void)fclose(out);
                return EXIT_FAILURE;
            }
            (void)printf("%-22s threads=%u rep=%u throughput=%10.0f ops/s "
                         "p99=%8.1f ns\n",
                         result.implementation, result.threads, rep,
                         result.throughput_ops_s, result.latency_p99_ns);
        }
        if (fclose(out) != 0) {
            (void)fprintf(stderr, "lf_benchmark: close failed for %s\n",
                          output_path);
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}
