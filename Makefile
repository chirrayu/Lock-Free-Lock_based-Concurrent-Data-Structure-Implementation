CC = gcc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -pthread
LDFLAGS ?= -pthread
LDLIBS ?= -latomic

BUILD_DIR := build
COMMON_SRC := $(wildcard src/common/*.c)
COMMON_OBJ := $(patsubst %.c,$(BUILD_DIR)/%.o,$(COMMON_SRC))
COMMON_LIB := $(BUILD_DIR)/liblfcommon.a
FOUNDATION_BIN := $(BUILD_DIR)/test_foundation
INFO_BIN := $(BUILD_DIR)/lf_info

.PHONY: all clean test info stress benchmark analyze sanitize help

all: $(COMMON_LIB)

$(COMMON_LIB): $(COMMON_OBJ)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(FOUNDATION_BIN): tests/test_foundation.c $(COMMON_LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(COMMON_LIB) $(LDFLAGS) $(LDLIBS) -o $@

$(INFO_BIN): tests/lf_info.c $(COMMON_LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(COMMON_LIB) $(LDFLAGS) $(LDLIBS) -o $@

-include $(COMMON_OBJ:.o=.d)

test: all $(FOUNDATION_BIN)
	$(FOUNDATION_BIN)

info: all $(INFO_BIN)
	$(INFO_BIN)

stress: test
	@echo "Stress tests will be added with the concurrent implementations."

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
