CC = gcc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -pthread
LDFLAGS ?= -pthread
UNAME_S := $(shell uname -s)
ifneq (,$(findstring MINGW,$(UNAME_S)))
LDLIBS ?= -latomic -lpsapi -lm
else
LDLIBS ?= -latomic -lm
endif

BUILD_DIR := build
LIB_SRC := $(wildcard src/common/*.c src/locks/*.c src/memory/*.c src/benchmark/benchmark.c src/queues/*.c src/stacks/*.c)
LIB_OBJ := $(patsubst %.c,$(BUILD_DIR)/%.o,$(LIB_SRC))
LIB := $(BUILD_DIR)/liblfcommon.a
HELPER_OBJ := $(BUILD_DIR)/tests/test_helpers.o
FOUNDATION_BIN := $(BUILD_DIR)/test_foundation
INFO_BIN := $(BUILD_DIR)/lf_info
LOCK_BIN := $(BUILD_DIR)/test_lock_based
TWO_LOCK_BIN := $(BUILD_DIR)/test_two_lock_queue
LOCK_FREE_BIN := $(BUILD_DIR)/test_lock_free
EDGE_BIN := $(BUILD_DIR)/test_edge_cases
BENCH_BIN := $(BUILD_DIR)/lf_benchmark

.PHONY: all clean test test-edge info stress benchmark benchmark-smoke analyze sanitize help

all: $(LIB)

$(LIB): $(LIB_OBJ)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(FOUNDATION_BIN): tests/test_foundation.c $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(INFO_BIN): tests/lf_info.c $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(LOCK_BIN): tests/test_lock_based.c $(HELPER_OBJ) $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(HELPER_OBJ) $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(TWO_LOCK_BIN): tests/test_two_lock_queue.c $(HELPER_OBJ) $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(HELPER_OBJ) $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(LOCK_FREE_BIN): tests/test_lock_free.c $(HELPER_OBJ) $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(HELPER_OBJ) $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(EDGE_BIN): tests/test_edge_cases.c $(HELPER_OBJ) $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(HELPER_OBJ) $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(BENCH_BIN): src/benchmark/main.c $(LIB_OBJ) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(LDFLAGS) $(LDLIBS) -o $@

-include $(LIB_OBJ:.o=.d) $(HELPER_OBJ:.o=.d)

test: all $(FOUNDATION_BIN) $(LOCK_BIN) $(TWO_LOCK_BIN) $(LOCK_FREE_BIN)
	$(FOUNDATION_BIN)
	$(LOCK_BIN)
	$(TWO_LOCK_BIN)
	$(LOCK_FREE_BIN)

test-edge: all $(EDGE_BIN) $(BENCH_BIN)
	$(EDGE_BIN)
	bash tests/test_benchmark_cli.sh
	python tests/test_analysis_validation.py

info: all $(INFO_BIN)
	$(INFO_BIN)

stress: test test-edge
	@echo "Correctness stress: base suites plus edge cases, over-subscription, CLI failures, and validator corruption checks."

benchmark: all $(BENCH_BIN)
	@mkdir -p results/raw
	@echo "Benchmark binary: $(BENCH_BIN)"
	@$(BENCH_BIN) --list

benchmark-smoke: all $(BENCH_BIN)
	@mkdir -p results/smoke
	$(BENCH_BIN) --impl mutex-queue --threads 2 --ops 10000 --warmups 0 --reps 1 --out results/smoke/smoke.csv --label smoke

analyze:
	@mkdir -p results/tables results/figures
	python analysis/analyze.py

sanitize:
	@echo "ThreadSanitizer requires a native Linux toolchain; use benchmarks/run_tsan_linux.sh there."
	@echo "No sanitizer result is claimed from this MSYS2/MinGW host."

clean:
	$(RM) -r $(BUILD_DIR)

help:
	@echo 'Targets: all, clean, test, test-edge, info, stress, benchmark, benchmark-smoke, analyze, sanitize, help'
