# Simple non-CMake build. `make` builds ./asm; `make test` builds unit tests.
CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wshadow -Wconversion -Iinclude -g
BUILD   := build-make

CORE_SRCS := $(wildcard src/*.c)
CORE_SRCS := $(filter-out src/main.c src/load_main.c,$(CORE_SRCS))
CORE_OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(CORE_SRCS))

.PHONY: all clean test
all: $(BUILD)/asm $(BUILD)/load

$(BUILD)/asm: $(CORE_OBJS) $(BUILD)/main.o
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/load: $(CORE_OBJS) $(BUILD)/load_main.o
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

# Build and run each C unit test under tests/unit/.
UNIT_SRCS := $(wildcard tests/unit/*.c)
UNIT_BINS := $(patsubst tests/unit/%.c,$(BUILD)/%,$(UNIT_SRCS))

test: $(UNIT_BINS)
	@rc=0; for t in $(UNIT_BINS); do echo "== $$t =="; $$t || rc=1; done; exit $$rc

$(BUILD)/%: tests/unit/%.c $(CORE_OBJS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $< $(CORE_OBJS)

clean:
	rm -rf $(BUILD)
