BUILD_DIR = ../../build
INCLUDE_DIR = include
SRC_DIR = src

CC = clang
CFLAGS = -Wall -Wextra -O3 -std=c11 -I$(INCLUDE_DIR) -fopenmp
LDFLAGS = -lm

SOURCES = $(wildcard $(SRC_DIR)/*.c)
HEADERS = $(wildcard $(INCLUDE_DIR)/*.h)
TEST_SOURCES = tests/test_solvers.c $(filter-out $(SRC_DIR)/main.c,$(SOURCES))

TARGETS = $(BUILD_DIR)/dirichlet.elf
TEST_TARGET = $(BUILD_DIR)/dirichlet-tests.elf

.PHONY: all test clean

all: $(TARGETS)

$(BUILD_DIR)/dirichlet.elf: $(SOURCES) $(HEADERS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(SOURCES) -o $@ $(LDFLAGS)

test: $(TEST_TARGET)
	$(TEST_TARGET)

$(TEST_TARGET): $(TEST_SOURCES) $(HEADERS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(TEST_SOURCES) -o $@ $(LDFLAGS)

clean:
	rm -f $(TARGETS) $(TEST_TARGET)
