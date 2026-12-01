BUILD_DIR = ../../build
INCLUDE_DIR = ../../include

CC = clang
CFLAGS = -Wall -Wextra -O3 -I$(INCLUDE_DIR) -fopenmp
LDFLAGS = -lm


TARGETS = $(BUILD_DIR)/convex_hull_computing.elf

all: $(TARGETS)

$(BUILD_DIR)/convex_hull_computing.elf: main.c $(INCLUDE_DIR)/my_rand.c
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	rm -f $(BUILD_DIR)/convex_hull_computing.elf
