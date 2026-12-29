
.DEFAULT_GOAL := all

# Compiler configuration
CC := gcc

CPPFLAGS := -Iinclude -Itests/include -D_POSIX_C_SOURCE=200809L

CFLAGS := -std=c17 \
          -Wall \
          -Wextra \
          -Wpedantic \
          -Wshadow \
          -Wconversion \
          -Wstrict-prototypes \
          -Wmissing-prototypes \
          -MMD -MP

LDFLAGS :=
LDLIBS :=

# Build configurations
DEBUG_FLAGS := -Og -g3

RELEASE_FLAGS := -O3 -DNDEBUG

SAN_FLAGS := -O1 -g3 \
             -fsanitize=address,undefined \
             -fno-omit-frame-pointer \
             -fno-sanitize-recover=all

# Build directories
DEBUG_DIR := build/debug
RELEASE_DIR := build/release
SAN_DIR := build/sanitize

# Source files
APP_SRC := src/main.c

CORE_SRC := $(filter-out $(APP_SRC),$(wildcard src/*.c))

TEST_SRC := $(wildcard tests/*.c)
BENCH_SRC := $(wildcard bench/*.c)

# Debug objects
DEBUG_CORE := $(addprefix $(DEBUG_DIR)/,$(CORE_SRC:.c=.o))
DEBUG_APP := $(addprefix $(DEBUG_DIR)/,$(APP_SRC:.c=.o))
DEBUG_TEST := $(addprefix $(DEBUG_DIR)/,$(TEST_SRC:.c=.o))

# Release objects
RELEASE_CORE := $(addprefix $(RELEASE_DIR)/,$(CORE_SRC:.c=.o))
RELEASE_APP := $(addprefix $(RELEASE_DIR)/,$(APP_SRC:.c=.o))
RELEASE_BENCH := $(addprefix $(RELEASE_DIR)/,$(BENCH_SRC:.c=.o))

# Sanitizer objects
SAN_CORE := $(addprefix $(SAN_DIR)/,$(CORE_SRC:.c=.o))
SAN_TEST := $(addprefix $(SAN_DIR)/,$(TEST_SRC:.c=.o))

# Executables
APP_BIN := $(DEBUG_DIR)/database
TEST_BIN := $(DEBUG_DIR)/tests_runner

RELEASE_BIN := $(RELEASE_DIR)/database
BENCH_BIN := $(RELEASE_DIR)/bench_runner

SAN_BIN := $(SAN_DIR)/tests_runner

# Public targets
.PHONY: all debug release test sanitize bench clean compdb

all: debug

debug: $(APP_BIN)

release: $(RELEASE_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

sanitize: $(SAN_BIN)
	ASAN_OPTIONS=detect_leaks=1 ./$(SAN_BIN)


# Linking
$(APP_BIN): $(DEBUG_CORE) $(DEBUG_APP)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(TEST_BIN): $(DEBUG_CORE) $(DEBUG_TEST)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(RELEASE_BIN): $(RELEASE_CORE) $(RELEASE_APP)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BENCH_BIN): $(RELEASE_CORE) $(RELEASE_BENCH)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(SAN_BIN): $(SAN_CORE) $(SAN_TEST)
	$(CC) $(SAN_FLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# Compilation
$(DEBUG_DIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEBUG_FLAGS) -c $< -o $@

$(RELEASE_DIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(RELEASE_FLAGS) -c $< -o $@

$(SAN_DIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SAN_FLAGS) -c $< -o $@

# Automatic header dependencies
OBJECTS := $(DEBUG_CORE) $(DEBUG_APP) $(DEBUG_TEST) \
           $(RELEASE_CORE) $(RELEASE_APP) $(RELEASE_BENCH) \
           $(SAN_CORE) $(SAN_TEST)

DEPS := $(OBJECTS:.o=.d)

-include $(DEPS)

# Compilation database for clangd
compdb:
	bear -- $(MAKE) -B debug $(TEST_BIN) $(BENCH_BIN)

# Cleanup
clean:
	rm -rf build
	rm -f compile_commands.json

.PHONY: format format-check

format:
	find src include tests bench -type f \( -name '*.c' -o -name '*.h' \) -exec clang-format -i {} +

format-check:
	find src include tests bench -type f \( -name '*.c' -o -name '*.h' \) -exec clang-format --dry-run --Werror {} +

.PHONY: bench baseline compare

bench: $(BENCH_BIN)
	./$(BENCH_BIN) $(ARGS) > build/current.csv
	cat build/current.csv

baseline: bench
	cp build/current.csv benchv2/baseline.csv

compare: bench
	python3 benchv2/compare.py benchv2/baseline.csv build/current.csv
