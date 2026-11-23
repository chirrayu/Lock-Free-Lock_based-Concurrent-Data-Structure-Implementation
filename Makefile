CC = gcc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -pthread
LDFLAGS ?= -pthread
LDLIBS ?= -latomic

BUILD_DIR := build
LIB_SRC := $(wildcard src/common/*.c src/locks/*.c src/memory/*.c src/queues/*.c src/stacks/*.c)
LIB_OBJ := $(patsubst %.c,$(BUILD_DIR)/%.o,$(LIB_SRC))
LIB := $(BUILD_DIR)/liblfcommon.a
HELPER_OBJ := $(BUILD_DIR)/tests/test_helpers.o
FOUNDATION_BIN := $(BUILD_DIR)/test_foundation
INFO_BIN := $(BUILD_DIR)/lf_info
LOCK_BIN := $(BUILD_DIR)/test_lock_based
TWO_LOCK_BIN := $(BUILD_DIR)/test_two_lock_queue
LOCK_FREE_BIN := $(BUILD_DIR)/test_lock_free

.PHONY: all clean test info stress benchmark analyze sanitize help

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

-include $(LIB_OBJ:.o=.d) $(HELPER_OBJ:.o=.d)

test: all $(FOUNDATION_BIN) $(LOCK_BIN) $(TWO_LOCK_BIN) $(LOCK_FREE_BIN)
	$(FOUNDATION_BIN)
	$(LOCK_BIN)
	$(TWO_LOCK_BIN)
	$(LOCK_FREE_BIN)

info: all $(INFO_BIN)
	$(INFO_BIN)

stress: test
	@echo "Correctness stress: lock-based, two-lock and lock-free suites include concurrent and mixed push/pop workloads."

benchmark: all
	@echo "Benchmark harness will be added after correctness-tested structures."

analyze:
	@echo "Analysis pipeline will be added with benchmark output schemas."

sanitize:
	@echo "ThreadSanitizer runs require a native Linux toolchain; this MSYS2/MinGW build does not provide it."

clean:
	$(RM) -r $(BUILD_DIR)

help:
	@echo 'Targets: all, clean, test, info, stress, benchmark, analyze, sanitize, help'
